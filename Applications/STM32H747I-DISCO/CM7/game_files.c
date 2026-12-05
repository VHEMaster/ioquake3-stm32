#include <errno.h>
#include <fcntl.h>
#include <sys/stat.h>
#include <unistd.h>

#include "qcommon/q_shared.h"
#include "qcommon/qcommon.h"
#include "board_console.h"
#include "ff.h"

enum { FIRST_FILE_DESCRIPTOR = 3, FILE_COUNT = 24, FILE_LIST_LIMIT = 1024 };

typedef struct {
    FIL file;
    qboolean open;
    qboolean append;
} game_file_t;

static game_file_t files[FILE_COUNT];

static int file_error(FRESULT result)
{
    switch (result) {
    case FR_NO_FILE:
    case FR_NO_PATH: errno = ENOENT; break;
    case FR_INVALID_NAME: errno = EINVAL; break;
    case FR_EXIST: errno = EEXIST; break;
    case FR_DENIED: errno = EACCES; break;
    case FR_WRITE_PROTECTED: errno = EROFS; break;
    case FR_INVALID_OBJECT: errno = EBADF; break;
    case FR_NOT_ENOUGH_CORE: errno = ENOMEM; break;
    case FR_TOO_MANY_OPEN_FILES: errno = EMFILE; break;
    default: errno = EIO; break;
    }
    return -1;
}

static game_file_t *file_get(int fd)
{
    if (fd < FIRST_FILE_DESCRIPTOR || fd >= FIRST_FILE_DESCRIPTOR + FILE_COUNT ||
        !files[fd - FIRST_FILE_DESCRIPTOR].open) {
        errno = EBADF;
        return NULL;
    }
    return &files[fd - FIRST_FILE_DESCRIPTOR];
}

int _open(const char *path, int flags, int permissions)
{
    (void)permissions;
    BYTE mode = (flags & O_ACCMODE) == O_RDONLY ? FA_READ : FA_WRITE;
    if ((flags & O_ACCMODE) == O_RDWR) {
        mode |= FA_READ;
    }

    if ((flags & (O_CREAT | O_EXCL)) == (O_CREAT | O_EXCL)) {
        mode |= FA_CREATE_NEW;
    } else if ((flags & (O_CREAT | O_TRUNC)) == (O_CREAT | O_TRUNC)) {
        mode |= FA_CREATE_ALWAYS;
    } else if (flags & O_CREAT) {
        mode |= FA_OPEN_ALWAYS;
    }

    for (int i = 0; i < FILE_COUNT; i++) {
        game_file_t *file = &files[i];
        if (!file->open) {
            FRESULT result = f_open(&file->file, path, mode);
            if (result != FR_OK) {
                return file_error(result);
            }
            if ((flags & O_TRUNC) && !(flags & O_CREAT)) {
                result = f_truncate(&file->file);
                if (result != FR_OK) {
                    f_close(&file->file);
                    return file_error(result);
                }
            }
            file->open = qtrue;
            file->append = (flags & O_APPEND) != 0;
            return i + FIRST_FILE_DESCRIPTOR;
        }
    }

    errno = EMFILE;
    return -1;
}

int _close(int fd)
{
    game_file_t *file = file_get(fd);
    if (!file) {
        return -1;
    }
    FRESULT result = f_close(&file->file);
    file->open = qfalse;
    return result == FR_OK ? 0 : file_error(result);
}

ssize_t _read(int fd, void *buffer, size_t length)
{
    game_file_t *file = file_get(fd);
    if (!file) {
        return -1;
    }
    UINT count;
    FRESULT result = f_read(&file->file, buffer, length, &count);
    return result == FR_OK ? (ssize_t)count : file_error(result);
}

ssize_t _write(int fd, const void *buffer, size_t length)
{
    if (fd == STDOUT_FILENO) {
        board_console_write(buffer, length);
        return (ssize_t)length;
    }
    if (fd == STDERR_FILENO) {
        board_console_write_error(buffer, length);
        return (ssize_t)length;
    }

    game_file_t *file = file_get(fd);
    if (!file) {
        return -1;
    }
    if (file->append) {
        FRESULT result = f_lseek(&file->file, f_size(&file->file));
        if (result != FR_OK) {
            return file_error(result);
        }
    }

    UINT count;
    FRESULT result = f_write(&file->file, buffer, length, &count);
    return result == FR_OK ? (ssize_t)count : file_error(result);
}

off_t _lseek(int fd, off_t offset, int whence)
{
    game_file_t *file = file_get(fd);
    if (!file) {
        return -1;
    }

    int64_t position = offset;
    switch (whence) {
    case SEEK_SET: break;
    case SEEK_CUR: position += f_tell(&file->file); break;
    case SEEK_END: position += f_size(&file->file); break;
    default: position = -1; break;
    }

    if (position < 0 || position > INT32_MAX) {
        errno = EINVAL;
        return -1;
    }

    FRESULT result = f_lseek(&file->file, (FSIZE_t)position);
    return result == FR_OK ? (off_t)f_tell(&file->file) : file_error(result);
}

int _isatty(int fd)
{
    return fd == STDOUT_FILENO || fd == STDERR_FILENO;
}

int _fstat(int fd, struct stat *info)
{
    memset(info, 0, sizeof(*info));
    if (_isatty(fd)) {
        info->st_mode = S_IFCHR;
        return 0;
    }
    game_file_t *file = file_get(fd);
    if (!file) {
        return -1;
    }
    info->st_mode = S_IFREG;
    info->st_size = f_size(&file->file);
    return 0;
}

int _unlink(const char *path)
{
    FRESULT result = f_unlink(path);
    return result == FR_OK ? 0 : file_error(result);
}

int rename(const char *from, const char *to)
{
    FRESULT result = f_rename(from, to);
    return result == FR_OK ? 0 : file_error(result);
}

FILE *Sys_FOpen(const char *path, const char *mode)
{
    return fopen(path, mode);
}

qboolean Sys_Mkdir(const char *path)
{
    if (path[0] && path[1] == ':' && (path[2] == '\0' || strcmp(path + 2, "/") == 0)) {
        return qtrue;
    }
    FRESULT result = f_mkdir(path);
    if (result == FR_EXIST) {
        FILINFO entry;
        return f_stat(path, &entry) == FR_OK && (entry.fattrib & AM_DIR) != 0;
    }
    return result == FR_OK;
}

static void list_directory(const char *directory, const char *relative,
                           const char *extension, char *filter,
                           qboolean directories, char **list, int *count)
{
    char path[MAX_OSPATH];
    if (*relative) {
        if (strlen(directory) + 1 + strlen(relative) >= sizeof(path)) {
            return;
        }
        Com_sprintf(path, sizeof(path), "%s/%s", directory, relative);
    } else {
        Q_strncpyz(path, directory, sizeof(path));
    }

    DIR dir;
    if (f_opendir(&dir, path) != FR_OK) {
        return;
    }

    FILINFO entry;
    while (*count < FILE_LIST_LIMIT &&
           f_readdir(&dir, &entry) == FR_OK && entry.fname[0]) {
        qboolean is_directory = (entry.fattrib & AM_DIR) != 0;
        if (!filter) {
            if (is_directory == directories &&
                (!*extension || COM_CompareExtension(entry.fname, extension))) {
                list[(*count)++] = CopyString(entry.fname);
            }
            continue;
        }

        char name[MAX_OSPATH];
        if (strlen(relative) + 1 + strlen(entry.fname) >= sizeof(name)) {
            continue;
        }
        Com_sprintf(name, sizeof(name), "%s%s%s", relative, *relative ? "/" : "", entry.fname);
        if (is_directory) {
            list_directory(directory, name, extension, filter, directories, list, count);
        }
        if (*count < FILE_LIST_LIMIT && Com_FilterPath(filter, name, qfalse)) {
            list[(*count)++] = CopyString(name);
        }
    }

    f_closedir(&dir);
}

char **Sys_ListFiles(const char *directory, const char *extension, char *filter,
                     int *numfiles, qboolean wantsubs)
{
    *numfiles = 0;
    if (!*directory) {
        return NULL;
    }
    char **list = Z_Malloc((FILE_LIST_LIMIT + 1) * sizeof(*list));
    qboolean directories = wantsubs;
    if (extension && strcmp(extension, "/") == 0) {
        directories = qtrue;
        extension = NULL;
    }
    list_directory(directory, "", extension ? extension : "", filter, directories, list, numfiles);
    if (*numfiles == 0) {
        Z_Free(list);
        return NULL;
    }
    list[*numfiles] = NULL;
    return list;
}

void Sys_FreeFileList(char **list)
{
    if (list) {
        for (char **entry = list; *entry; entry++) {
            Z_Free(*entry);
        }
        Z_Free(list);
    }
}
