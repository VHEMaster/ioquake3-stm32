#include <string.h>
#include "board_platform.h"
#include "board_startup.h"
#ifdef IOQ3_STM32_GAME
#include "board_touch.h"
_Static_assert(BOARD_TOUCH_WIDTH * BOARD_TOUCH_HEIGHT * sizeof(uint16_t) +
               BOARD_TOUCH_OVERLAY_BYTES <= BOARD_FRAMEBUFFER_RESERVATION,
               "LCD layers must fit in non-cacheable SDRAM");
#endif
#include "stm32h747i_discovery_lcd.h"
#include "stm32h747i_discovery_sdram.h"

#define LCD_INSTANCE 0U
#define FRAMEBUFFER_PITCH (LCD_DEFAULT_WIDTH * sizeof(uint16_t))
#define FRAMEBUFFER_BYTES (LCD_DEFAULT_HEIGHT * FRAMEBUFFER_PITCH)

typedef char framebuffer_must_fit[(FRAMEBUFFER_BYTES <= BOARD_FRAMEBUFFER_RESERVATION &&
                                    BOARD_FRAMEBUFFER_RESERVATION < SDRAM_DEVICE_SIZE &&
                                    LCD_LAYER_0_ADDRESS == SDRAM_DEVICE_ADDR) ? 1 : -1];

const board_framebuffer_t board_framebuffer = {
    .pixels = (uint16_t *)LCD_LAYER_0_ADDRESS,
    .width = LCD_DEFAULT_WIDTH,
    .height = LCD_DEFAULT_HEIGHT,
    .pitch_bytes = FRAMEBUFFER_PITCH
};

const board_memory_span_t board_game_memory = {
    .base = (void *)(SDRAM_DEVICE_ADDR + BOARD_FRAMEBUFFER_RESERVATION),
    .size = SDRAM_DEVICE_SIZE - BOARD_FRAMEBUFFER_RESERVATION
};

int32_t board_display_init(void)
{
    memset(board_framebuffer.pixels, 0, FRAMEBUFFER_BYTES);
    __DSB();

    int32_t status = BSP_LCD_InitEx(LCD_INSTANCE, LCD_ORIENTATION_LANDSCAPE,
                                    LCD_PIXEL_FORMAT_RGB565,
                                    board_framebuffer.width, board_framebuffer.height);
    return status == BSP_ERROR_NONE ? BSP_LCD_DisplayOn(LCD_INSTANCE) : status;
}

void LTDC_IRQHandler(void)
{
    HAL_LTDC_IRQHandler(&hlcd_ltdc);
}

void LTDC_ER_IRQHandler(void)
{
    HAL_LTDC_IRQHandler(&hlcd_ltdc);
}

void DMA2D_IRQHandler(void)
{
    HAL_DMA2D_IRQHandler(&hlcd_dma2d);
}

void DSI_IRQHandler(void)
{
    HAL_DSI_IRQHandler(&hlcd_dsi);
}
