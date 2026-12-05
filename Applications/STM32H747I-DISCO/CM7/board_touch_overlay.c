#include "board_startup.h"
#include "board_touch.h"
#include "stm32h747i_discovery_lcd.h"

#define OVERLAY_LAYER 1U
#define OVERLAY_Y (BOARD_TOUCH_HEIGHT - BOARD_TOUCH_OVERLAY_HEIGHT)
#define TILE_SIZE 80U
#define TILE_HALF ((int)TILE_SIZE / 2)
#define OVERLAY_DMA_TIMEOUT_MS 20U

static bool overlay_ready, overlay_visible;
static uint8_t displayed_controls;

volatile uint32_t board_touch_overlay_errors;

static uint16_t *overlay_pixels(void)
{
    return (uint16_t *)(LCD_LAYER_0_ADDRESS + BOARD_FRAMEBUFFER_RESERVATION -
                        BOARD_TOUCH_OVERLAY_BYTES);
}

static bool dma_blit(uint32_t mode, uint32_t source, uint16_t *destination,
                     uint32_t width, uint32_t height)
{
    /* The board's LCD code and the overlay use DMA2D from the main thread. */
    if ((hlcd_dma2d.Instance->CR & DMA2D_CR_START) != 0U) {
        return false;
    }

    hlcd_dma2d.Init = (DMA2D_InitTypeDef) {
        .Mode = mode,
        .ColorMode = DMA2D_OUTPUT_ARGB4444,
        .OutputOffset = BOARD_TOUCH_WIDTH - width
    };
    hlcd_dma2d.LayerCfg[1] = (DMA2D_LayerCfgTypeDef) {
        .InputColorMode = DMA2D_INPUT_ARGB8888,
        .AlphaMode = DMA2D_NO_MODIF_ALPHA,
        .InputAlpha = 0xffU
    };
    if (HAL_DMA2D_Init(&hlcd_dma2d) != HAL_OK ||
        (mode != DMA2D_R2M && HAL_DMA2D_ConfigLayer(&hlcd_dma2d, 1U) != HAL_OK) ||
        HAL_DMA2D_Start(&hlcd_dma2d, source, (uint32_t)(uintptr_t)destination,
                        width, height) != HAL_OK) {
        return false;
    }
    if (HAL_DMA2D_PollForTransfer(&hlcd_dma2d, OVERLAY_DMA_TIMEOUT_MS) == HAL_OK) {
        return true;
    }

    /* A failed transfer must release its stack-backed source before returning. */
    if (HAL_DMA2D_Abort(&hlcd_dma2d) != HAL_OK) {
        __HAL_RCC_DMA2D_FORCE_RESET();
        __HAL_RCC_DMA2D_RELEASE_RESET();
    }
    return false;
}

static uint32_t tile_pixel(enum board_touch_control control, int x, int y, bool pressed)
{
    const int radius = control <= BOARD_TOUCH_LOOK ? 39 : 35;
    const int distance = x * x + y * y;
    if (distance > radius * radius) {
        return 0U;
    }

    const int ax = x < 0 ? -x : x;
    const int ay = y < 0 ? -y : y;
    bool glyph;
    switch (control) {
    case BOARD_TOUCH_MOVE:
        glyph = (ax <= 3 && ay <= 17) || (ay <= 3 && ax <= 17) ||
                (ax + ay >= 14 && ax + ay <= 17 && (ax <= 7 || ay <= 7));
        break;
    case BOARD_TOUCH_LOOK:
        glyph = (distance >= 12 * 12 && distance <= 15 * 15) ||
                ((ax <= 2 || ay <= 2) && distance <= 20 * 20 && distance > 15 * 15);
        break;
    case BOARD_TOUCH_FIRE:
        glyph = distance <= 8 * 8 || (distance >= 13 * 13 && distance <= 16 * 16);
        break;
    default:
        glyph = (ax <= 3 && y >= -13 && y <= 16) ||
                (y <= 4 && ax - y >= 12 && ax - y <= 16);
        break;
    }
    if (glyph) {
        return pressed ? 0xfff0ffffU : 0xccffffffU;
    }
    if (distance >= (radius - 3) * (radius - 3)) {
        return pressed ? 0xff66ddffU : 0x99c6e5ffU;
    }
    return pressed ? 0x99245d77U : 0x550c1826U;
}

static bool draw_tile(enum board_touch_control control, bool pressed)
{
    _Alignas(32) uint32_t sprite[TILE_SIZE][TILE_SIZE];
    for (unsigned y = 0; y < TILE_SIZE; ++y) {
        for (unsigned x = 0; x < TILE_SIZE; ++x) {
            sprite[y][x] = tile_pixel(control, (int)x - TILE_HALF, (int)y - TILE_HALF, pressed);
        }
    }
    SCB_CleanDCache_by_Addr((uint32_t *)sprite, sizeof(sprite));
    const board_touch_point_t center = board_touch_centers[control];
    uint16_t *destination = overlay_pixels() +
        (center.y - TILE_HALF - OVERLAY_Y) * BOARD_TOUCH_WIDTH + center.x - TILE_HALF;
    return dma_blit(DMA2D_M2M_PFC, (uint32_t)(uintptr_t)sprite, destination,
                    TILE_SIZE, TILE_SIZE);
}

bool board_touch_overlay_init(void)
{
    _Static_assert(LCD_DEFAULT_WIDTH == BOARD_TOUCH_WIDTH && LCD_DEFAULT_HEIGHT == BOARD_TOUCH_HEIGHT,
                   "Touch coordinates must match the native LCD");
    if (!dma_blit(DMA2D_R2M, 0U, overlay_pixels(), BOARD_TOUCH_WIDTH, BOARD_TOUCH_OVERLAY_HEIGHT)) {
        return false;
    }
    for (unsigned control = 0; control < BOARD_TOUCH_CONTROL_COUNT; ++control) {
        if (!draw_tile(control, false)) {
            return false;
        }
    }
    LTDC_LayerCfgTypeDef layer = {
        .WindowX0 = 0U,
        .WindowX1 = BOARD_TOUCH_WIDTH,
        .WindowY0 = OVERLAY_Y,
        .WindowY1 = BOARD_TOUCH_HEIGHT,
        .PixelFormat = LTDC_PIXEL_FORMAT_ARGB4444,
        .Alpha = 255U,
        .BlendingFactor1 = LTDC_BLENDING_FACTOR1_PAxCA,
        .BlendingFactor2 = LTDC_BLENDING_FACTOR2_PAxCA,
        .FBStartAdress = (uint32_t)(uintptr_t)overlay_pixels(),
        .ImageWidth = BOARD_TOUCH_WIDTH,
        .ImageHeight = BOARD_TOUCH_OVERLAY_HEIGHT
    };
    if (HAL_LTDC_ConfigLayer_NoReload(&hlcd_ltdc, &layer, OVERLAY_LAYER) != HAL_OK) {
        return false;
    }
    __HAL_LTDC_LAYER_DISABLE(&hlcd_ltdc, OVERLAY_LAYER);
    overlay_ready = HAL_LTDC_Reload(&hlcd_ltdc, LTDC_RELOAD_IMMEDIATE) == HAL_OK;
    return overlay_ready;
}

void board_touch_overlay_update(bool visible, uint8_t held)
{
    if (!overlay_ready) {
        return;
    }
    if (visible) {
        for (unsigned control = 0; control < BOARD_TOUCH_CONTROL_COUNT; ++control) {
            const uint8_t bit = 1U << control;
            if ((held ^ displayed_controls) & bit) {
                if (draw_tile(control, (held & bit) != 0U)) {
                    displayed_controls ^= bit;
                } else {
                    ++board_touch_overlay_errors;
                }
            }
        }
    }
    if (visible != overlay_visible) {
        if (visible) {
            __HAL_LTDC_LAYER_ENABLE(&hlcd_ltdc, OVERLAY_LAYER);
        } else {
            __HAL_LTDC_LAYER_DISABLE(&hlcd_ltdc, OVERLAY_LAYER);
        }
        if (HAL_LTDC_Reload(&hlcd_ltdc, LTDC_RELOAD_VERTICAL_BLANKING) == HAL_OK) {
            overlay_visible = visible;
        }
    }
}
