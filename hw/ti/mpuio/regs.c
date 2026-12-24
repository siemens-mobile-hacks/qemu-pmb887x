#include "qemu/osdep.h"
#include "regs.h"

static const DebugRegField mpuio_kbr_latch_fields[] = {
    {"KBR_LATCH",   MPUIO_KBR_LATCH_KBR_LATCH,  MPUIO_KBR_LATCH_KBR_LATCH_SHIFT,    NULL,   0},
};

static const DebugRegField mpuio_kbc_reg_fields[] = {
    {"KBC_REG", MPUIO_KBC_REG_KBC_REG,  MPUIO_KBC_REG_KBC_REG_SHIFT,    NULL,   0},
};

static const DebugRegField mpuio_gpio_event_mode_reg_fields[] = {
    {"SET_GPIO_EVENT_MODE", MPUIO_GPIO_EVENT_MODE_REG_SET_GPIO_EVENT_MODE,  MPUIO_GPIO_EVENT_MODE_REG_SET_GPIO_EVENT_MODE_SHIFT,    NULL,   0},
    {"PIN_SELECT",          MPUIO_GPIO_EVENT_MODE_REG_PIN_SELECT,           MPUIO_GPIO_EVENT_MODE_REG_PIN_SELECT_SHIFT,             NULL,   0},
};

static const DebugRegField mpuio_kbd_int_fields[] = {
    {"KBD_INT", MPUIO_KBD_INT_KBD_INT,  MPUIO_KBD_INT_KBD_INT_SHIFT,    NULL,   0},
};

static const DebugRegField mpuio_kbd_maskit_fields[] = {
    {"KBD_MASKIT",  MPUIO_KBD_MASKIT_KBD_MASKIT,    MPUIO_KBD_MASKIT_KBD_MASKIT_SHIFT,  NULL,   0},
};

static const DebugRegField mpuio_gpio_debouncing_reg_fields[] = {
    {"GPIO_DEBOUNCING_REG", MPUIO_GPIO_DEBOUNCING_REG_GPIO_DEBOUNCING_REG,  MPUIO_GPIO_DEBOUNCING_REG_GPIO_DEBOUNCING_REG_SHIFT,    NULL,   0},
};

static const DebugReg mpuio_regs[] = {
    {"INPUT_LATCH",         MPUIO_INPUT_LATCH,          NULL,                               0},
    {"OUTPUT_REG",          MPUIO_OUTPUT_REG,           NULL,                               0},
    {"IO_CNTL",             MPUIO_IO_CNTL,              NULL,                               0},
    {"KBR_LATCH",           MPUIO_KBR_LATCH,            mpuio_kbr_latch_fields,             ARRAY_SIZE(mpuio_kbr_latch_fields)},
    {"KBC_REG",             MPUIO_KBC_REG,              mpuio_kbc_reg_fields,               ARRAY_SIZE(mpuio_kbc_reg_fields)},
    {"GPIO_EVENT_MODE_REG", MPUIO_GPIO_EVENT_MODE_REG,  mpuio_gpio_event_mode_reg_fields,   ARRAY_SIZE(mpuio_gpio_event_mode_reg_fields)},
    {"GPIO_INT_EDGE_REG",   MPUIO_GPIO_INT_EDGE_REG,    NULL,                               0},
    {"KBD_INT",             MPUIO_KBD_INT,              mpuio_kbd_int_fields,               ARRAY_SIZE(mpuio_kbd_int_fields)},
    {"GPIO_INT",            MPUIO_GPIO_INT,             NULL,                               0},
    {"KBD_MASKIT",          MPUIO_KBD_MASKIT,           mpuio_kbd_maskit_fields,            ARRAY_SIZE(mpuio_kbd_maskit_fields)},
    {"GPIO_MASKIT",         MPUIO_GPIO_MASKIT,          NULL,                               0},
    {"GPIO_DEBOUNCING_REG", MPUIO_GPIO_DEBOUNCING_REG,  mpuio_gpio_debouncing_reg_fields,   ARRAY_SIZE(mpuio_gpio_debouncing_reg_fields)},
    {"GPIO_LATCH_REG",      MPUIO_GPIO_LATCH_REG,       NULL,                               0},
};

const DebugRegs ti_mpuio_debug_regs = {
    .regs = mpuio_regs,
    .count = ARRAY_SIZE(mpuio_regs),
    .reg_size = 4,
    .addr_digits = 8,
};
