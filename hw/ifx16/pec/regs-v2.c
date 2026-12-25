#include "qemu/osdep.h"
#include "regs-v2.h"

static const DebugRegField pecv2_pecsn12__fields[] = {
    {"SRC", PECv2_PECSN12__SRC, PECv2_PECSN12__SRC_SHIFT,   NULL,   0},
    {"DST", PECv2_PECSN12__DST, PECv2_PECSN12__DST_SHIFT,   NULL,   0},
};

static const DebugRegValue pecv2_pecv2_pecc0__inc_values[] = {
    {"NONE",    PECv2_PECC0__INC_NONE},
    {"DST",     PECv2_PECC0__INC_DST},
    {"SRC",     PECv2_PECC0__INC_SRC},
};

static const DebugRegField pecv2_pecc0__fields[] = {
    {"COUNT",   PECv2_PECC0__COUNT,     PECv2_PECC0__COUNT_SHIFT,   NULL,                           0},
    {"BWT",     PECv2_PECC0__BWT,       PECv2_PECC0__BWT_SHIFT,     NULL,                           0},
    {"INC",     PECv2_PECC0__INC,       PECv2_PECC0__INC_SHIFT,     pecv2_pecv2_pecc0__inc_values,  ARRAY_SIZE(pecv2_pecv2_pecc0__inc_values)},
    {"CL",      PECv2_PECC0__CL,        PECv2_PECC0__CL_SHIFT,      NULL,                           0},
    {"PLEV",    PECv2_PECC0__PLEV,      PECv2_PECC0__PLEV_SHIFT,    NULL,                           0},
    {"EOPINT",  PECv2_PECC0__EOPINT,    PECv2_PECC0__EOPINT_SHIFT,  NULL,                           0},
    {"PT",      PECv2_PECC0__PT,        PECv2_PECC0__PT_SHIFT,      NULL,                           0},
};

static const DebugRegField pecv2_pecsn0__fields[] = {
    {"SRC", PECv2_PECSN0__SRC,  PECv2_PECSN0__SRC_SHIFT,    NULL,   0},
    {"DST", PECv2_PECSN0__DST,  PECv2_PECSN0__DST_SHIFT,    NULL,   0},
};

static const DebugRegField pecv2_pecsn8__fields[] = {
    {"SRC", PECv2_PECSN8__SRC,  PECv2_PECSN8__SRC_SHIFT,    NULL,   0},
    {"DST", PECv2_PECSN8__DST,  PECv2_PECSN8__DST_SHIFT,    NULL,   0},
};

static const DebugRegValue pecv2_pecv2_pecc8__inc_values[] = {
    {"NONE",    PECv2_PECC8__INC_NONE},
    {"DST",     PECv2_PECC8__INC_DST},
    {"SRC",     PECv2_PECC8__INC_SRC},
};

static const DebugRegField pecv2_pecc8__fields[] = {
    {"COUNT",   PECv2_PECC8__COUNT,     PECv2_PECC8__COUNT_SHIFT,   NULL,                           0},
    {"BWT",     PECv2_PECC8__BWT,       PECv2_PECC8__BWT_SHIFT,     NULL,                           0},
    {"INC",     PECv2_PECC8__INC,       PECv2_PECC8__INC_SHIFT,     pecv2_pecv2_pecc8__inc_values,  ARRAY_SIZE(pecv2_pecv2_pecc8__inc_values)},
    {"CL",      PECv2_PECC8__CL,        PECv2_PECC8__CL_SHIFT,      NULL,                           0},
    {"PLEV",    PECv2_PECC8__PLEV,      PECv2_PECC8__PLEV_SHIFT,    NULL,                           0},
    {"EOPINT",  PECv2_PECC8__EOPINT,    PECv2_PECC8__EOPINT_SHIFT,  NULL,                           0},
};

static const DebugRegValue pecv2_pecv2_pecc12__inc_values[] = {
    {"NONE",    PECv2_PECC12__INC_NONE},
    {"DST",     PECv2_PECC12__INC_DST},
    {"SRC",     PECv2_PECC12__INC_SRC},
};

static const DebugRegField pecv2_pecc12__fields[] = {
    {"COUNT",   PECv2_PECC12__COUNT,    PECv2_PECC12__COUNT_SHIFT,  NULL,                           0},
    {"BWT",     PECv2_PECC12__BWT,      PECv2_PECC12__BWT_SHIFT,    NULL,                           0},
    {"INC",     PECv2_PECC12__INC,      PECv2_PECC12__INC_SHIFT,    pecv2_pecv2_pecc12__inc_values, ARRAY_SIZE(pecv2_pecv2_pecc12__inc_values)},
    {"CL",      PECv2_PECC12__CL,       PECv2_PECC12__CL_SHIFT,     NULL,                           0},
    {"PLEV",    PECv2_PECC12__PLEV,     PECv2_PECC12__PLEV_SHIFT,   NULL,                           0},
    {"EOPINT",  PECv2_PECC12__EOPINT,   PECv2_PECC12__EOPINT_SHIFT, NULL,                           0},
};

static const DebugRegField pecv2_pecisnc_fields[] = {
    {"C0IE",    PECv2_PECISNC_C0IE, PECv2_PECISNC_C0IE_SHIFT,   NULL,   0},
    {"C0IR",    PECv2_PECISNC_C0IR, PECv2_PECISNC_C0IR_SHIFT,   NULL,   0},
    {"C1IE",    PECv2_PECISNC_C1IE, PECv2_PECISNC_C1IE_SHIFT,   NULL,   0},
    {"C1IR",    PECv2_PECISNC_C1IR, PECv2_PECISNC_C1IR_SHIFT,   NULL,   0},
    {"C2IE",    PECv2_PECISNC_C2IE, PECv2_PECISNC_C2IE_SHIFT,   NULL,   0},
    {"C2IR",    PECv2_PECISNC_C2IR, PECv2_PECISNC_C2IR_SHIFT,   NULL,   0},
    {"C3IE",    PECv2_PECISNC_C3IE, PECv2_PECISNC_C3IE_SHIFT,   NULL,   0},
    {"C3IR",    PECv2_PECISNC_C3IR, PECv2_PECISNC_C3IR_SHIFT,   NULL,   0},
    {"C4IE",    PECv2_PECISNC_C4IE, PECv2_PECISNC_C4IE_SHIFT,   NULL,   0},
    {"C4IR",    PECv2_PECISNC_C4IR, PECv2_PECISNC_C4IR_SHIFT,   NULL,   0},
    {"C5IE",    PECv2_PECISNC_C5IE, PECv2_PECISNC_C5IE_SHIFT,   NULL,   0},
    {"C5IR",    PECv2_PECISNC_C5IR, PECv2_PECISNC_C5IR_SHIFT,   NULL,   0},
    {"C6IE",    PECv2_PECISNC_C6IE, PECv2_PECISNC_C6IE_SHIFT,   NULL,   0},
    {"C6IR",    PECv2_PECISNC_C6IR, PECv2_PECISNC_C6IR_SHIFT,   NULL,   0},
    {"C7IE",    PECv2_PECISNC_C7IE, PECv2_PECISNC_C7IE_SHIFT,   NULL,   0},
    {"C7IR",    PECv2_PECISNC_C7IR, PECv2_PECISNC_C7IR_SHIFT,   NULL,   0},
};

static const DebugRegField pecv2_pecxisnc_fields[] = {
    {"C8IE",    PECv2_PECXISNC_C8IE,    PECv2_PECXISNC_C8IE_SHIFT,  NULL,   0},
    {"C8IR",    PECv2_PECXISNC_C8IR,    PECv2_PECXISNC_C8IR_SHIFT,  NULL,   0},
    {"C9IE",    PECv2_PECXISNC_C9IE,    PECv2_PECXISNC_C9IE_SHIFT,  NULL,   0},
    {"C9IR",    PECv2_PECXISNC_C9IR,    PECv2_PECXISNC_C9IR_SHIFT,  NULL,   0},
    {"C10IE",   PECv2_PECXISNC_C10IE,   PECv2_PECXISNC_C10IE_SHIFT, NULL,   0},
    {"C10IR",   PECv2_PECXISNC_C10IR,   PECv2_PECXISNC_C10IR_SHIFT, NULL,   0},
    {"C11IE",   PECv2_PECXISNC_C11IE,   PECv2_PECXISNC_C11IE_SHIFT, NULL,   0},
    {"C11IR",   PECv2_PECXISNC_C11IR,   PECv2_PECXISNC_C11IR_SHIFT, NULL,   0},
    {"C12IE",   PECv2_PECXISNC_C12IE,   PECv2_PECXISNC_C12IE_SHIFT, NULL,   0},
    {"C12IR",   PECv2_PECXISNC_C12IR,   PECv2_PECXISNC_C12IR_SHIFT, NULL,   0},
    {"C13IE",   PECv2_PECXISNC_C13IE,   PECv2_PECXISNC_C13IE_SHIFT, NULL,   0},
    {"C13IR",   PECv2_PECXISNC_C13IR,   PECv2_PECXISNC_C13IR_SHIFT, NULL,   0},
    {"C14IE",   PECv2_PECXISNC_C14IE,   PECv2_PECXISNC_C14IE_SHIFT, NULL,   0},
    {"C14IR",   PECv2_PECXISNC_C14IR,   PECv2_PECXISNC_C14IR_SHIFT, NULL,   0},
    {"C15IE",   PECv2_PECXISNC_C15IE,   PECv2_PECXISNC_C15IE_SHIFT, NULL,   0},
    {"C15IR",   PECv2_PECXISNC_C15IR,   PECv2_PECXISNC_C15IR_SHIFT, NULL,   0},
};

static const DebugReg pecv2_regs[] = {
    {"PECXC8_0",    PECv2_PECXC8_0,     NULL,                   0},
    {"PECXC8_1",    PECv2_PECXC8_1,     NULL,                   0},
    {"PECXC8_2",    PECv2_PECXC8_2,     NULL,                   0},
    {"PECXC8_3",    PECv2_PECXC8_3,     NULL,                   0},
    {"PECSN12_0",   PECv2_PECSN12_0,    pecv2_pecsn12__fields,  ARRAY_SIZE(pecv2_pecsn12__fields)},
    {"PECSN12_1",   PECv2_PECSN12_1,    pecv2_pecsn12__fields,  ARRAY_SIZE(pecv2_pecsn12__fields)},
    {"PECSN12_2",   PECv2_PECSN12_2,    pecv2_pecsn12__fields,  ARRAY_SIZE(pecv2_pecsn12__fields)},
    {"PECSN12_3",   PECv2_PECSN12_3,    pecv2_pecsn12__fields,  ARRAY_SIZE(pecv2_pecsn12__fields)},
    {"PECC0_0",     PECv2_PECC0_0,      pecv2_pecc0__fields,    ARRAY_SIZE(pecv2_pecc0__fields)},
    {"PECC0_1",     PECv2_PECC0_1,      pecv2_pecc0__fields,    ARRAY_SIZE(pecv2_pecc0__fields)},
    {"PECC0_2",     PECv2_PECC0_2,      pecv2_pecc0__fields,    ARRAY_SIZE(pecv2_pecc0__fields)},
    {"PECC0_3",     PECv2_PECC0_3,      pecv2_pecc0__fields,    ARRAY_SIZE(pecv2_pecc0__fields)},
    {"PECC0_4",     PECv2_PECC0_4,      pecv2_pecc0__fields,    ARRAY_SIZE(pecv2_pecc0__fields)},
    {"PECC0_5",     PECv2_PECC0_5,      pecv2_pecc0__fields,    ARRAY_SIZE(pecv2_pecc0__fields)},
    {"PECC0_6",     PECv2_PECC0_6,      pecv2_pecc0__fields,    ARRAY_SIZE(pecv2_pecc0__fields)},
    {"PECC0_7",     PECv2_PECC0_7,      pecv2_pecc0__fields,    ARRAY_SIZE(pecv2_pecc0__fields)},
    {"PECSN0_0",    PECv2_PECSN0_0,     pecv2_pecsn0__fields,   ARRAY_SIZE(pecv2_pecsn0__fields)},
    {"PECSN0_1",    PECv2_PECSN0_1,     pecv2_pecsn0__fields,   ARRAY_SIZE(pecv2_pecsn0__fields)},
    {"PECSN0_2",    PECv2_PECSN0_2,     pecv2_pecsn0__fields,   ARRAY_SIZE(pecv2_pecsn0__fields)},
    {"PECSN0_3",    PECv2_PECSN0_3,     pecv2_pecsn0__fields,   ARRAY_SIZE(pecv2_pecsn0__fields)},
    {"PECSN0_4",    PECv2_PECSN0_4,     pecv2_pecsn0__fields,   ARRAY_SIZE(pecv2_pecsn0__fields)},
    {"PECSN0_5",    PECv2_PECSN0_5,     pecv2_pecsn0__fields,   ARRAY_SIZE(pecv2_pecsn0__fields)},
    {"PECSN0_6",    PECv2_PECSN0_6,     pecv2_pecsn0__fields,   ARRAY_SIZE(pecv2_pecsn0__fields)},
    {"PECSN0_7",    PECv2_PECSN0_7,     pecv2_pecsn0__fields,   ARRAY_SIZE(pecv2_pecsn0__fields)},
    {"PECSN8_0",    PECv2_PECSN8_0,     pecv2_pecsn8__fields,   ARRAY_SIZE(pecv2_pecsn8__fields)},
    {"PECSN8_1",    PECv2_PECSN8_1,     pecv2_pecsn8__fields,   ARRAY_SIZE(pecv2_pecsn8__fields)},
    {"PECSN8_2",    PECv2_PECSN8_2,     pecv2_pecsn8__fields,   ARRAY_SIZE(pecv2_pecsn8__fields)},
    {"PECSN8_3",    PECv2_PECSN8_3,     pecv2_pecsn8__fields,   ARRAY_SIZE(pecv2_pecsn8__fields)},
    {"PECC8_0",     PECv2_PECC8_0,      pecv2_pecc8__fields,    ARRAY_SIZE(pecv2_pecc8__fields)},
    {"PECC8_1",     PECv2_PECC8_1,      pecv2_pecc8__fields,    ARRAY_SIZE(pecv2_pecc8__fields)},
    {"PECC8_2",     PECv2_PECC8_2,      pecv2_pecc8__fields,    ARRAY_SIZE(pecv2_pecc8__fields)},
    {"PECC8_3",     PECv2_PECC8_3,      pecv2_pecc8__fields,    ARRAY_SIZE(pecv2_pecc8__fields)},
    {"PECXC0_0",    PECv2_PECXC0_0,     NULL,                   0},
    {"PECXC0_1",    PECv2_PECXC0_1,     NULL,                   0},
    {"PECXC0_2",    PECv2_PECXC0_2,     NULL,                   0},
    {"PECXC0_3",    PECv2_PECXC0_3,     NULL,                   0},
    {"PECC12_0",    PECv2_PECC12_0,     pecv2_pecc12__fields,   ARRAY_SIZE(pecv2_pecc12__fields)},
    {"PECC12_1",    PECv2_PECC12_1,     pecv2_pecc12__fields,   ARRAY_SIZE(pecv2_pecc12__fields)},
    {"PECC12_2",    PECv2_PECC12_2,     pecv2_pecc12__fields,   ARRAY_SIZE(pecv2_pecc12__fields)},
    {"PECC12_3",    PECv2_PECC12_3,     pecv2_pecc12__fields,   ARRAY_SIZE(pecv2_pecc12__fields)},
    {"PECISNC",     PECv2_PECISNC,      pecv2_pecisnc_fields,   ARRAY_SIZE(pecv2_pecisnc_fields)},
    {"PECXISNC",    PECv2_PECXISNC,     pecv2_pecxisnc_fields,  ARRAY_SIZE(pecv2_pecxisnc_fields)},
};

const DebugRegs c166_pecv2_debug_regs = {
    .regs = pecv2_regs,
    .count = ARRAY_SIZE(pecv2_regs),
    .reg_size = 2,
    .addr_digits = 8,
};
