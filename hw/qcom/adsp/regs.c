#include "qemu/osdep.h"
#include "regs.h"

static const DebugRegField adsp_reset_fields[] = {
    {"RESET",   ADSP_RESET_RESET,   ADSP_RESET_RESET_SHIFT, NULL,   0},
};

static const DebugRegField adsp_cmd_int_fields[] = {
    {"REQUEST", ADSP_CMD_INT_REQUEST,   ADSP_CMD_INT_REQUEST_SHIFT, NULL,   0},
};

static const DebugReg adsp_regs[] = {
    {"RESET",       ADSP_RESET,     adsp_reset_fields,      ARRAY_SIZE(adsp_reset_fields)},
    {"CMD_INT",     ADSP_CMD_INT,   adsp_cmd_int_fields,    ARRAY_SIZE(adsp_cmd_int_fields)},
    {"UNKC00008",   ADSP_UNKC00008, NULL,                   0},
    {"UNKC00010",   ADSP_UNKC00010, NULL,                   0},
};

const DebugRegs qcom_adsp_debug_regs = {
    .regs = adsp_regs,
    .count = ARRAY_SIZE(adsp_regs),
    .reg_size = 4,
    .addr_digits = 8,
};
