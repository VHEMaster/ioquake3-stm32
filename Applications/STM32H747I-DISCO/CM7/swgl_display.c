#include <string.h>

#include "board_console.h"
#include "board_platform.h"
#include "Portable.h"
#include "stm32h7xx.h"
#include "swgl_display.h"

void board_swgl_present(void)
{
    int stride;
    const unsigned int *source = swgl_present(&stride);
    if (!source) {
        return;
    }

    board_console_stop();
    uint16_t scanline[BOARD_SWGL_WIDTH * 2U];
    uint8_t *destination = (uint8_t *)board_framebuffer.pixels;
    for (unsigned int y = 0; y < BOARD_SWGL_HEIGHT; y++) {
        const unsigned int *row = source + (BOARD_SWGL_HEIGHT - 1U - y) * stride;
        for (unsigned int x = 0; x < BOARD_SWGL_WIDTH; x++) {
            uint32_t color = row[x];
            uint16_t rgb565 = ((color >> 8) & 0xf800U) | ((color >> 5) & 0x07e0U) |
                              ((color >> 3) & 0x001fU);
            scanline[x * 2U] = rgb565;
            scanline[x * 2U + 1U] = rgb565;
        }
        memcpy(destination, scanline, sizeof(scanline));
        destination += board_framebuffer.pitch_bytes;
        memcpy(destination, scanline, sizeof(scanline));
        destination += board_framebuffer.pitch_bytes;
    }
    __DSB();
}
