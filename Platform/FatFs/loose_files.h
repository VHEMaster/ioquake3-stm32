#ifndef IOQ3_FATFS_LOOSE_FILES_H
#define IOQ3_FATFS_LOOSE_FILES_H

#include "ff.h"
#include <stddef.h>

FRESULT ioq3_fatfs_open(char drive, const char *qpath, FIL *file);
FRESULT ioq3_fatfs_find_map(char drive, char *qpath, size_t capacity);

#endif
