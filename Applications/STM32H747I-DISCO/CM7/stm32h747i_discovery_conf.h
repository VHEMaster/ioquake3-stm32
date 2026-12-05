#ifndef STM32H747I_DISCO_CONF_H
#define STM32H747I_DISCO_CONF_H

#include "stm32h7xx_hal.h"

#define USE_COM_LOG                    0U
#define USE_BSP_COM_FEATURE            0U

#define LCD_LAYER_0_ADDRESS            0xD0000000U
#define USE_LCD_CTRL_ADV7533            0U
#define USE_DMA2D_TO_FILL_RGB_RECT      0U
#define USE_BSP_CPU_CACHE_MAINTENANCE   0U

#define USE_SD_BUS_WIDE_4B             1U
#define USE_SD_HIGH_PERFORMANCE        0U
#define BSP_SD_IT_PRIORITY             15U
#define BSP_SDRAM_IT_PRIORITY          15U
#define BSP_BUTTON_WAKEUP_IT_PRIORITY  15U
#define BSP_JOY1_SEL_IT_PRIORITY       15U
#define BSP_JOY1_DOWN_IT_PRIORITY      15U
#define BSP_JOY1_LEFT_IT_PRIORITY      15U
#define BSP_JOY1_RIGHT_IT_PRIORITY     15U
#define BSP_JOY1_UP_IT_PRIORITY        15U

#endif
