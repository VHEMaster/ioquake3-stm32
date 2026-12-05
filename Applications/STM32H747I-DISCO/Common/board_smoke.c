#include "stm32h7xx.h"
#include "board_smoke.h"

volatile uint32_t board_smoke_stage;
volatile uint32_t board_smoke_heartbeat;
static volatile uint32_t ticks;

void SysTick_Handler(void)
{
    ticks++;
}

void board_smoke_run(void)
{
    uint32_t last_tick;

    board_smoke_stage = 1U;
    SystemCoreClockUpdate();

#if defined(CORE_CM7)
    /* H747I-DISCO LED1 (green): PI12, from the ST BSP. */
    RCC->AHB4ENR |= RCC_AHB4ENR_GPIOIEN;
    (void)RCC->AHB4ENR;
    GPIOI->BSRR = 1UL << (12U + 16U);
    GPIOI->MODER = (GPIOI->MODER & ~(3UL << 24U)) | (1UL << 24U);
#endif

    if (SysTick_Config(SystemCoreClock / 1000U) != 0U) {
        board_smoke_stage = 0xFFFFFFFFU;
        for (;;) {
            __NOP();
        }
    }

    board_smoke_stage = 2U;
    last_tick = ticks;
    for (;;) {
        if ((uint32_t)(ticks - last_tick) >= 500U) {
            last_tick += 500U;
            board_smoke_heartbeat++;
#if defined(CORE_CM7)
            GPIOI->BSRR = 1UL << ((board_smoke_heartbeat & 1U) ? 12U : 28U);
#endif
        }
        __WFI();
    }
}
