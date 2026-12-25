#include "qemu/osdep.h"
#include "regs.h"

static const DebugRegField asc0_tbuf_fields[] = {
    {"TD_VALUE",    ASC0_TBUF_TD_VALUE, ASC0_TBUF_TD_VALUE_SHIFT,   NULL,   0},
};

static const DebugReg asc0_regs[] = {
    {"TBUF",    ASC0_TBUF,  asc0_tbuf_fields,   ARRAY_SIZE(asc0_tbuf_fields)},
};

const DebugRegs c166_asc0_debug_regs = {
    .regs = asc0_regs,
    .count = ARRAY_SIZE(asc0_regs),
    .reg_size = 2,
    .addr_digits = 8,
};
