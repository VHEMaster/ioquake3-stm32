#ifndef BOARD_SMOKE_H
#define BOARD_SMOKE_H

#include <stdint.h>

enum {
    BOARD_SMOKE_START = 1,
    BOARD_SMOKE_READY,
    BOARD_SMOKE_CLOCK,
    BOARD_SMOKE_MEMORY_CLOCK,
    BOARD_SMOKE_SDRAM_INIT,
    BOARD_SMOKE_SDRAM_CHECK,
    BOARD_SMOKE_QSPI_INIT,
    BOARD_SMOKE_QSPI_READ,
    BOARD_SMOKE_QSPI_MAP,
    BOARD_SMOKE_QSPI_CHECK
};

extern volatile uint32_t board_smoke_stage;
extern volatile int32_t board_smoke_status;
extern volatile uint32_t board_smoke_core_hz;
extern volatile uint32_t board_smoke_heartbeat;

void board_smoke_run(void);

#endif
