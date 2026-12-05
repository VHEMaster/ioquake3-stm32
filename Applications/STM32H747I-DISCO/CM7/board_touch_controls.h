#ifndef BOARD_TOUCH_CONTROLS_H
#define BOARD_TOUCH_CONTROLS_H

#include "board_touch.h"

#define BOARD_TOUCH_CONTACTS 2U
#define BOARD_TOUCH_CONTACT_BYTES 6U
#define BOARD_TOUCH_REPORT_BYTES (1U + BOARD_TOUCH_CONTACTS * BOARD_TOUCH_CONTACT_BYTES)

typedef struct {
    struct {
        board_touch_point_t origin;
        uint8_t id;
        uint8_t control;
    } fingers[BOARD_TOUCH_CONTACTS];
    board_touch_input_t input;
    int32_t look_x_sum, look_y_sum;
    uint16_t samples;
    uint8_t pressed;
} board_touch_controls_t;

bool board_touch_controls_sample(board_touch_controls_t *controls,
                                 const uint8_t report[BOARD_TOUCH_REPORT_BYTES]);

#endif
