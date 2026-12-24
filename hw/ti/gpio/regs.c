#include "qemu/osdep.h"
#include "regs.h"

static const DebugReg gpio_regs[] = {
    {"DATA_INPUT_REG",          GPIO_DATA_INPUT_REG,        NULL,   0},
    {"DATA_OUTPUT_REG",         GPIO_DATA_OUTPUT_REG,       NULL,   0},
    {"DIRECTION_CONTROL_REG",   GPIO_DIRECTION_CONTROL_REG, NULL,   0},
    {"INTERRUPT_CONTROL_REG",   GPIO_INTERRUPT_CONTROL_REG, NULL,   0},
    {"INTERRUPT_MASK_REG",      GPIO_INTERRUPT_MASK_REG,    NULL,   0},
    {"INTERRUPT_STATUS_REG",    GPIO_INTERRUPT_STATUS_REG,  NULL,   0},
    {"PIN_CONTROL_REG",         GPIO_PIN_CONTROL_REG,       NULL,   0},
};

const DebugRegs ti_gpio_debug_regs = {
    .regs = gpio_regs,
    .count = ARRAY_SIZE(gpio_regs),
    .reg_size = 4,
    .addr_digits = 8,
};
