#include <string.h>
#include <stdbool.h>

#include "board_console.h"
#include "board_platform.h"
#include "board_startup.h"
#include "Portable.h"
#include "stm32h7xx.h"
#include "stm32h747i_discovery_lcd.h"
#include "swgl_display.h"

volatile uint32_t board_lcd_copied_frames;
volatile uint32_t board_lcd_copy_errors;
static bool dma_ready;

static void frame_copy_complete(DMA2D_HandleTypeDef *dma)
{
    (void)dma;
    board_lcd_copied_frames++;
}

static void frame_copy_error(DMA2D_HandleTypeDef *dma)
{
    (void)dma;
    board_lcd_copy_errors++;
}

static bool frame_dma_init(void)
{
    hlcd_dma2d.Init.Mode = DMA2D_M2M_PFC;
    hlcd_dma2d.Init.ColorMode = DMA2D_OUTPUT_RGB565;
    hlcd_dma2d.Init.OutputOffset = LCD_DEFAULT_WIDTH - BOARD_SWGL_WIDTH;
    hlcd_dma2d.LayerCfg[1].InputColorMode = DMA2D_INPUT_ARGB8888;
    hlcd_dma2d.LayerCfg[1].InputOffset = 0U;
    hlcd_dma2d.LayerCfg[1].AlphaMode = DMA2D_NO_MODIF_ALPHA;
    hlcd_dma2d.LayerCfg[1].InputAlpha = 0U;

    if (HAL_DMA2D_Init(&hlcd_dma2d) != HAL_OK ||
        HAL_DMA2D_ConfigLayer(&hlcd_dma2d, 1U) != HAL_OK) {
        return false;
    }
    hlcd_dma2d.XferCpltCallback = frame_copy_complete;
    hlcd_dma2d.XferErrorCallback = frame_copy_error;
    return true;
}

volatile float DEBUG_DIFF = 0;

void board_swgl_present(void)
{
  if (!dma_ready) {
      board_console_stop();
      dma_ready = frame_dma_init();
      if (!dma_ready) {
          board_lcd_copy_errors++;
          return;
      }
      CoreDebug->DEMCR |= CoreDebug_DEMCR_TRCENA_Msk;
      DWT->CYCCNT = 0;
      DWT->CTRL |= DWT_CTRL_CYCCNTENA_Msk;
  }


    int stride;
    const unsigned int *source = swgl_present(&stride);
    if (!source) {
        return;
    }

    board_console_stop();


    /*
    SCB_CleanDCache();
    __HAL_DMA2D_CLEAR_FLAG(&hlcd_dma2d, DMA2D_FLAG_TC | DMA2D_FLAG_TE | DMA2D_FLAG_CE);
    if (HAL_DMA2D_Start_IT(&hlcd_dma2d, (uint32_t)(uintptr_t)source,
                           (uint32_t)(uintptr_t)board_framebuffer.pixels,
                           BOARD_SWGL_WIDTH, BOARD_SWGL_HEIGHT) != HAL_OK) {
        frame_copy_error(&hlcd_dma2d);
    }
    */


    uint32_t start = DWT->CYCCNT;

    uint16_t scanline[BOARD_SWGL_WIDTH * BOARD_SWGL_SCALE];
    uint8_t *const lcd = (uint8_t *)board_framebuffer.pixels;
    const size_t row_pitch = board_framebuffer.pitch_bytes;
    for (unsigned int y = 0; y < BOARD_SWGL_HEIGHT; y++) {
        const unsigned int *row = source + y * stride;
        for (unsigned int x = 0; x < BOARD_SWGL_WIDTH; x++) {
            uint32_t color = row[x];
            uint16_t rgb565 = ((color >> 8) & 0xf800U) | ((color >> 5) & 0x07e0U) |
                              ((color >> 3) & 0x001fU);
            for(unsigned int i = 0; i < BOARD_SWGL_SCALE; i++) {
              scanline[x * BOARD_SWGL_SCALE + i] = rgb565;
            }
        }
        const unsigned int first_row = y * BOARD_SWGL_SCALE;
        for (unsigned int i = 0; i < BOARD_SWGL_SCALE; i++) {
            memcpy(lcd + (first_row + i) * row_pitch, scanline, sizeof(scanline));
        }
    }
    SCB_CleanDCache();

    uint32_t stop = DWT->CYCCNT;
    DEBUG_DIFF = (float)(stop - start) / 400000.0f;

}

void board_swgl_stop(void)
{
    if (!dma_ready) {
        return;
    }

    // Cancel a queued line event before returning the LCD buffer to the console.
    __HAL_LTDC_DISABLE_IT(&hlcd_ltdc, LTDC_IT_LI);
    __HAL_LTDC_CLEAR_FLAG(&hlcd_ltdc, LTDC_FLAG_LI);
    if ((hlcd_dma2d.Instance->CR & DMA2D_CR_START) != 0U &&
        HAL_DMA2D_Abort(&hlcd_dma2d) != HAL_OK) {
        __HAL_RCC_DMA2D_FORCE_RESET();
        __HAL_RCC_DMA2D_RELEASE_RESET();
    }
    dma_ready = false;
}
