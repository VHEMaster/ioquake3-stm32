#ifndef BOARD_STARTUP_H
#define BOARD_STARTUP_H

#include "stm32h7xx_hal.h"

#define BOARD_FRAMEBUFFER_MPU_SIZE MPU_REGION_SIZE_1MB
#define BOARD_FRAMEBUFFER_RESERVATION (1UL << (BOARD_FRAMEBUFFER_MPU_SIZE + 1U))

HAL_StatusTypeDef board_clock_init(void);
int32_t board_memory_init(void);
void board_storage_probe(void);

#endif
