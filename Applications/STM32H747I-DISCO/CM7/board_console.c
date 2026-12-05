#include <errno.h>
#include <stdbool.h>
#include <stdio.h>
#include <string.h>
#include <unistd.h>

#include "board_console.h"
#include "board_platform.h"
#include "fonts.h"
#include "stm32h747i_discovery_lcd.h"

#define CONSOLE_MARGIN 8U
#define CONSOLE_TAB_WIDTH 4U
#define CONSOLE_FOREGROUND 0xFFFFU
#define CONSOLE_DMA_TIMEOUT_MS 20U

static bool console_active;
static bool console_dma_ready;
static uint32_t cursor_column;
static uint32_t cursor_row;
static uint32_t console_columns;
static uint32_t console_rows;

static uint16_t *console_line(uint32_t y)
{
    return (uint16_t *)((uint8_t *)board_framebuffer.pixels +
                        y * board_framebuffer.pitch_bytes);
}

static bool console_dma_init(void)
{
    const uint32_t line_offset = board_framebuffer.pitch_bytes / sizeof(uint16_t) -
                                board_framebuffer.width;

    hlcd_dma2d.Init.Mode = DMA2D_M2M;
    hlcd_dma2d.Init.ColorMode = DMA2D_OUTPUT_RGB565;
    hlcd_dma2d.Init.OutputOffset = line_offset;
    hlcd_dma2d.LayerCfg[1].InputColorMode = DMA2D_INPUT_RGB565;
    hlcd_dma2d.LayerCfg[1].InputOffset = line_offset;

    return HAL_DMA2D_Init(&hlcd_dma2d) == HAL_OK &&
           HAL_DMA2D_ConfigLayer(&hlcd_dma2d, 1U) == HAL_OK;
}

static void console_scroll(uint32_t rows)
{
    const uint32_t height = Font16.Height;
    const size_t row_bytes = (size_t)height * board_framebuffer.pitch_bytes;
    uint32_t row = 0U;

    __DSB();
    if (console_dma_ready) {
        // Copy one text row at a time so each DMA source and destination are disjoint.
        for (; row < rows; row++) {
            const uint32_t y = CONSOLE_MARGIN + row * height;
            const uint32_t source = (uint32_t)(uintptr_t)console_line(y + height);
            const uint32_t destination = (uint32_t)(uintptr_t)console_line(y);

            if (HAL_DMA2D_Start(&hlcd_dma2d, source, destination,
                                 board_framebuffer.width, height) != HAL_OK ||
                HAL_DMA2D_PollForTransfer(&hlcd_dma2d, CONSOLE_DMA_TIMEOUT_MS) != HAL_OK) {
                if (HAL_DMA2D_Abort(&hlcd_dma2d) != HAL_OK) {
                    __HAL_RCC_DMA2D_FORCE_RESET();
                    __HAL_RCC_DMA2D_RELEASE_RESET();
                }
                console_dma_ready = false;
                break;
            }
        }
    }

    if (row < rows) {
        const uint32_t y = CONSOLE_MARGIN + row * height;
        memmove(console_line(y), console_line(y + height), (rows - row) * row_bytes);
    }
    memset(console_line(CONSOLE_MARGIN + rows * height), 0, row_bytes);
}

static void console_newline(void)
{
    cursor_column = 0U;
    if (++cursor_row < console_rows) {
        return;
    }

    cursor_row = console_rows - 1U;
    console_scroll(cursor_row);
}

static void console_putchar(unsigned char ch)
{
    if (cursor_column == console_columns) {
        console_newline();
    }

    if (ch < ' ' || ch > '~') {
        ch = '?';
    }

    const uint32_t row_bytes = (Font16.Width + 7U) / 8U;
    const uint8_t *glyph = Font16.table + (ch - ' ') * Font16.Height * row_bytes;
    const uint32_t x = CONSOLE_MARGIN + cursor_column * Font16.Width;
    const uint32_t y = CONSOLE_MARGIN + cursor_row * Font16.Height;
    for (uint32_t row = 0U; row < Font16.Height; row++) {
        uint16_t *pixels = console_line(y + row) + x;
        const uint8_t *bits = glyph + row * row_bytes;
        for (uint32_t column = 0U; column < Font16.Width; column++) {
            pixels[column] = (bits[column / 8U] & (0x80U >> (column % 8U))) != 0U
                ? CONSOLE_FOREGROUND : 0U;
        }
    }
    cursor_column++;
}

void board_console_init(void)
{
    console_columns = (board_framebuffer.width - 2U * CONSOLE_MARGIN) / Font16.Width;
    console_rows = (board_framebuffer.height - 2U * CONSOLE_MARGIN) / Font16.Height;
    cursor_column = 0U;
    cursor_row = 0U;
    console_dma_ready = console_dma_init();

    setvbuf(stdout, NULL, _IONBF, 0);
    setvbuf(stderr, NULL, _IONBF, 0);
    console_active = true;
}

void board_console_stop(void)
{
    console_active = false;
}

void board_console_write(const char *text, size_t length)
{
    if (!console_active) {
        return;
    }

    while (length-- != 0U) {
        unsigned char ch = (unsigned char)*text++;
        switch (ch) {
        case '\r':
            cursor_column = 0U;
            break;
        case '\n':
            console_newline();
            break;
        case '\t': {
            uint32_t spaces = CONSOLE_TAB_WIDTH - cursor_column % CONSOLE_TAB_WIDTH;
            while (spaces-- != 0U) {
                console_putchar(' ');
            }
            break;
        }
        default:
            if (ch >= ' ') {
                console_putchar(ch);
            }
            break;
        }
    }
    __DSB();
}

#ifndef IOQ3_STM32_GAME
ssize_t _write(int fd, const void *buffer, size_t length)
{
    if (fd != STDOUT_FILENO && fd != STDERR_FILENO) {
        errno = EBADF;
        return -1;
    }

    board_console_write(buffer, length);
    return (ssize_t)length;
}
#endif
