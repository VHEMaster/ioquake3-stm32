#include "board_touch.h"
#include "client/client.h"

#define TOUCH_FIRE_KEY K_JOY31

static bool touch_available;
static bool was_active;
static bool fire_down, fire_pending, jump_pending;

void IN_Init(void *window)
{
    (void)window;
    if (!touch_available) {
        touch_available = board_touch_init();
        if (!touch_available) {
            Com_Printf("FT6x06 touchscreen unavailable.\n");
            return;
        }
        if (!Key_GetBinding(TOUCH_FIRE_KEY)) {
            Key_SetBinding(TOUCH_FIRE_KEY, "+attack");
        }
        if (!board_touch_overlay_init()) {
            Com_Printf("Touch controls overlay could not be initialized.\n");
        }
    }
}

void IN_Shutdown(void)
{
    board_touch_read(false);
    board_touch_overlay_update(false, 0U);
}

void IN_Restart(void)
{
    IN_Shutdown();
}

void IN_Frame(void)
{
    if (!touch_available) {
        return;
    }
    const bool active = clc.state == CA_ACTIVE && !clc.demoplaying && Key_GetCatcher() == 0;
    const board_touch_input_t input = board_touch_read(active);
    fire_pending = active && (fire_pending || input.fire);
    jump_pending = active && (jump_pending || input.jump);
    if (active || was_active) {
        const int now = Sys_Milliseconds();
        const int axes[] = { input.move_x, input.move_y, input.look_x, input.look_y };
        bool queued = true;
        for (unsigned axis = 0; axis < ARRAY_LEN(axes); ++axis) {
            queued &= Com_QueueEvent(now, SE_JOYSTICK_AXIS, axis, axes[axis], 0, NULL);
        }
        if (Com_QueueEvent(now, SE_JOYSTICK_AXIS, ARRAY_LEN(axes), jump_pending ? 127 : 0, 0, NULL)) {
            jump_pending = false;
        } else {
            queued = false;
        }
        if (fire_pending == fire_down ||
            Com_QueueEvent(now, SE_KEY, TOUCH_FIRE_KEY, fire_pending, 0, NULL)) {
            fire_down = fire_pending;
            fire_pending = false;
        }
        was_active = active || !queued || fire_down;
    }
    board_touch_overlay_update(active, input.held);
}
