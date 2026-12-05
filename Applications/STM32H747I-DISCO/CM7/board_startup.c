#include "board_startup.h"

HAL_StatusTypeDef board_clock_init(void)
{
    RCC_OscInitTypeDef osc = {
        .OscillatorType = RCC_OSCILLATORTYPE_HSE | RCC_OSCILLATORTYPE_CSI,
        .HSEState = RCC_HSE_ON,
        .CSIState = RCC_CSI_ON,
        .CSICalibrationValue = RCC_CSICALIBRATION_DEFAULT,
        .PLL = {
            .PLLState = RCC_PLL_ON,
            .PLLSource = RCC_PLLSOURCE_HSE,
            .PLLM = 5,
            .PLLN = 160,
            .PLLP = 2,
            .PLLQ = 4,
            .PLLR = 2,
            .PLLRGE = RCC_PLL1VCIRANGE_2,
            .PLLVCOSEL = RCC_PLL1VCOWIDE
        }
    };
    RCC_ClkInitTypeDef clocks = {
        .ClockType = RCC_CLOCKTYPE_SYSCLK | RCC_CLOCKTYPE_HCLK |
                     RCC_CLOCKTYPE_D1PCLK1 | RCC_CLOCKTYPE_PCLK1 |
                     RCC_CLOCKTYPE_PCLK2 | RCC_CLOCKTYPE_D3PCLK1,
        .SYSCLKSource = RCC_SYSCLKSOURCE_PLLCLK,
        .SYSCLKDivider = RCC_SYSCLK_DIV1,
        .AHBCLKDivider = RCC_HCLK_DIV2,
        .APB3CLKDivider = RCC_APB3_DIV2,
        .APB1CLKDivider = RCC_APB1_DIV2,
        .APB2CLKDivider = RCC_APB2_DIV2,
        .APB4CLKDivider = RCC_APB4_DIV2
    };
    HAL_StatusTypeDef status;

    __HAL_RCC_SYSCFG_CLK_ENABLE();
    __HAL_PWR_VOLTAGESCALING_CONFIG(PWR_REGULATOR_VOLTAGE_SCALE1);

    uint32_t start = HAL_GetTick();
    while (__HAL_PWR_GET_FLAG(PWR_FLAG_VOSRDY) == 0U) {
        if ((HAL_GetTick() - start) >= 100U) {
            return HAL_TIMEOUT;
        }
    }

    status = HAL_RCC_OscConfig(&osc);
    if (status == HAL_OK) {
        status = HAL_RCC_ClockConfig(&clocks, FLASH_LATENCY_4);
    }
    if (status == HAL_OK) {
        HAL_EnableCompensationCell();
    }
    return status;
}
