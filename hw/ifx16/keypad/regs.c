#include "qemu/osdep.h"
#include "regs.h"

static const DebugRegField keypad_id_fields[] = {
    {"REV",     MOD16_ID_REV,       MOD16_ID_REV_SHIFT,     NULL,   0},
    {"NUMBER",  MOD16_ID_NUMBER,    MOD16_ID_NUMBER_SHIFT,  NULL,   0},
};

static const DebugRegField keypad_kbdinp_fields[] = {
    {"KYIN",    KEYPAD_KBDINP_KYIN, KEYPAD_KBDINP_KYIN_SHIFT,   NULL,   0},
};

static const DebugRegField keypad_kbdout_fields[] = {
    {"KYOUT",   KEYPAD_KBDOUT_KYOUT,    KEYPAD_KBDOUT_KYOUT_SHIFT,  NULL,   0},
};

static const DebugRegValue keypad_keypad_kpctrl_mode_sel_values[] = {
    {"4X6", KEYPAD_KPCTRL_MODE_SEL_4X6},
    {"5X5", KEYPAD_KPCTRL_MODE_SEL_5X5},
};

static const DebugRegField keypad_kpctrl_fields[] = {
    {"MODE_SEL",    KEYPAD_KPCTRL_MODE_SEL, KEYPAD_KPCTRL_MODE_SEL_SHIFT,   keypad_keypad_kpctrl_mode_sel_values,   ARRAY_SIZE(keypad_keypad_kpctrl_mode_sel_values)},
};

static const DebugReg keypad_regs[] = {
    {"ID",      KEYPAD_ID,      keypad_id_fields,       ARRAY_SIZE(keypad_id_fields)},
    {"KBDINP",  KEYPAD_KBDINP,  keypad_kbdinp_fields,   ARRAY_SIZE(keypad_kbdinp_fields)},
    {"KBDOUT",  KEYPAD_KBDOUT,  keypad_kbdout_fields,   ARRAY_SIZE(keypad_kbdout_fields)},
    {"KPCTRL",  KEYPAD_KPCTRL,  keypad_kpctrl_fields,   ARRAY_SIZE(keypad_kpctrl_fields)},
};

const DebugRegs c166_keypad_debug_regs = {
    .regs = keypad_regs,
    .count = ARRAY_SIZE(keypad_regs),
    .reg_size = 2,
    .addr_digits = 8,
};
