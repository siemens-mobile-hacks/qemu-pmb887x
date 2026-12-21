#include "qemu/osdep.h"
#include "regs.h"

static const DebugRegField keypad_id_fields[] = {
    {"REV",     MOD_ID_REV,     MOD_ID_REV_SHIFT,       NULL,   0},
    {"32B",     MOD_ID_32B,     MOD_ID_32B_SHIFT,       NULL,   0},
    {"NUMBER",  MOD_ID_NUMBER,  MOD_ID_NUMBER_SHIFT,    NULL,   0},
};

static const DebugRegField keypad_con_fields[] = {
    {"NEXT_REPEAT_DELAY",   KEYPAD_CON_NEXT_REPEAT_DELAY,   KEYPAD_CON_NEXT_REPEAT_DELAY_SHIFT,     NULL,   0},
    {"FIRST_REPEAT_DELAY",  KEYPAD_CON_FIRST_REPEAT_DELAY,  KEYPAD_CON_FIRST_REPEAT_DELAY_SHIFT,    NULL,   0},
};

static const DebugRegField keypad_port_fields[] = {
    {"STATE",   KEYPAD_PORT_STATE,  KEYPAD_PORT_STATE_SHIFT,    NULL,   0},
};

static const DebugRegField keypad_isr_fields[] = {
    {"FSM_STATE0",  KEYPAD_ISR_FSM_STATE0,  KEYPAD_ISR_FSM_STATE0_SHIFT,    NULL,   0},
    {"FSM_STATE1",  KEYPAD_ISR_FSM_STATE1,  KEYPAD_ISR_FSM_STATE1_SHIFT,    NULL,   0},
    {"INT0",        KEYPAD_ISR_INT0,        KEYPAD_ISR_INT0_SHIFT,          NULL,   0},
    {"INT1",        KEYPAD_ISR_INT1,        KEYPAD_ISR_INT1_SHIFT,          NULL,   0},
    {"INT2",        KEYPAD_ISR_INT2,        KEYPAD_ISR_INT2_SHIFT,          NULL,   0},
    {"INT3",        KEYPAD_ISR_INT3,        KEYPAD_ISR_INT3_SHIFT,          NULL,   0},
    {"KEY_PRESSED", KEYPAD_ISR_KEY_PRESSED, KEYPAD_ISR_KEY_PRESSED_SHIFT,   NULL,   0},
};

static const DebugRegField keypad_int0_src_fields[] = {
    {"SRPN",    MOD_SRC_SRPN,   MOD_SRC_SRPN_SHIFT, NULL,   0},
    {"TOS",     MOD_SRC_TOS,    MOD_SRC_TOS_SHIFT,  NULL,   0},
    {"SRE",     MOD_SRC_SRE,    MOD_SRC_SRE_SHIFT,  NULL,   0},
    {"SRR",     MOD_SRC_SRR,    MOD_SRC_SRR_SHIFT,  NULL,   0},
    {"CLRR",    MOD_SRC_CLRR,   MOD_SRC_CLRR_SHIFT, NULL,   0},
    {"SETR",    MOD_SRC_SETR,   MOD_SRC_SETR_SHIFT, NULL,   0},
};

static const DebugRegField keypad_int1_src_fields[] = {
    {"SRPN",    MOD_SRC_SRPN,   MOD_SRC_SRPN_SHIFT, NULL,   0},
    {"TOS",     MOD_SRC_TOS,    MOD_SRC_TOS_SHIFT,  NULL,   0},
    {"SRE",     MOD_SRC_SRE,    MOD_SRC_SRE_SHIFT,  NULL,   0},
    {"SRR",     MOD_SRC_SRR,    MOD_SRC_SRR_SHIFT,  NULL,   0},
    {"CLRR",    MOD_SRC_CLRR,   MOD_SRC_CLRR_SHIFT, NULL,   0},
    {"SETR",    MOD_SRC_SETR,   MOD_SRC_SETR_SHIFT, NULL,   0},
};

static const DebugRegField keypad_int2_src_fields[] = {
    {"SRPN",    MOD_SRC_SRPN,   MOD_SRC_SRPN_SHIFT, NULL,   0},
    {"TOS",     MOD_SRC_TOS,    MOD_SRC_TOS_SHIFT,  NULL,   0},
    {"SRE",     MOD_SRC_SRE,    MOD_SRC_SRE_SHIFT,  NULL,   0},
    {"SRR",     MOD_SRC_SRR,    MOD_SRC_SRR_SHIFT,  NULL,   0},
    {"CLRR",    MOD_SRC_CLRR,   MOD_SRC_CLRR_SHIFT, NULL,   0},
    {"SETR",    MOD_SRC_SETR,   MOD_SRC_SETR_SHIFT, NULL,   0},
};

static const DebugRegField keypad_int3_src_fields[] = {
    {"SRPN",    MOD_SRC_SRPN,   MOD_SRC_SRPN_SHIFT, NULL,   0},
    {"TOS",     MOD_SRC_TOS,    MOD_SRC_TOS_SHIFT,  NULL,   0},
    {"SRE",     MOD_SRC_SRE,    MOD_SRC_SRE_SHIFT,  NULL,   0},
    {"SRR",     MOD_SRC_SRR,    MOD_SRC_SRR_SHIFT,  NULL,   0},
    {"CLRR",    MOD_SRC_CLRR,   MOD_SRC_CLRR_SHIFT, NULL,   0},
    {"SETR",    MOD_SRC_SETR,   MOD_SRC_SETR_SHIFT, NULL,   0},
};

static const DebugReg keypad_regs[] = {
    {"ID",          KEYPAD_ID,          keypad_id_fields,       ARRAY_SIZE(keypad_id_fields)},
    {"CON",         KEYPAD_CON,         keypad_con_fields,      ARRAY_SIZE(keypad_con_fields)},
    {"PORT0",       KEYPAD_PORT0,       keypad_port_fields,     ARRAY_SIZE(keypad_port_fields)},
    {"PORT1",       KEYPAD_PORT1,       keypad_port_fields,     ARRAY_SIZE(keypad_port_fields)},
    {"PORT2",       KEYPAD_PORT2,       keypad_port_fields,     ARRAY_SIZE(keypad_port_fields)},
    {"ISR",         KEYPAD_ISR,         keypad_isr_fields,      ARRAY_SIZE(keypad_isr_fields)},
    {"INT0_SRC",    KEYPAD_INT0_SRC,    keypad_int0_src_fields, ARRAY_SIZE(keypad_int0_src_fields)},
    {"INT1_SRC",    KEYPAD_INT1_SRC,    keypad_int1_src_fields, ARRAY_SIZE(keypad_int1_src_fields)},
    {"INT2_SRC",    KEYPAD_INT2_SRC,    keypad_int2_src_fields, ARRAY_SIZE(keypad_int2_src_fields)},
    {"INT3_SRC",    KEYPAD_INT3_SRC,    keypad_int3_src_fields, ARRAY_SIZE(keypad_int3_src_fields)},
};

const DebugRegs ifx_keypad_debug_regs = {
    .regs = keypad_regs,
    .count = ARRAY_SIZE(keypad_regs),
    .reg_size = 4,
    .addr_digits = 8,
};
