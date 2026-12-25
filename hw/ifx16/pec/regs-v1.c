#include "qemu/osdep.h"
#include "regs-v1.h"

static const DebugRegValue pecv1_pecv1_pecc_inc_values[] = {
    {"NONE",    PECv1_PECC_INC_NONE},
    {"DST",     PECv1_PECC_INC_DST},
    {"SRC",     PECv1_PECC_INC_SRC},
};

static const DebugRegField pecv1_pecc_fields[] = {
    {"COUNT",   PECv1_PECC_COUNT,   PECv1_PECC_COUNT_SHIFT, NULL,                           0},
    {"BWT",     PECv1_PECC_BWT,     PECv1_PECC_BWT_SHIFT,   NULL,                           0},
    {"INC",     PECv1_PECC_INC,     PECv1_PECC_INC_SHIFT,   pecv1_pecv1_pecc_inc_values,    ARRAY_SIZE(pecv1_pecv1_pecc_inc_values)},
};

static const DebugReg pecv1_regs[] = {
    {"PECC0",   PECv1_PECC0,    pecv1_pecc_fields,  ARRAY_SIZE(pecv1_pecc_fields)},
    {"PECC1",   PECv1_PECC1,    pecv1_pecc_fields,  ARRAY_SIZE(pecv1_pecc_fields)},
    {"PECC2",   PECv1_PECC2,    pecv1_pecc_fields,  ARRAY_SIZE(pecv1_pecc_fields)},
    {"PECC3",   PECv1_PECC3,    pecv1_pecc_fields,  ARRAY_SIZE(pecv1_pecc_fields)},
    {"PECC4",   PECv1_PECC4,    pecv1_pecc_fields,  ARRAY_SIZE(pecv1_pecc_fields)},
    {"PECC5",   PECv1_PECC5,    pecv1_pecc_fields,  ARRAY_SIZE(pecv1_pecc_fields)},
    {"PECC6",   PECv1_PECC6,    pecv1_pecc_fields,  ARRAY_SIZE(pecv1_pecc_fields)},
    {"PECC7",   PECv1_PECC7,    pecv1_pecc_fields,  ARRAY_SIZE(pecv1_pecc_fields)},
};

const DebugRegs c166_pecv1_debug_regs = {
    .regs = pecv1_regs,
    .count = ARRAY_SIZE(pecv1_regs),
    .reg_size = 2,
    .addr_digits = 8,
};
