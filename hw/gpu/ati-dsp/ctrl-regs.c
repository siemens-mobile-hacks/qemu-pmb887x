#include "qemu/osdep.h"
#include "ctrl-regs.h"

static const DebugRegField ctrl_unk00_fields[] = {
    {"UNK0",    CTRL_UNK00_UNK0,    CTRL_UNK00_UNK0_SHIFT,  NULL,   0},
    {"UNK14",   CTRL_UNK00_UNK14,   CTRL_UNK00_UNK14_SHIFT, NULL,   0},
    {"UNK15",   CTRL_UNK00_UNK15,   CTRL_UNK00_UNK15_SHIFT, NULL,   0},
    {"UNK26",   CTRL_UNK00_UNK26,   CTRL_UNK00_UNK26_SHIFT, NULL,   0},
    {"UNK27",   CTRL_UNK00_UNK27,   CTRL_UNK00_UNK27_SHIFT, NULL,   0},
};

static const DebugRegField ctrl_unk04_fields[] = {
    {"UNK0",    CTRL_UNK04_UNK0,    CTRL_UNK04_UNK0_SHIFT,  NULL,   0},
};

static const DebugRegField ctrl_int_enable_fields[] = {
    {"UNMAPPED_ACCESS", CTRL_INT_ENABLE_UNMAPPED_ACCESS,    CTRL_INT_ENABLE_UNMAPPED_ACCESS_SHIFT,  NULL,   0},
    {"MEMORY_READ",     CTRL_INT_ENABLE_MEMORY_READ,        CTRL_INT_ENABLE_MEMORY_READ_SHIFT,      NULL,   0},
    {"MEMORY_WRITE",    CTRL_INT_ENABLE_MEMORY_WRITE,       CTRL_INT_ENABLE_MEMORY_WRITE_SHIFT,     NULL,   0},
    {"UNK3",            CTRL_INT_ENABLE_UNK3,               CTRL_INT_ENABLE_UNK3_SHIFT,             NULL,   0},
    {"DOORBELL",        CTRL_INT_ENABLE_DOORBELL,           CTRL_INT_ENABLE_DOORBELL_SHIFT,         NULL,   0},
    {"UNK1C_ZERO",      CTRL_INT_ENABLE_UNK1C_ZERO,         CTRL_INT_ENABLE_UNK1C_ZERO_SHIFT,       NULL,   0},
    {"UNK6",            CTRL_INT_ENABLE_UNK6,               CTRL_INT_ENABLE_UNK6_SHIFT,             NULL,   0},
};

static const DebugRegField ctrl_int_status_fields[] = {
    {"UNMAPPED_ACCESS", CTRL_INT_STATUS_UNMAPPED_ACCESS,    CTRL_INT_STATUS_UNMAPPED_ACCESS_SHIFT,  NULL,   0},
    {"MEMORY_READ",     CTRL_INT_STATUS_MEMORY_READ,        CTRL_INT_STATUS_MEMORY_READ_SHIFT,      NULL,   0},
    {"MEMORY_WRITE",    CTRL_INT_STATUS_MEMORY_WRITE,       CTRL_INT_STATUS_MEMORY_WRITE_SHIFT,     NULL,   0},
    {"UNK3",            CTRL_INT_STATUS_UNK3,               CTRL_INT_STATUS_UNK3_SHIFT,             NULL,   0},
    {"DOORBELL",        CTRL_INT_STATUS_DOORBELL,           CTRL_INT_STATUS_DOORBELL_SHIFT,         NULL,   0},
    {"UNK1C_ZERO",      CTRL_INT_STATUS_UNK1C_ZERO,         CTRL_INT_STATUS_UNK1C_ZERO_SHIFT,       NULL,   0},
    {"UNK6",            CTRL_INT_STATUS_UNK6,               CTRL_INT_STATUS_UNK6_SHIFT,             NULL,   0},
};

static const DebugRegField ctrl_doorbell_fields[] = {
    {"VALUE",   CTRL_DOORBELL_VALUE,    CTRL_DOORBELL_VALUE_SHIFT,  NULL,   0},
};

static const DebugRegField ctrl_run_fields[] = {
    {"RUN",     CTRL_RUN_RUN,   CTRL_RUN_RUN_SHIFT,     NULL,   0},
    {"UNK1",    CTRL_RUN_UNK1,  CTRL_RUN_UNK1_SHIFT,    NULL,   0},
    {"HALT",    CTRL_RUN_HALT,  CTRL_RUN_HALT_SHIFT,    NULL,   0},
    {"UNK3",    CTRL_RUN_UNK3,  CTRL_RUN_UNK3_SHIFT,    NULL,   0},
};

static const DebugRegField ctrl_unk18_fields[] = {
    {"UNK0",        CTRL_UNK18_UNK0,        CTRL_UNK18_UNK0_SHIFT,      NULL,   0},
    {"UNK3",        CTRL_UNK18_UNK3,        CTRL_UNK18_UNK3_SHIFT,      NULL,   0},
    {"UNK8",        CTRL_UNK18_UNK8,        CTRL_UNK18_UNK8_SHIFT,      NULL,   0},
    {"UNK9",        CTRL_UNK18_UNK9,        CTRL_UNK18_UNK9_SHIFT,      NULL,   0},
    {"RELEASED",    CTRL_UNK18_RELEASED,    CTRL_UNK18_RELEASED_SHIFT,  NULL,   0},
    {"UNK17",       CTRL_UNK18_UNK17,       CTRL_UNK18_UNK17_SHIFT,     NULL,   0},
    {"UNK20",       CTRL_UNK18_UNK20,       CTRL_UNK18_UNK20_SHIFT,     NULL,   0},
    {"UNK23",       CTRL_UNK18_UNK23,       CTRL_UNK18_UNK23_SHIFT,     NULL,   0},
};

static const DebugRegField ctrl_unk1c_fields[] = {
    {"UNK0",    CTRL_UNK1C_UNK0,    CTRL_UNK1C_UNK0_SHIFT,  NULL,   0},
    {"UNK5",    CTRL_UNK1C_UNK5,    CTRL_UNK1C_UNK5_SHIFT,  NULL,   0},
    {"UNK8",    CTRL_UNK1C_UNK8,    CTRL_UNK1C_UNK8_SHIFT,  NULL,   0},
    {"UNK16",   CTRL_UNK1C_UNK16,   CTRL_UNK1C_UNK16_SHIFT, NULL,   0},
};

static const DebugReg ctrl_regs[] = {
    {"UNK00",       CTRL_UNK00,         ctrl_unk00_fields,      ARRAY_SIZE(ctrl_unk00_fields)},
    {"UNK04",       CTRL_UNK04,         ctrl_unk04_fields,      ARRAY_SIZE(ctrl_unk04_fields)},
    {"INT_ENABLE",  CTRL_INT_ENABLE,    ctrl_int_enable_fields, ARRAY_SIZE(ctrl_int_enable_fields)},
    {"INT_STATUS",  CTRL_INT_STATUS,    ctrl_int_status_fields, ARRAY_SIZE(ctrl_int_status_fields)},
    {"DOORBELL",    CTRL_DOORBELL,      ctrl_doorbell_fields,   ARRAY_SIZE(ctrl_doorbell_fields)},
    {"RUN",         CTRL_RUN,           ctrl_run_fields,        ARRAY_SIZE(ctrl_run_fields)},
    {"UNK18",       CTRL_UNK18,         ctrl_unk18_fields,      ARRAY_SIZE(ctrl_unk18_fields)},
    {"UNK1C",       CTRL_UNK1C,         ctrl_unk1c_fields,      ARRAY_SIZE(ctrl_unk1c_fields)},
};

const DebugRegs ati_dsp_ctrl_debug_regs = {
    .regs = ctrl_regs,
    .count = ARRAY_SIZE(ctrl_regs),
    .reg_size = 4,
    .addr_digits = 8,
};
