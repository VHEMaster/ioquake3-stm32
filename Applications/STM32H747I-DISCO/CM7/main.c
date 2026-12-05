#include "stm32h7xx.h"

#ifdef IOQ3_BOARD_SMOKE
#include "board_smoke.h"
#else
#include "board_platform.h"
#include "board_startup.h"
#include "stm32h747i_discovery.h"

volatile enum board_startup_stage board_startup_stage;
volatile int32_t board_startup_status;
volatile FRESULT board_storage_status = FR_NOT_READY;

void SysTick_Handler(void)
{
    HAL_IncTick();
}

uint32_t board_milliseconds(void)
{
    return HAL_GetTick();
}

static void board_require(int32_t status)
{
    if (status != 0) {
        board_startup_status = status;
        if (board_startup_stage > BOARD_STARTUP_LED) {
            BSP_LED_On(LED1);
        }
        for (;;) {
            __WFI();
        }
    }
}
#endif

int main(void)
{
    SCB_EnableICache();
#ifdef IOQ3_BOARD_SMOKE
    board_smoke_run();
    return 0;
#else
    board_startup_stage = BOARD_STARTUP_HAL;
    board_require(HAL_Init());

    board_startup_stage = BOARD_STARTUP_LED;
    board_require(BSP_LED_Init(LED1));

    board_startup_stage = BOARD_STARTUP_CLOCK;
    board_require(board_clock_init());

    board_startup_stage = BOARD_STARTUP_MEMORY;
    board_require(board_memory_init());
    SCB_EnableDCache();

    board_startup_stage = BOARD_STARTUP_DISPLAY;
    board_require(board_display_init());

    board_startup_stage = BOARD_STARTUP_INPUT;
    board_require(BSP_JOY_Init(JOY1, JOY_MODE_GPIO, JOY_ALL));

    board_startup_stage = BOARD_STARTUP_STORAGE;
    board_storage_status = board_storage_mount();

    board_startup_stage = BOARD_STARTUP_RUNNING;
    for (;;) {
        __WFI();
    }
#endif
}
