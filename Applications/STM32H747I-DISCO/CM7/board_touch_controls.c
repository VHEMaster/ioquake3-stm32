#include "board_touch_controls.h"

#define STICK_TRAVEL 48
#define STICK_DEAD_ZONE 7
#define UNASSIGNED BOARD_TOUCH_CONTROL_COUNT

const board_touch_point_t board_touch_centers[BOARD_TOUCH_CONTROL_COUNT] = {
    [BOARD_TOUCH_MOVE] = { 104, 356 },
    [BOARD_TOUCH_FIRE] = { 736, 267 },
    [BOARD_TOUCH_JUMP] = { 736, 381 }
};

static int stick_axis(int delta)
{
    const int magnitude = delta < 0 ? -delta : delta;
    if (magnitude <= STICK_DEAD_ZONE) {
        return 0;
    }
    const int travel = STICK_TRAVEL - STICK_DEAD_ZONE;
    const int linear = magnitude < STICK_TRAVEL ? magnitude - STICK_DEAD_ZONE : travel;
    const int value = linear * 508 / travel;
    return delta < 0 ? -value : value;
}

static uint8_t pick_control(board_touch_point_t point, uint8_t occupied)
{
    for (uint8_t control = 0; control < BOARD_TOUCH_CONTROL_COUNT; ++control) {
        if (control == BOARD_TOUCH_LOOK) {
            continue;
        }
        const int dx = point.x - board_touch_centers[control].x;
        const int dy = point.y - board_touch_centers[control].y;
        const int radius = control == BOARD_TOUCH_MOVE ? BOARD_TOUCH_STICK_RADIUS :
                                                         BOARD_TOUCH_BUTTON_RADIUS;
        if (dx * dx + dy * dy <= radius * radius) {
            return occupied & (1U << control) ? UNASSIGNED : control;
        }
    }
    return occupied & (1U << BOARD_TOUCH_LOOK) ? UNASSIGNED : BOARD_TOUCH_LOOK;
}

static board_touch_point_t thumb_position(board_touch_point_t point)
{
    const board_touch_point_t center = board_touch_centers[BOARD_TOUCH_MOVE];
    int dx = point.x - center.x;
    int dy = point.y - center.y;
    const int squared = dx * dx + dy * dy;
    const int limit = BOARD_TOUCH_THUMB_TRAVEL;
    if (squared > limit * limit) {
        /* Round the distance up so the entire thumb stays inside the ring. */
        int lo = limit, hi = BOARD_TOUCH_WIDTH + BOARD_TOUCH_HEIGHT;
        while (lo < hi) {
            const int mid = (lo + hi) / 2;
            if (mid * mid < squared) {
                lo = mid + 1;
            } else {
                hi = mid;
            }
        }
        dx = dx * limit / lo;
        dy = dy * limit / lo;
    }
    return (board_touch_point_t){ (int16_t)(center.x + dx), (int16_t)(center.y + dy) };
}

static int16_t add_motion(int16_t accumulated, int delta)
{
    const int value = accumulated + delta;
    if (value > INT16_MAX) {
        return INT16_MAX;
    }
    if (value < INT16_MIN) {
        return INT16_MIN;
    }
    return (int16_t)value;
}

bool board_touch_controls_sample(board_touch_controls_t *controls,
                                 const uint8_t report[BOARD_TOUCH_REPORT_BYTES])
{
    board_touch_point_t points[BOARD_TOUCH_CONTACTS];
    uint8_t ids[BOARD_TOUCH_CONTACTS];
    size_t count = 0U;
    const unsigned reported = report[0] & 0x0fU;
    if (reported > BOARD_TOUCH_CONTACTS) {
        return false;
    }
    for (unsigned i = 0; i < reported; ++i) {
        const uint8_t *record = &report[1U + i * BOARD_TOUCH_CONTACT_BYTES];
        const uint8_t id = record[2] >> 4;
        const unsigned event = record[0] >> 6;
        const unsigned raw_x = ((record[0] & 0x0fU) << 8) | record[1];
        const unsigned raw_y = ((record[2] & 0x0fU) << 8) | record[3];
        /* The H747I-DISCO landscape panel uses TS_SWAP_XY | TS_SWAP_Y. */
        if ((event == 0U || event == 2U) && id != 0x0fU &&
            raw_x < BOARD_TOUCH_HEIGHT && raw_y < BOARD_TOUCH_WIDTH &&
            (count == 0U || id != ids[0])) {
            points[count] = (board_touch_point_t){
                (int16_t)raw_y,
                (int16_t)(BOARD_TOUCH_HEIGHT - 1U - raw_x)
            };
            ids[count++] = id;
        }
    }

    uint8_t occupied = 0U;
    /* Retain contact roles before assigning new contacts. Report ordering can change. */
    for (size_t slot = 0; slot < BOARD_TOUCH_CONTACTS; ++slot) {
        size_t i = 0U;
        while (i < count && ids[i] + 1U != controls->fingers[slot].id) {
            ++i;
        }
        if (i == count) {
            controls->fingers[slot].id = 0U;
        } else if (controls->fingers[slot].control != UNASSIGNED) {
            occupied |= 1U << controls->fingers[slot].control;
        }
    }

    board_touch_input_t input = {0};
    uint8_t look_source = UNASSIGNED;
    int look_dx = 0, look_dy = 0;
    for (size_t i = 0; i < count; ++i) {
        const uint8_t id = ids[i] + 1U;
        size_t slot = 0U;
        while (slot < BOARD_TOUCH_CONTACTS && controls->fingers[slot].id != id) {
            ++slot;
        }
        if (slot == BOARD_TOUCH_CONTACTS) {
            slot = 0U;
            while (controls->fingers[slot].id != 0U) {
                ++slot;
            }
            controls->fingers[slot].id = id;
            controls->fingers[slot].control = pick_control(points[i], occupied);
            controls->fingers[slot].origin = points[i];
            controls->fingers[slot].previous = points[i];
        }
        const uint8_t control = controls->fingers[slot].control;
        if (control == UNASSIGNED) {
            continue;
        }
        occupied |= 1U << control;
        if (control == BOARD_TOUCH_MOVE) {
            input.move_thumb = thumb_position(points[i]);
            input.move_x = stick_axis(points[i].x - controls->fingers[slot].origin.x);
            input.move_y = stick_axis(points[i].y - controls->fingers[slot].origin.y);
        } else if (control < look_source) {
            /* Action buttons also aim when dragged. The aim contact takes priority. */
            look_source = control;
            look_dx = points[i].x - controls->fingers[slot].previous.x;
            look_dy = points[i].y - controls->fingers[slot].previous.y;
        }
        controls->fingers[slot].previous = points[i];
    }

    input.held = occupied;
    input.look_dx = add_motion(controls->input.look_dx, look_dx);
    input.look_dy = add_motion(controls->input.look_dy, look_dy);
    controls->pressed |= occupied & ~controls->input.held;
    controls->input = input;
    return true;
}
