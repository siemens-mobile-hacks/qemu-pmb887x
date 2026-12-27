#include "qemu/osdep.h"
#include "gpio2-regs.h"

static const DebugRegField gpio2_keysense_fields[] = {
    {"KEYSENSE_N",  GPIO2_KEYSENSE_KEYSENSE_N,  GPIO2_KEYSENSE_KEYSENSE_N_SHIFT,    NULL,   0},
};

static const DebugReg gpio2_regs[] = {
    {"OE_2",                GPIO2_OE_2,             NULL,                   0},
    {"OE_3",                GPIO2_OE_3,             NULL,                   0},
    {"OUT_2",               GPIO2_OUT_2,            NULL,                   0},
    {"OUT_3",               GPIO2_OUT_3,            NULL,                   0},
    {"INT_DETECT_CTL_2",    GPIO2_INT_DETECT_CTL_2, NULL,                   0},
    {"INT_DETECT_CTL_3",    GPIO2_INT_DETECT_CTL_3, NULL,                   0},
    {"INT_POLARITY_2",      GPIO2_INT_POLARITY_2,   NULL,                   0},
    {"INT_POLARITY_3",      GPIO2_INT_POLARITY_3,   NULL,                   0},
    {"INT_EN_2",            GPIO2_INT_EN_2,         NULL,                   0},
    {"INT_EN_3",            GPIO2_INT_EN_3,         NULL,                   0},
    {"INT_CLEAR_2",         GPIO2_INT_CLEAR_2,      NULL,                   0},
    {"INT_CLEAR_3",         GPIO2_INT_CLEAR_3,      NULL,                   0},
    {"PULL_EN_2",           GPIO2_PULL_EN_2,        NULL,                   0},
    {"PULL_EN_3",           GPIO2_PULL_EN_3,        NULL,                   0},
    {"PULL_SEL_2",          GPIO2_PULL_SEL_2,       NULL,                   0},
    {"PULL_SEL_3",          GPIO2_PULL_SEL_3,       NULL,                   0},
    {"IN_2",                GPIO2_IN_2,             NULL,                   0},
    {"IN_3",                GPIO2_IN_3,             NULL,                   0},
    {"INT_STATUS_2",        GPIO2_INT_STATUS_2,     NULL,                   0},
    {"INT_STATUS_3",        GPIO2_INT_STATUS_3,     NULL,                   0},
    {"KEYSENSE",            GPIO2_KEYSENSE,         gpio2_keysense_fields,  ARRAY_SIZE(gpio2_keysense_fields)},
};

const DebugRegs qcom_gpio2_debug_regs = {
    .regs = gpio2_regs,
    .count = ARRAY_SIZE(gpio2_regs),
    .reg_size = 4,
    .addr_digits = 8,
};
