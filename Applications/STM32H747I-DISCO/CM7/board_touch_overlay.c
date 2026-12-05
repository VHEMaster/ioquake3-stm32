#include "board_startup.h"
#include "board_touch.h"
#include "stm32h747i_discovery_lcd.h"

#define OVERLAY_LAYER 1U
#define STICK_TILE_SIZE 160U
#define BUTTON_TILE_SIZE 80U
#define OVERLAY_DMA_TIMEOUT_MS 20U

static bool overlay_ready;
static volatile bool overlay_visible;
static uint8_t displayed_controls;
static uint8_t displayed_thumbs;
static board_touch_point_t thumb_positions[2];
static uint16_t overlay[BOARD_TOUCH_OVERLAY_HEIGHT][BOARD_TOUCH_WIDTH]
    __attribute__((section(".touch_overlay"), aligned(32)));

volatile uint32_t board_touch_overlay_errors;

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
    const bool stick = control <= BOARD_TOUCH_LOOK;
    const int radius = stick ? BOARD_TOUCH_STICK_RADIUS : BOARD_TOUCH_BUTTON_RADIUS;
    const int distance = x * x + y * y;
    if (distance > radius * radius) {
        return 0U;
    }
    if (stick) {
        const int inner = radius - 3;
        return distance >= inner * inner ? 0x99c6e5ffU : 0U;
    }

    const int ax = x < 0 ? -x : x;
    bool glyph;
    if (control == BOARD_TOUCH_FIRE) {
        glyph = distance <= 8 * 8 || (distance >= 13 * 13 && distance <= 16 * 16);
    } else {
        glyph = (ax <= 3 && y >= -13 && y <= 16) ||
                (y <= 4 && ax - y >= 12 && ax - y <= 16);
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
    const unsigned size = control <= BOARD_TOUCH_LOOK ? STICK_TILE_SIZE : BUTTON_TILE_SIZE;
    const int half = (int)size / 2;
    _Alignas(32) uint32_t sprite[size][size];
    for (unsigned y = 0; y < size; ++y) {
        for (unsigned x = 0; x < size; ++x) {
            sprite[y][x] = tile_pixel(control, (int)x - half, (int)y - half, pressed);
        }
    }
    SCB_CleanDCache_by_Addr((uint32_t *)sprite, sizeof(sprite));
    const board_touch_point_t center = board_touch_centers[control];
    uint16_t *destination = &overlay[center.y - half - BOARD_TOUCH_OVERLAY_Y][center.x - half];
    return dma_blit(DMA2D_M2M_PFC, (uint32_t)(uintptr_t)sprite, destination, size, size);
}

static void paint_thumb(board_touch_point_t center, bool draw)
{
    const int radius = BOARD_TOUCH_THUMB_RADIUS;
    const int inner = radius - 2;
    for (int y = -radius; y <= radius; ++y) {
        uint16_t *row = &overlay[center.y + y - BOARD_TOUCH_OVERLAY_Y][center.x];
        for (int x = -radius; x <= radius; ++x) {
            const int squared = x * x + y * y;
            if (squared <= radius * radius) {
                row[x] = !draw ? 0U : squared >= inner * inner ? 0xecffU : 0xa38bU;
            }
        }
    }
}

void HAL_LTDC_LineEventCallback(LTDC_HandleTypeDef *ltdc)
{
    if (ltdc != &hlcd_ltdc || !overlay_visible) {
        return;
    }
    board_touch_point_t points[2];
    const uint8_t held = board_touch_thumbs(points);
    for (unsigned stick = BOARD_TOUCH_MOVE; stick <= BOARD_TOUCH_LOOK; ++stick) {
        const uint8_t bit = 1U << stick;
        const bool shown = (displayed_thumbs & bit) != 0U;
        const bool pressed = (held & bit) != 0U;
        if (shown && pressed && points[stick].x == thumb_positions[stick].x &&
            points[stick].y == thumb_positions[stick].y) {
            continue;
        }
        if (shown) {
            paint_thumb(thumb_positions[stick], false);
            displayed_thumbs &= ~bit;
        }
        if (pressed) {
            paint_thumb(points[stick], true);
            thumb_positions[stick] = points[stick];
            displayed_thumbs |= bit;
        }
    }
    __DSB();
    HAL_LTDC_ProgramLineEvent(ltdc, ltdc->Init.AccumulatedActiveH + 1U);
}

bool board_touch_overlay_init(void)
{
    _Static_assert(LCD_DEFAULT_WIDTH == BOARD_TOUCH_WIDTH && LCD_DEFAULT_HEIGHT == BOARD_TOUCH_HEIGHT,
                   "Touch coordinates must match the native LCD");
    _Static_assert(sizeof(overlay) <= BOARD_TOUCH_SDRAM_RESERVATION, "Overlay exceeds its SDRAM region");
    if (!dma_blit(DMA2D_R2M, 0U, &overlay[0][0], BOARD_TOUCH_WIDTH, BOARD_TOUCH_OVERLAY_HEIGHT)) {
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
        .WindowY0 = BOARD_TOUCH_OVERLAY_Y,
        .WindowY1 = BOARD_TOUCH_OVERLAY_Y + BOARD_TOUCH_OVERLAY_HEIGHT,
        .PixelFormat = LTDC_PIXEL_FORMAT_ARGB4444,
        .Alpha = 255U,
        .BlendingFactor1 = LTDC_BLENDING_FACTOR1_PAxCA,
        .BlendingFactor2 = LTDC_BLENDING_FACTOR2_PAxCA,
        .FBStartAdress = (uint32_t)(uintptr_t)&overlay[0][0],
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
        for (unsigned control = BOARD_TOUCH_FIRE; control < BOARD_TOUCH_CONTROL_COUNT; ++control) {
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
            if (visible) {
                __HAL_LTDC_CLEAR_FLAG(&hlcd_ltdc, LTDC_FLAG_LI);
                HAL_LTDC_ProgramLineEvent(&hlcd_ltdc, hlcd_ltdc.Init.AccumulatedActiveH + 1U);
            } else {
                __HAL_LTDC_DISABLE_IT(&hlcd_ltdc, LTDC_IT_LI);
                __HAL_LTDC_CLEAR_FLAG(&hlcd_ltdc, LTDC_FLAG_LI);
            }
        }
    }
}
