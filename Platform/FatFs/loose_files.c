#include "loose_files.h"
#include <stdio.h>
#include <string.h>

static FRESULT baseq3_path(char drive, const char *qpath, char *path, size_t capacity)
{
    if (drive < '0' || drive > '9' || !qpath || !*qpath) {
        return FR_INVALID_NAME;
    }

    const char *component = qpath;
    for (const char *p = qpath; ; p++) {
        if (*p == '/' || *p == '\0') {
            size_t length = (size_t)(p - component);
            if (!length || (length == 1U && component[0] == '.') ||
                (length == 2U && component[0] == '.' && component[1] == '.')) {
                return FR_INVALID_NAME;
            }
            if (!*p) {
                break;
            }
            component = p + 1;
        } else if ((unsigned char)*p < 32U || strchr(":\\*?\"<>|", *p)) {
            return FR_INVALID_NAME;
        }
    }

    int length = snprintf(path, capacity, "%c:/ioquake3/baseq3/%s", drive, qpath);
    return length >= 0 && (size_t)length < capacity ? FR_OK : FR_INVALID_NAME;
}

FRESULT ioq3_fatfs_open(char drive, const char *qpath, FIL *file)
{
    char path[96];
    FRESULT status = baseq3_path(drive, qpath, path, sizeof(path));
    return status == FR_OK ? f_open(file, path, FA_READ) : status;
}

static int is_bsp(const char *name, size_t length)
{
    if (length < 5U) {
        return 0;
    }
    const char *suffix = name + length - 4U;
    return suffix[0] == '.' &&
        (suffix[1] == 'b' || suffix[1] == 'B') &&
        (suffix[2] == 's' || suffix[2] == 'S') &&
        (suffix[3] == 'p' || suffix[3] == 'P');
}

FRESULT ioq3_fatfs_find_map(char drive, char *qpath, size_t capacity)
{
    char path[32];
    DIR dir;
    FILINFO entry;
    FRESULT status = baseq3_path(drive, "maps", path, sizeof(path));
    if (status != FR_OK) {
        return status;
    }
    status = f_opendir(&dir, path);
    if (status != FR_OK) {
        return status;
    }

    for (;;) {
        status = f_readdir(&dir, &entry);
        if (status != FR_OK || !entry.fname[0]) {
            if (status == FR_OK) {
                status = FR_NO_FILE;
            }
            break;
        }

        const size_t length = strlen(entry.fname);
        if ((entry.fattrib & (AM_DIR | AM_HID | AM_SYS)) == 0 &&
            is_bsp(entry.fname, length) && length + sizeof("maps/") <= capacity) {
            memcpy(qpath, "maps/", sizeof("maps/") - 1U);
            memcpy(qpath + sizeof("maps/") - 1U, entry.fname, length + 1U);
            break;
        }
    }

    FRESULT close_status = f_closedir(&dir);
    return status == FR_OK ? close_status : status;
}
