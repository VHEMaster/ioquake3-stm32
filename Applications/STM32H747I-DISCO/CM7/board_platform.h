#ifndef BOARD_PLATFORM_H
#define BOARD_PLATFORM_H

#include <stddef.h>
#include <stdint.h>
#include "ff.h"

enum board_startup_stage {
    BOARD_STARTUP_HAL = 1,
    BOARD_STARTUP_LED,
    BOARD_STARTUP_CLOCK,
    BOARD_STARTUP_MEMORY,
    BOARD_STARTUP_DISPLAY,
    BOARD_STARTUP_INPUT,
    BOARD_STARTUP_STORAGE,
    BOARD_STARTUP_RUNNING
};

typedef struct {
    uint16_t *pixels;
    uint32_t width;
    uint32_t height;
    uint32_t pitch_bytes;
} board_framebuffer_t;

typedef struct {
    void *base;
    size_t size;
} board_memory_span_t;

extern const board_framebuffer_t board_framebuffer;
extern const board_memory_span_t board_game_memory;
extern volatile enum board_startup_stage board_startup_stage;
extern volatile int32_t board_startup_status;
extern volatile FRESULT board_storage_status;

uint32_t board_milliseconds(void);
int32_t board_display_init(void);
FRESULT board_storage_mount(void);
const char *board_storage_volume(void);

#endif
