#include "board_touch.h"
#include "client/client.h"

#define TOUCH_FIRE_KEY K_JOY31
#define TOUCH_JUMP_TAP_MS 64
#define TOUCH_AIM_SCALE 2

static bool touch_available;
static bool overlay_attempted;
static bool was_active;
static int mouse_dx, mouse_dy;
static struct {
    int key;
    bool down;
    bool pending;
} actions[] = {
    [0] = { .key = TOUCH_FIRE_KEY },
    [1] = { .key = K_SPACE }
};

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
        if (!Key_GetBinding(K_SPACE)) {
            Key_SetBinding(K_SPACE, "+moveup");
        }
    }
}

void IN_Shutdown(void)
{
    board_touch_read(false);
    mouse_dx = mouse_dy = 0;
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
    if (active && !overlay_attempted) {
        overlay_attempted = true;
        if (!board_touch_overlay_init()) {
            Com_Printf("Touch controls overlay could not be initialized.\n");
        }
    }

    const board_touch_input_t input = board_touch_read(active);
    if (active || was_active) {
        const int now = Sys_Milliseconds();
        const int axes[] = { input.move_x, input.move_y };
        const bool pressed[] = { input.fire, input.jump };
        bool queued = true;
        for (unsigned axis = 0; axis < ARRAY_LEN(axes); ++axis) {
            queued &= Com_QueueEvent(now, SE_JOYSTICK_AXIS, axis, axes[axis], 0, NULL);
        }
        mouse_dx = active ? ClampShort(mouse_dx + TOUCH_AIM_SCALE * input.look_dx) : 0;
        mouse_dy = active ? ClampShort(mouse_dy + TOUCH_AIM_SCALE * input.look_dy) : 0;
        if ((mouse_dx != 0 || mouse_dy != 0) &&
            Com_QueueEvent(now, SE_MOUSE, mouse_dx, mouse_dy, 0, NULL)) {
            mouse_dx = mouse_dy = 0;
        }
        for (unsigned i = 0; i < ARRAY_LEN(actions); ++i) {
            actions[i].pending = active && (actions[i].pending || pressed[i]);
            const bool down = actions[i].pending;
            int time = now;
            if (actions[i].key == K_SPACE && down && !(input.held & (1U << BOARD_TOUCH_JUMP))) {
                /* A tap released between frames still needs a usable +moveup duration. */
                time = now > TOUCH_JUMP_TAP_MS ? now - TOUCH_JUMP_TAP_MS : 1;
            }
            if (down == actions[i].down ||
                Com_QueueEvent(time, SE_KEY, actions[i].key, down, 0, NULL)) {
                actions[i].down = down;
                actions[i].pending = false;
            } else {
                queued = false;
            }
        }
        was_active = active || !queued;
    }
    board_touch_overlay_update(active, input.held);
}
