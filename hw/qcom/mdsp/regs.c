#include "qemu/osdep.h"
#include "regs.h"

static const DebugRegField mdsp_reset_fields[] = {
    {"RESET",   MDSP_RESET_RESET,   MDSP_RESET_RESET_SHIFT, NULL,   0},
};

static const DebugRegField mdsp_cmd_int_fields[] = {
    {"REQUEST", MDSP_CMD_INT_REQUEST,   MDSP_CMD_INT_REQUEST_SHIFT, NULL,   0},
};

static const DebugRegField mdsp_dsp_int_fields[] = {
    {"SLEEP",       MDSP_DSP_INT_SLEEP,     MDSP_DSP_INT_SLEEP_SHIFT,       NULL,   0},
    {"CONTROL",     MDSP_DSP_INT_CONTROL,   MDSP_DSP_INT_CONTROL_SHIFT,     NULL,   0},
    {"BLUETOOTH",   MDSP_DSP_INT_BLUETOOTH, MDSP_DSP_INT_BLUETOOTH_SHIFT,   NULL,   0},
    {"REQUEST",     MDSP_DSP_INT_REQUEST,   MDSP_DSP_INT_REQUEST_SHIFT,     NULL,   0},
};

static const DebugReg mdsp_regs[] = {
    {"RESET",       MDSP_RESET,     mdsp_reset_fields,      ARRAY_SIZE(mdsp_reset_fields)},
    {"CMD_INT",     MDSP_CMD_INT,   mdsp_cmd_int_fields,    ARRAY_SIZE(mdsp_cmd_int_fields)},
    {"DSP_INT",     MDSP_DSP_INT,   mdsp_dsp_int_fields,    ARRAY_SIZE(mdsp_dsp_int_fields)},
    {"UNKC0000C",   MDSP_UNKC0000C, NULL,                   0},
    {"UNKC00010",   MDSP_UNKC00010, NULL,                   0},
};

const DebugRegs qcom_mdsp_debug_regs = {
    .regs = mdsp_regs,
    .count = ARRAY_SIZE(mdsp_regs),
    .reg_size = 4,
    .addr_digits = 8,
};
