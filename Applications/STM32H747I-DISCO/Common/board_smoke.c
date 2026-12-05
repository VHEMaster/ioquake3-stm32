#include "stm32h7xx.h"
#include "board_smoke.h"

#if defined(CORE_CM7)
#include "stm32h747i_discovery.h"
#else
static volatile uint32_t ticks;
#endif

volatile uint32_t board_smoke_stage;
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

void board_smoke_run(void)
{
    uint32_t last_tick;

    board_smoke_stage = 1U;
#if defined(CORE_CM7)
    if (HAL_Init() != HAL_OK || BSP_LED_Init(LED1) != BSP_ERROR_NONE) {
#else
    SystemCoreClockUpdate();
    if (SysTick_Config(SystemCoreClock / 1000U) != 0U) {
#endif
        board_smoke_stage = 0xFFFFFFFFU;
        for (;;) {
            __NOP();
        }
    }

    board_smoke_stage = 2U;
    last_tick = board_smoke_ticks();
    for (;;) {
        if ((uint32_t)(board_smoke_ticks() - last_tick) >= 500U) {
            last_tick += 500U;
            board_smoke_heartbeat++;
#if defined(CORE_CM7)
            BSP_LED_Toggle(LED1);
#endif
        }
        __WFI();
    }
}
