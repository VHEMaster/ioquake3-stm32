#ifndef BOARD_TOUCH_H
#define BOARD_TOUCH_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#define BOARD_TOUCH_WIDTH 800U
#define BOARD_TOUCH_HEIGHT 480U
#define BOARD_TOUCH_SDRAM_RESERVATION (512U * 1024U)
#define BOARD_TOUCH_OVERLAY_Y 180U
#define BOARD_TOUCH_OVERLAY_HEIGHT 264U
#define BOARD_TOUCH_STICK_RADIUS 76
#define BOARD_TOUCH_BUTTON_RADIUS 53
#define BOARD_TOUCH_THUMB_RADIUS 17
#define BOARD_TOUCH_THUMB_TRAVEL (BOARD_TOUCH_STICK_RADIUS - BOARD_TOUCH_THUMB_RADIUS - 4)
#define BOARD_TOUCH_OVERLAY_BYTES (BOARD_TOUCH_WIDTH * BOARD_TOUCH_OVERLAY_HEIGHT * 2U)

enum board_touch_control {
    BOARD_TOUCH_MOVE,
    BOARD_TOUCH_LOOK,
    BOARD_TOUCH_FIRE,
    BOARD_TOUCH_JUMP,
    BOARD_TOUCH_CONTROL_COUNT
};

typedef struct {
    int16_t x, y;
} board_touch_point_t;

typedef struct {
    int16_t move_x, move_y;
    int16_t look_dx, look_dy;
    board_touch_point_t move_thumb;
    bool fire, jump;
    uint8_t held;
} board_touch_input_t;

extern const board_touch_point_t board_touch_centers[BOARD_TOUCH_CONTROL_COUNT];

bool board_touch_init(void);
void board_touch_tick(void);
board_touch_input_t board_touch_read(bool enabled);
bool board_touch_move_thumb(board_touch_point_t *point);
bool board_touch_suspend_bus(void);
void board_touch_resume_bus(void);

bool board_touch_overlay_init(void);
void board_touch_overlay_update(bool visible, uint8_t held);

#endif
