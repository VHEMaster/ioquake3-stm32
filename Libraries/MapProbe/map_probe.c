#include "qcommon/q_shared.h"
#include "qcommon/qcommon.h"
#include "qcommon/cm_polylib.h"
#include "loose_files.h"
#include "map_probe.h"
#include <limits.h>
#include <setjmp.h>

#define HUNK_ALIGNMENT 32U
#define WINDING_SLOTS 16U
#define WINDING_BYTES (sizeof(int) + sizeof(vec3_t) * (MAX_POINTS_ON_WINDING + 4U))

static struct {
    jmp_buf on_error;
    ioq3_map_probe_result_t *result;
    byte *arena;
    size_t capacity;
    size_t used;
    size_t file_start;
    char drive;
} probe;

static union {
    long alignment;
    byte data[WINDING_BYTES];
} windings[WINDING_SLOTS];
static qboolean winding_used[WINDING_SLOTS];

void CM_InitPatchWorkspace(void);

void QDECL Com_Error(int code, const char *format, ...)
{
    (void)code;
    va_list args;
    va_start(args, format);
    vsnprintf(probe.result->error, sizeof(probe.result->error), format, args);
    va_end(args);
    longjmp(probe.on_error, 1);
}

void QDECL Com_Printf(const char *format, ...)
{
    (void)format;
}

void QDECL Com_DPrintf(const char *format, ...)
{
    (void)format;
}

cvar_t *Cvar_Get(const char *name, const char *value, int flags)
{
    static cvar_t no_areas, no_curves, player_curve_clip;
    cvar_t *cvar;
    (void)flags;

    if (strcmp(name, "cm_noAreas") == 0) {
        cvar = &no_areas;
    } else if (strcmp(name, "cm_noCurves") == 0) {
        cvar = &no_curves;
    } else if (strcmp(name, "cm_playerCurveClip") == 0) {
        cvar = &player_curve_clip;
    } else {
        Com_Error(ERR_FATAL, "Unsupported map probe cvar: %s", name);
    }

    cvar->integer = value[0] == '1';
    cvar->value = (float)cvar->integer;
    return cvar;
}

#ifdef HUNK_DEBUG
void *Hunk_AllocDebug(int size, ha_pref preference, char *label, char *file, int line)
{
    (void)label;
    (void)file;
    (void)line;
#else
void *Hunk_Alloc(int size, ha_pref preference)
{
#endif
    (void)preference;
    if (size < 0 || (size_t)size > probe.file_start - probe.used) {
        Com_Error(ERR_DROP, "Collision data exceeds available SDRAM");
    }

    const size_t aligned = ((size_t)size + HUNK_ALIGNMENT - 1U) & ~(size_t)(HUNK_ALIGNMENT - 1U);
    void *ptr = probe.arena + probe.used;
    probe.used += aligned;
    memset(ptr, 0, aligned);
    return ptr;
}

#ifdef ZONE_DEBUG
void *Z_MallocDebug(int size, char *label, char *file, int line)
{
    (void)label;
    (void)file;
    (void)line;
#else
void *Z_Malloc(int size)
{
#endif
    if (size > 0 && (size_t)size <= WINDING_BYTES) {
        for (unsigned i = 0; i < WINDING_SLOTS; i++) {
            if (!winding_used[i]) {
                winding_used[i] = qtrue;
                memset(windings[i].data, 0, (size_t)size);
                return windings[i].data;
            }
        }
    }
    Com_Error(ERR_DROP, "Collision patch winding workspace exhausted");
}

void Z_Free(void *ptr)
{
    for (unsigned i = 0; i < WINDING_SLOTS; i++) {
        if (ptr == windings[i].data && winding_used[i]) {
            winding_used[i] = qfalse;
            return;
        }
    }
    Com_Error(ERR_FATAL, "Invalid collision patch winding");
}

static void validate_bsp(const void *data, size_t size)
{
    if (size < sizeof(dheader_t)) {
        Com_Error(ERR_DROP, "BSP header is truncated");
    }

    const dheader_t *header = data;
    if (LittleLong(header->ident) != BSP_IDENT || LittleLong(header->version) != BSP_VERSION) {
        Com_Error(ERR_DROP, "Expected an IBSP v%d map", BSP_VERSION);
    }

    for (unsigned i = 0; i < HEADER_LUMPS; i++) {
        int offset = LittleLong(header->lumps[i].fileofs);
        int length = LittleLong(header->lumps[i].filelen);
        if (offset < 0 || length < 0 || (size_t)offset > size ||
            (size_t)length > size - (size_t)offset ||
            (length && offset < (int)sizeof(*header))) {
            Com_Error(ERR_DROP, "BSP lump %u lies outside the file", i);
        }
    }
}

long FS_ReadFile(const char *qpath, void **buffer)
{
    FIL file;
    UINT bytes_read = 0;

    if (buffer) {
        *buffer = NULL;
    }
    FRESULT status = ioq3_fatfs_open(probe.drive, qpath, &file);
    if (status != FR_OK) {
        probe.result->file_status = status;
        return -1;
    }

    const FSIZE_t size = f_size(&file);
    if (size > INT_MAX || (buffer && ((size_t)size >= probe.capacity - probe.used))) {
        f_close(&file);
        Com_Error(ERR_DROP, "BSP file exceeds available SDRAM");
    }

    if (buffer) {
        probe.file_start = (probe.capacity - (size_t)size - 1U) & ~(size_t)(HUNK_ALIGNMENT - 1U);
        status = f_read(&file, probe.arena + probe.file_start, (UINT)size, &bytes_read);
    }
    const FRESULT close_status = f_close(&file);
    if (status == FR_OK) {
        status = close_status;
    }
    probe.result->file_status = status;
    if (status != FR_OK || (buffer && bytes_read != size)) {
        return -1;
    }

    if (buffer) {
        byte *data = probe.arena + probe.file_start;
        data[size] = 0;
        validate_bsp(data, (size_t)size);
        probe.result->bytes = bytes_read;
        *buffer = data;
    }
    return (long)size;
}

void FS_FreeFile(void *buffer)
{
    if (buffer) {
        probe.file_start = probe.capacity;
    }
}

void ioq3_map_probe(char drive, void *arena, size_t capacity, ioq3_map_probe_result_t *result)
{
    memset(result, 0, sizeof(*result));
    result->stage = IOQ3_MAP_FIND;
    result->file_status = ioq3_fatfs_find_map(drive, result->path, sizeof(result->path));
    if (result->file_status != FR_OK) {
        return;
    }

    probe.result = result;
    probe.drive = drive;
    probe.arena = arena;
    probe.capacity = capacity & ~(size_t)(HUNK_ALIGNMENT - 1U);
    probe.file_start = probe.capacity;
    probe.used = 0;
    memset(winding_used, 0, sizeof(winding_used));
    result->stage = IOQ3_MAP_LOAD;

    if (setjmp(probe.on_error) != 0) {
        CM_ClearMap();
        return;
    }
    if (!arena || (uintptr_t)arena % HUNK_ALIGNMENT != 0U) {
        Com_Error(ERR_DROP, "Unaligned collision arena");
    }

    int checksum;
    CM_InitPatchWorkspace();
    CM_LoadMap(result->path, qfalse, &checksum);
    result->checksum = (uint32_t)checksum;
    result->clusters = CM_NumClusters();
    result->inline_models = CM_NumInlineModels();
    result->stage = IOQ3_MAP_READY;
}
