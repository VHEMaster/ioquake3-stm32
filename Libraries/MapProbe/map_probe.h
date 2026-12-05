#ifndef IOQ3_MAP_PROBE_H
#define IOQ3_MAP_PROBE_H

#include <stddef.h>
#include <stdint.h>

enum ioq3_map_probe_stage {
    IOQ3_MAP_NOT_STARTED,
    IOQ3_MAP_FIND,
    IOQ3_MAP_LOAD,
    IOQ3_MAP_READY
};

typedef struct {
    enum ioq3_map_probe_stage stage;
    int file_status;
    char path[64];
    uint32_t bytes;
    uint32_t checksum;
    int clusters;
    int inline_models;
    char error[128];
} ioq3_map_probe_result_t;

void ioq3_map_probe(char drive, void *arena, size_t capacity, ioq3_map_probe_result_t *result);

#endif
