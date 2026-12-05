#include "stm32h7xx.h"
#include "board_smoke.h"

#if defined(CORE_CM7)
#include "board_startup.h"
#include "stm32h747i_discovery.h"
#else
static volatile uint32_t ticks;
#endif

volatile uint32_t board_smoke_stage;
volatile int32_t board_smoke_status;
volatile uint32_t board_smoke_core_hz;
volatile uint32_t board_smoke_heartbeat;

void SysTick_Handler(void)
{
#if defined(CORE_CM7)
    HAL_IncTick();
#else
    ticks++;
#endif
}

static uint32_t board_smoke_ticks(void)
{
#if defined(CORE_CM7)
    return HAL_GetTick();
#else
    return ticks;
#endif
}

static void board_smoke_stop(int32_t status)
{
    board_smoke_status = status;
    for (;;) {
        __WFI();
    }
}

void board_smoke_run(void)
{
    uint32_t last_tick;

    board_smoke_stage = BOARD_SMOKE_START;
#if defined(CORE_CM7)
    HAL_StatusTypeDef status = HAL_Init();
    if (status != HAL_OK) {
        board_smoke_stop(status);
    }

    int32_t led_status = BSP_LED_Init(LED1);
    if (led_status != BSP_ERROR_NONE) {
        board_smoke_stop(led_status);
    }

    board_smoke_stage = BOARD_SMOKE_CLOCK;
    status = board_clock_init();
    if (status != HAL_OK) {
        BSP_LED_On(LED1);
        board_smoke_stop(status);
    }

    int32_t memory_status = board_memory_init();
    if (memory_status != BSP_ERROR_NONE) {
        BSP_LED_On(LED1);
        board_smoke_stop(memory_status);
    }
    SCB_EnableICache();
    SCB_EnableDCache();
    board_storage_probe();
#else
    SystemCoreClockUpdate();
    if (SysTick_Config(SystemCoreClock / 1000U) != 0U) {
        board_smoke_stop(-1);
    }
#endif

    board_smoke_core_hz = SystemCoreClock;
    board_smoke_stage = BOARD_SMOKE_READY;
    last_tick = board_smoke_ticks();
    for (;;) {
        if ((uint32_t)(board_smoke_ticks() - last_tick) >= 500U) {
            last_tick += 500U;
            board_smoke_heartbeat++;
#if defined(CORE_CM7)
            BSP_LED_Toggle(LED1);
#else
            /* CM4 can boot before CM7 switches the shared clock tree. */
            SystemCoreClockUpdate();
            if (SystemCoreClock != board_smoke_core_hz) {
                if (SysTick_Config(SystemCoreClock / 1000U) != 0U) {
                    board_smoke_stop(-1);
                }
                board_smoke_core_hz = SystemCoreClock;
            }
#endif
        }
        __WFI();
    }
}
