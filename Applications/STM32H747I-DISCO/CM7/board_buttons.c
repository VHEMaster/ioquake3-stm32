#include <stdbool.h>

#include "board_buttons.h"
#include "board_platform.h"
#include "client/keycodes.h"
#include "qcommon/q_shared.h"
#include "qcommon/qcommon.h"
#include "stm32h747i_discovery.h"

#define BUTTON_DEBOUNCE_MS 10U

static const struct {
    GPIO_TypeDef *port;
    uint16_t pin;
    GPIO_PinState active_state;
    int key;
} buttons[] = {
    { JOY1_UP_GPIO_PORT,    JOY1_UP_PIN,    GPIO_PIN_RESET, K_UPARROW },
    { JOY1_DOWN_GPIO_PORT,  JOY1_DOWN_PIN,  GPIO_PIN_RESET, K_DOWNARROW },
    { JOY1_LEFT_GPIO_PORT,  JOY1_LEFT_PIN,  GPIO_PIN_RESET, K_LEFTARROW },
    { JOY1_RIGHT_GPIO_PORT, JOY1_RIGHT_PIN, GPIO_PIN_RESET, K_RIGHTARROW },
    { JOY1_SEL_GPIO_PORT,   JOY1_SEL_PIN,   GPIO_PIN_RESET, K_ENTER },
    { BUTTON_WAKEUP_GPIO_PORT, BUTTON_WAKEUP_PIN, GPIO_PIN_SET, K_MOUSE1 }
};

#define BUTTON_COUNT (sizeof(buttons) / sizeof(buttons[0]))

static volatile bool buttons_ready;

static struct {
    uint32_t changed_at;
    bool raw_pressed;
    bool pressed;
} button_states[BUTTON_COUNT];

int32_t board_buttons_init(void)
{
    int32_t status = BSP_PB_Init(BUTTON_WAKEUP, BUTTON_MODE_GPIO);
    if (status != BSP_ERROR_NONE) {
        return status;
    }
    status = BSP_JOY_Init(JOY1, JOY_MODE_GPIO, JOY_ALL);
    if (status == BSP_ERROR_NONE) {
        buttons_ready = true;
    }
    return status;
}

void board_buttons_tick(void)
{
    if (!buttons_ready) {
        return;
    }

    const uint32_t now = board_milliseconds();

    // Read each GPIO independently so diagonal presses and simultaneous keys are reported.
    for (size_t i = 0; i < BUTTON_COUNT; ++i) {
        const bool pressed = HAL_GPIO_ReadPin(buttons[i].port, buttons[i].pin) == buttons[i].active_state;
        if (pressed != button_states[i].raw_pressed) {
            button_states[i].raw_pressed = pressed;
            button_states[i].changed_at = now;
        } else if (pressed != button_states[i].pressed &&
                   now - button_states[i].changed_at >= BUTTON_DEBOUNCE_MS &&
                   Com_QueueEvent((int)now, SE_KEY, buttons[i].key, pressed, 0, NULL)) {
            button_states[i].pressed = pressed;
        }
    }
}
