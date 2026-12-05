#ifndef BOARD_NETWORK_H
#define BOARD_NETWORK_H

#include <stdbool.h>
#include <stdint.h>

struct netif;

bool board_network_init(void);
void board_network_poll(void);
bool board_network_ready(void);
const struct netif *board_network_interface(void);

#endif
