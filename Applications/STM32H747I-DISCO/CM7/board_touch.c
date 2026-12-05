#include "board_touch_controls.h"
#include "stm32h747i_discovery_bus.h"
#include "stm32h747i_discovery_ts.h"

#define TOUCH_POLL_MS 8U
#define TOUCH_LOST_MS 64U
#define TOUCH_IRQ_PRIORITY 7U

extern I2C_HandleTypeDef hbus_i2c4;

static uint16_t device_address;
static uint8_t report[BOARD_TOUCH_REPORT_BYTES];
static volatile bool ready, enabled, bus_suspended;
static volatile enum { TOUCH_IDLE, TOUCH_READING, TOUCH_RECEIVED, TOUCH_ABORTING } transfer;
static uint32_t next_poll, last_report, transfer_started;
static board_touch_controls_t controls;

volatile int32_t board_touch_status;
volatile struct {
    uint16_t address;
    uint8_t chip_id;
    uint8_t contacts;
    uint16_t raw_x, raw_y;
    uint32_t reports;
    uint32_t start_failures;
    int32_t start_status;
    uint32_t errors;
    uint32_t hal_error;
} board_touch_debug;

bool board_touch_init(void)
{
    _Static_assert(BOARD_TOUCH_CONTACTS == FT6X06_MAX_NB_TOUCH, "FT6x06 report size mismatch");
    const uint16_t addresses[] = { TS_I2C_ADDRESS, TS_I2C_ADDRESS_A02 };
    if (BSP_I2C4_Init() != BSP_ERROR_NONE) {
        board_touch_status = -1;
        return false;
    }
    for (size_t i = 0; i < sizeof(addresses) / sizeof(addresses[0]); ++i) {
        uint8_t id;
        if (BSP_I2C4_ReadReg(addresses[i], FT6X06_CHIP_ID_REG, &id, 1U) == BSP_ERROR_NONE) {
            board_touch_debug.address = addresses[i];
            board_touch_debug.chip_id = id;
            if (id == FT6X06_ID) {
                device_address = addresses[i];
                board_touch_debug.hal_error = HAL_I2C_ERROR_NONE;
                break;
            }
        } else {
            board_touch_debug.hal_error = HAL_I2C_GetError(&hbus_i2c4);
        }
    }
    if (device_address == 0U) {
        board_touch_status = -2;
        return false;
    }
    HAL_NVIC_SetPriority(I2C4_EV_IRQn, TOUCH_IRQ_PRIORITY, 0U);
    HAL_NVIC_SetPriority(I2C4_ER_IRQn, TOUCH_IRQ_PRIORITY, 0U);
    HAL_NVIC_EnableIRQ(I2C4_EV_IRQn);
    HAL_NVIC_EnableIRQ(I2C4_ER_IRQn);
    board_touch_status = 1;
    ready = true;
    return true;
}

void board_touch_tick(void)
{
    if (!ready) {
        return;
    }
    const uint32_t now = HAL_GetTick();
    if (transfer == TOUCH_RECEIVED) {
        ++board_touch_debug.reports;
        board_touch_debug.contacts = report[0] & 0x0fU;
        if (board_touch_debug.contacts != 0U) {
            board_touch_debug.raw_x = ((report[1] & 0x0fU) << 8) | report[2];
            board_touch_debug.raw_y = ((report[3] & 0x0fU) << 8) | report[4];
        }
        if (enabled && !bus_suspended && board_touch_controls_sample(&controls, report)) {
            last_report = now;
        }
        transfer = TOUCH_IDLE;
    }
    if (transfer == TOUCH_READING && now - transfer_started >= TOUCH_LOST_MS) {
        const uint32_t primask = __get_PRIMASK();
        __disable_irq();
        if (transfer == TOUCH_READING) {
            transfer = TOUCH_ABORTING;
            ++board_touch_debug.errors;
            if (HAL_I2C_Master_Abort_IT(&hbus_i2c4, device_address) != HAL_OK) {
                transfer = TOUCH_IDLE;
            }
        }
        __set_PRIMASK(primask);
    }
    if (!enabled || bus_suspended) {
        return;
    }
    if (now - last_report >= TOUCH_LOST_MS) {
        controls = (board_touch_controls_t){0};
    }
    if (transfer == TOUCH_IDLE && (int32_t)(now - next_poll) >= 0) {
        next_poll = now + TOUCH_POLL_MS;
        transfer_started = now;
        transfer = TOUCH_READING;
        const HAL_StatusTypeDef status =
            HAL_I2C_Mem_Read_IT(&hbus_i2c4, device_address, FT6X06_TD_STAT_REG,
                                I2C_MEMADD_SIZE_8BIT, report, sizeof(report));
        if (status != HAL_OK) {
            board_touch_debug.start_status = status;
            ++board_touch_debug.start_failures;
            transfer = TOUCH_IDLE;
        }
    }
}

board_touch_input_t board_touch_read(bool active)
{
    const uint32_t primask = __get_PRIMASK();
    __disable_irq();
    if (!active || !enabled) {
        controls = (board_touch_controls_t){0};
        last_report = HAL_GetTick();
    }
    enabled = active;
    board_touch_input_t input = controls.input;
    const unsigned samples = controls.samples;
    const int32_t look_x_sum = controls.look_x_sum;
    const int32_t look_y_sum = controls.look_y_sum;
    const uint8_t actions = input.held | controls.pressed;
    controls.pressed = 0U;
    controls.samples = 0U;
    controls.look_x_sum = 0;
    controls.look_y_sum = 0;
    __set_PRIMASK(primask);

    if (samples != 0U) {
        input.look_x = look_x_sum / (int32_t)samples;
        input.look_y = look_y_sum / (int32_t)samples;
    }
    input.fire = (actions & (1U << BOARD_TOUCH_FIRE)) != 0U;
    input.jump = (actions & (1U << BOARD_TOUCH_JUMP)) != 0U;
    return input;
}

uint8_t board_touch_thumbs(board_touch_point_t points[2])
{
    const uint32_t primask = __get_PRIMASK();
    __disable_irq();
    points[0] = controls.input.thumb[0];
    points[1] = controls.input.thumb[1];
    const uint8_t held = controls.input.held;
    __set_PRIMASK(primask);
    return held;
}

bool board_touch_suspend_bus(void)
{
    bus_suspended = true;
    const uint32_t start = HAL_GetTick();
    while (transfer == TOUCH_READING || transfer == TOUCH_ABORTING) {
        if (HAL_GetTick() - start >= TOUCH_LOST_MS) {
            bus_suspended = false;
            return false;
        }
    }
    return true;
}

void board_touch_resume_bus(void)
{
    bus_suspended = false;
}

void I2C4_EV_IRQHandler(void)
{
    HAL_I2C_EV_IRQHandler(&hbus_i2c4);
}

void I2C4_ER_IRQHandler(void)
{
    HAL_I2C_ER_IRQHandler(&hbus_i2c4);
}

void HAL_I2C_MemRxCpltCallback(I2C_HandleTypeDef *i2c)
{
    if (i2c == &hbus_i2c4 && transfer == TOUCH_READING) {
        transfer = TOUCH_RECEIVED;
    }
}

void HAL_I2C_ErrorCallback(I2C_HandleTypeDef *i2c)
{
    if (i2c == &hbus_i2c4 && transfer != TOUCH_IDLE) {
        ++board_touch_debug.errors;
        board_touch_debug.hal_error = HAL_I2C_GetError(i2c);
        transfer = TOUCH_IDLE;
    }
}

void HAL_I2C_AbortCpltCallback(I2C_HandleTypeDef *i2c)
{
    if (i2c == &hbus_i2c4) {
        transfer = TOUCH_IDLE;
    }
}
