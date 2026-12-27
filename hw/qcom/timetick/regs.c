#include "qemu/osdep.h"
#include "regs.h"

static const DebugRegField timetick_count_hi_fields[] = {
    {"VALUE",   TIMETICK_COUNT_HI_VALUE,    TIMETICK_COUNT_HI_VALUE_SHIFT,  NULL,   0},
};

static const DebugReg timetick_regs[] = {
    {"COUNT_LO",    TIMETICK_COUNT_LO,  NULL,                       0},
    {"COUNT_MID",   TIMETICK_COUNT_MID, NULL,                       0},
    {"COUNT_HI",    TIMETICK_COUNT_HI,  timetick_count_hi_fields,   ARRAY_SIZE(timetick_count_hi_fields)},
};

const DebugRegs qcom_timetick_debug_regs = {
    .regs = timetick_regs,
    .count = ARRAY_SIZE(timetick_regs),
    .reg_size = 2,
    .addr_digits = 8,
};
