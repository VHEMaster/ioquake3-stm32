#include "stm32h7xx.h"

#ifdef IOQ3_BOARD_SMOKE
#include "board_smoke.h"
#else
#include <stdio.h>
#include "board_console.h"
#include "board_platform.h"
#include "board_startup.h"
#include "stm32h747i_discovery.h"

#if defined(IOQ3_STM32_GAME)
#include "board_buttons.h"
#include "board_touch.h"

void board_game_run(void);
#elif defined(IOQ3_STM32_SWGL_DEMO)
void board_swgl_demo(void);
#endif

volatile enum board_startup_stage board_startup_stage;
volatile int32_t board_startup_status;
volatile FRESULT board_storage_status = FR_NOT_READY;

void SysTick_Handler(void)
{
    HAL_IncTick();
#ifdef IOQ3_STM32_GAME
    board_buttons_tick();
    board_touch_tick();
#endif
}

uint32_t board_milliseconds(void)
{
    return HAL_GetTick();
}

static void board_halt(void)
{
    for (;;) {
    }
}

static void board_require(int32_t status)
{
    if (status != 0) {
        board_startup_status = status;
        fprintf(stderr, "Startup failed at stage %d (status %ld)\n",
                (int)board_startup_stage, (long)status);
        if (board_startup_stage > BOARD_STARTUP_LED) {
            BSP_LED_On(LED1);
        }
        board_halt();
    }
}
#endif

int main(void)
{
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
    SCB_EnableICache();
    SCB_EnableDCache();

    board_startup_stage = BOARD_STARTUP_DISPLAY;
    board_require(board_display_init());
    board_console_init();
    puts("Hello World! This is ioquake3 project!");

#ifndef IOQ3_STM32_GAME
    board_startup_stage = BOARD_STARTUP_INPUT;
    board_require(BSP_JOY_Init(JOY1, JOY_MODE_GPIO, JOY_ALL));
#endif

    board_startup_stage = BOARD_STARTUP_STORAGE;
    board_storage_status = board_storage_mount();
    if (board_storage_status == FR_OK) {
        puts("microSD mounted.");
    } else {
        fprintf(stderr, "microSD mount failed (FatFs status %d)\n", (int)board_storage_status);
    }

    board_startup_stage = BOARD_STARTUP_RUNNING;
#if defined(IOQ3_STM32_GAME)
    if (board_storage_status == FR_OK) {
        board_game_run();
    }
    board_halt();
#elif defined(IOQ3_STM32_SWGL_DEMO)
    board_swgl_demo();
    board_halt();
#else
    for (;;) {
        __WFI();
    }
#endif
#endif
}

