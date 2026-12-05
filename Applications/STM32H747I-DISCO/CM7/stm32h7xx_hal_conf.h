#ifndef STM32H7XX_HAL_CONF_H
#define STM32H7XX_HAL_CONF_H

#define HAL_MODULE_ENABLED
#define HAL_CORTEX_MODULE_ENABLED
#define HAL_EXTI_MODULE_ENABLED
#define HAL_FLASH_MODULE_ENABLED
#define HAL_GPIO_MODULE_ENABLED
#define HAL_PWR_MODULE_ENABLED
#define HAL_RCC_MODULE_ENABLED
#define HAL_MDMA_MODULE_ENABLED
#define HAL_QSPI_MODULE_ENABLED
#define HAL_SDRAM_MODULE_ENABLED
#define HAL_SD_MODULE_ENABLED
#ifndef IOQ3_BOARD_SMOKE
#define HAL_DMA_MODULE_ENABLED
#define HAL_DMA2D_MODULE_ENABLED
#define HAL_I2C_MODULE_ENABLED
#define HAL_DSI_MODULE_ENABLED
#define HAL_LTDC_MODULE_ENABLED
#endif

#define HSE_VALUE              25000000UL
#define HSE_STARTUP_TIMEOUT    100UL
#define CSI_VALUE              4000000UL
#define HSI_VALUE              64000000UL
#define LSE_VALUE              32768UL
#define LSE_STARTUP_TIMEOUT    5000UL
#define LSI_VALUE              32000UL
#define EXTERNAL_CLOCK_VALUE   12288000UL

#define TICK_INT_PRIORITY      15U
#define USE_FLASH_ECC          0U
#define USE_HAL_QSPI_REGISTER_CALLBACKS  0U
#define USE_HAL_SDRAM_REGISTER_CALLBACKS 0U
#define USE_HAL_SD_REGISTER_CALLBACKS    0U
#define USE_SD_TRANSCEIVER              0U

#include "stm32h7xx_hal_rcc.h"
#include "stm32h7xx_hal_gpio.h"
#include "stm32h7xx_hal_exti.h"
#include "stm32h7xx_hal_cortex.h"
#include "stm32h7xx_hal_flash.h"
#include "stm32h7xx_hal_pwr.h"
#include "stm32h7xx_hal_mdma.h"
#include "stm32h7xx_hal_qspi.h"
#include "stm32h7xx_hal_sdram.h"
#include "stm32h7xx_hal_sd.h"
#ifndef IOQ3_BOARD_SMOKE
#define USE_HAL_I2C_REGISTER_CALLBACKS   0U
#define USE_HAL_DMA2D_REGISTER_CALLBACKS 0U
#define USE_HAL_DSI_REGISTER_CALLBACKS   0U
#define USE_HAL_LTDC_REGISTER_CALLBACKS  0U
#include "stm32h7xx_hal_dma.h"
#include "stm32h7xx_hal_dma2d.h"
#include "stm32h7xx_hal_i2c.h"
#include "stm32h7xx_hal_dsi.h"
#include "stm32h7xx_hal_ltdc.h"
#endif

#ifdef IOQ3_STM32_GAME
#define HAL_ETH_MODULE_ENABLED
#define USE_HAL_ETH_REGISTER_CALLBACKS 0U
#define ETH_RX_DESC_CNT 16U
#define ETH_TX_DESC_CNT 4U
#include "stm32h7xx_hal_eth.h"

#include "board_audio_config.h"
#if IOQ3_STM32_AUDIO_ENABLED
#define HAL_SAI_MODULE_ENABLED
#define USE_HAL_SAI_REGISTER_CALLBACKS 0U
#include "stm32h7xx_hal_sai.h"
#endif
#endif

#define assert_param(expr) ((void)0U)

#endif
