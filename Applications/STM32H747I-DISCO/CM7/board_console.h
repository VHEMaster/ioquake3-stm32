#ifndef BOARD_CONSOLE_H
#define BOARD_CONSOLE_H

#include <stddef.h>

void board_console_init(void);
void board_console_stop(void);
void board_console_write(const char *text, size_t length);

#endif
