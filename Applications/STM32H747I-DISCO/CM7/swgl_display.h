#ifndef SWGL_DISPLAY_H
#define SWGL_DISPLAY_H

#ifdef __cplusplus
extern "C" {
#endif

#define BOARD_SWGL_SCALE  2

enum { BOARD_SWGL_WIDTH = 400, BOARD_SWGL_HEIGHT = 240 };

void board_swgl_present(void);
void board_swgl_stop(void);

#ifdef __cplusplus
}
#endif

#endif
