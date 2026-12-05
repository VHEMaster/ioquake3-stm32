#ifndef BOARD_SMOKE_H
#define BOARD_SMOKE_H

#include <stdint.h>

extern volatile uint32_t board_smoke_stage;
extern volatile uint32_t board_smoke_heartbeat;

void board_smoke_run(void);

#endif
