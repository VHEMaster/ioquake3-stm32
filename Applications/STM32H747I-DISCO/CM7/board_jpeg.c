#include <stdlib.h>
#include <string.h>

#include "board_jpeg.h"
#include "stm32h7xx_hal.h"
#include "stm32h747i_discovery_lcd.h"

#define JPEG_DECODE_TIMEOUT_MS 500U
#define JPEG_DMA2D_TIMEOUT_MS 100U
#define CACHE_LINE_BYTES 32U

static uint32_t jpeg_output_bytes;

void HAL_JPEG_DataReadyCallback(JPEG_HandleTypeDef *jpeg, uint8_t *buffer, uint32_t bytes)
{
    (void)jpeg;
    (void)buffer;
    jpeg_output_bytes += bytes;
}

static bool board_jpeg_read_mcus(uint8_t *input, uint32_t size, uint8_t *mcus, uint32_t capacity,
                                uint32_t width, uint32_t height, uint32_t subsampling)
{
    JPEG_HandleTypeDef jpeg = { .Instance = JPEG };
    JPEG_ConfTypeDef info;

    __HAL_RCC_JPGDECEN_CLK_ENABLE();
    __HAL_RCC_JPGDECRST_FORCE_RESET();
    __HAL_RCC_JPGDECRST_RELEASE_RESET();

    jpeg_output_bytes = 0U;
    const bool decoded =
        HAL_JPEG_Init(&jpeg) == HAL_OK &&
        HAL_JPEG_Decode(&jpeg, input, size, mcus, capacity, JPEG_DECODE_TIMEOUT_MS) == HAL_OK &&
        HAL_JPEG_GetInfo(&jpeg, &info) == HAL_OK &&
        info.ImageWidth == width && info.ImageHeight == height &&
        info.ColorSpace == JPEG_YCBCR_COLORSPACE && info.ChromaSubsampling == subsampling &&
        jpeg_output_bytes == capacity;

    __HAL_RCC_JPGDECRST_FORCE_RESET();
    __HAL_RCC_JPGDECRST_RELEASE_RESET();
    __HAL_RCC_JPGDECEN_CLK_DISABLE();
    return decoded;
}

static bool board_jpeg_convert(uint8_t *mcus, size_t mcu_bytes, uint8_t *rgba,
                               uint32_t width, uint32_t height, uint32_t subsampling)
{
    if (HAL_DMA2D_GetState(&hlcd_dma2d) != HAL_DMA2D_STATE_READY ||
        (hlcd_dma2d.Instance->CR & DMA2D_CR_START) != 0U) {
        return false;
    }

    const DMA2D_InitTypeDef saved_init = hlcd_dma2d.Init;
    const DMA2D_LayerCfgTypeDef saved_layer = hlcd_dma2d.LayerCfg[1];
    hlcd_dma2d.Init.Mode = DMA2D_M2M_PFC;
    hlcd_dma2d.Init.ColorMode = DMA2D_OUTPUT_ARGB8888;
    hlcd_dma2d.Init.OutputOffset = 0U;
    // Little-endian ABGR words give the RGBA byte order used by the renderer.
    hlcd_dma2d.Init.RedBlueSwap = DMA2D_RB_SWAP;
    hlcd_dma2d.Init.AlphaInverted = DMA2D_REGULAR_ALPHA;
    hlcd_dma2d.LayerCfg[1].InputOffset = 0U;
    hlcd_dma2d.LayerCfg[1].InputColorMode = DMA2D_INPUT_YCBCR;
    hlcd_dma2d.LayerCfg[1].ChromaSubSampling = subsampling;
    hlcd_dma2d.LayerCfg[1].AlphaMode = DMA2D_REPLACE_ALPHA;
    hlcd_dma2d.LayerCfg[1].InputAlpha = 255U;
    hlcd_dma2d.LayerCfg[1].RedBlueSwap = DMA2D_RB_REGULAR;
    hlcd_dma2d.LayerCfg[1].AlphaInverted = DMA2D_REGULAR_ALPHA;

    const uintptr_t out_start = (uintptr_t)rgba & ~(uintptr_t)(CACHE_LINE_BYTES - 1U);
    const uintptr_t out_end = ((uintptr_t)rgba + width * height * 4U + CACHE_LINE_BYTES - 1U) &
                              ~(uintptr_t)(CACHE_LINE_BYTES - 1U);
    const int32_t cache_size = (int32_t)(out_end - out_start);
    SCB_CleanDCache_by_Addr((uint32_t *)mcus, (int32_t)mcu_bytes);
    SCB_CleanInvalidateDCache_by_Addr((uint32_t *)out_start, cache_size);

    const bool converted =
        HAL_DMA2D_Init(&hlcd_dma2d) == HAL_OK &&
        HAL_DMA2D_ConfigLayer(&hlcd_dma2d, 1U) == HAL_OK &&
        HAL_DMA2D_Start(&hlcd_dma2d, (uint32_t)(uintptr_t)mcus, (uint32_t)(uintptr_t)rgba,
                        width, height) == HAL_OK &&
        HAL_DMA2D_PollForTransfer(&hlcd_dma2d, JPEG_DMA2D_TIMEOUT_MS) == HAL_OK;

    if ((hlcd_dma2d.Instance->CR & DMA2D_CR_START) != 0U &&
        HAL_DMA2D_Abort(&hlcd_dma2d) != HAL_OK) {
        __HAL_RCC_DMA2D_FORCE_RESET();
        __HAL_RCC_DMA2D_RELEASE_RESET();
    }
    SCB_InvalidateDCache_by_Addr((uint32_t *)out_start, cache_size);

    hlcd_dma2d.Init = saved_init;
    hlcd_dma2d.LayerCfg[1] = saved_layer;
    const bool restored = HAL_DMA2D_Init(&hlcd_dma2d) == HAL_OK &&
                          HAL_DMA2D_ConfigLayer(&hlcd_dma2d, 1U) == HAL_OK;
    return converted && restored;
}

bool board_jpeg_decode(const uint8_t *input, size_t size, uint32_t width, uint32_t height,
                       unsigned int horizontal_sampling, unsigned int vertical_sampling,
                       uint8_t *rgba)
{
    if (!input || !rgba || size < 4U || size > UINT32_MAX - 3U ||
        !width || !height || width > 1024U || height > 1024U ||
        (horizontal_sampling != 1U && horizontal_sampling != 2U) ||
        (vertical_sampling != 1U && vertical_sampling != 2U) ||
        (horizontal_sampling == 1U && vertical_sampling == 2U)) {
        return false;
    }

    const uint32_t mcu_width = 8U * horizontal_sampling;
    const uint32_t mcu_height = 8U * vertical_sampling;
    if (width % mcu_width != 0U || height % mcu_height != 0U) {
        return false;
    }

    const uint32_t jpeg_sampling = vertical_sampling == 2U ? JPEG_420_SUBSAMPLING :
                                   horizontal_sampling == 2U ? JPEG_422_SUBSAMPLING : JPEG_444_SUBSAMPLING;
    const uint32_t dma_sampling = vertical_sampling == 2U ? DMA2D_CSS_420 :
                                  horizontal_sampling == 2U ? DMA2D_CSS_422 : DMA2D_NO_CSS;
    const uint32_t mcu_bytes = (width / mcu_width) * (height / mcu_height) * (mcu_width * mcu_height + 128U);
    uint8_t *const storage = malloc(mcu_bytes + CACHE_LINE_BYTES - 1U);
    if (!storage) {
        return false;
    }

    uint8_t *const mcus = (uint8_t *)(((uintptr_t)storage + CACHE_LINE_BYTES - 1U) &
                                     ~(uintptr_t)(CACHE_LINE_BYTES - 1U));
    const uint32_t padded_size = ((uint32_t)size + 3U) & ~3U;
    uint8_t *padded_input = NULL;
    if (padded_size != size) {
        padded_input = malloc(padded_size);
        if (!padded_input) {
            free(storage);
            return false;
        }
        memcpy(padded_input, input, size);
        memset(padded_input + size, 0, padded_size - size);
        input = padded_input;
    }

    // The polling HAL reads input into the peripheral FIFO on the CPU.
    const bool decoded = board_jpeg_read_mcus((uint8_t *)input, padded_size, mcus,
                                            mcu_bytes, width, height, jpeg_sampling);
    free(padded_input);
    const bool converted = decoded && board_jpeg_convert(mcus, mcu_bytes, rgba, width, height, dma_sampling);
    free(storage);
    return converted;
}
