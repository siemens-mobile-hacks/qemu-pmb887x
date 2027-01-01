#include "qemu/osdep.h"
#include "regs.h"

static const DebugRegField xbus_xadrs1__fields[] = {
    {"RGSZ",    XBUS_XADRS1__RGSZ,  XBUS_XADRS1__RGSZ_SHIFT,    NULL,   0},
    {"RGSAD",   XBUS_XADRS1__RGSAD, XBUS_XADRS1__RGSAD_SHIFT,   NULL,   0},
};

static const DebugRegValue xbus_xbus_xbcon1__btyp_values[] = {
    {"DEMUX_8BIT",  XBUS_XBCON1__BTYP_DEMUX_8BIT},
    {"DEMUX_16BIT", XBUS_XBCON1__BTYP_DEMUX_16BIT},
};

static const DebugRegField xbus_xbcon1__fields[] = {
    {"MCTC",    XBUS_XBCON1__MCTC,      XBUS_XBCON1__MCTC_SHIFT,    NULL,                           0},
    {"BTYP",    XBUS_XBCON1__BTYP,      XBUS_XBCON1__BTYP_SHIFT,    xbus_xbus_xbcon1__btyp_values,  ARRAY_SIZE(xbus_xbus_xbcon1__btyp_values)},
    {"BUSACT",  XBUS_XBCON1__BUSACT,    XBUS_XBCON1__BUSACT_SHIFT,  NULL,                           0},
    {"RDYEN",   XBUS_XBCON1__RDYEN,     XBUS_XBCON1__RDYEN_SHIFT,   NULL,                           0},
};

static const DebugReg xbus_regs[] = {
    {"XADRS1_0",    XBUS_XADRS1_0,  xbus_xadrs1__fields,    ARRAY_SIZE(xbus_xadrs1__fields)},
    {"XADRS1_1",    XBUS_XADRS1_1,  xbus_xadrs1__fields,    ARRAY_SIZE(xbus_xadrs1__fields)},
    {"XADRS1_2",    XBUS_XADRS1_2,  xbus_xadrs1__fields,    ARRAY_SIZE(xbus_xadrs1__fields)},
    {"XADRS1_3",    XBUS_XADRS1_3,  xbus_xadrs1__fields,    ARRAY_SIZE(xbus_xadrs1__fields)},
    {"XADRS1_4",    XBUS_XADRS1_4,  xbus_xadrs1__fields,    ARRAY_SIZE(xbus_xadrs1__fields)},
    {"XADRS1_5",    XBUS_XADRS1_5,  xbus_xadrs1__fields,    ARRAY_SIZE(xbus_xadrs1__fields)},
    {"XBCON1_0",    XBUS_XBCON1_0,  xbus_xbcon1__fields,    ARRAY_SIZE(xbus_xbcon1__fields)},
    {"XBCON1_1",    XBUS_XBCON1_1,  xbus_xbcon1__fields,    ARRAY_SIZE(xbus_xbcon1__fields)},
    {"XBCON1_2",    XBUS_XBCON1_2,  xbus_xbcon1__fields,    ARRAY_SIZE(xbus_xbcon1__fields)},
    {"XBCON1_3",    XBUS_XBCON1_3,  xbus_xbcon1__fields,    ARRAY_SIZE(xbus_xbcon1__fields)},
    {"XBCON1_4",    XBUS_XBCON1_4,  xbus_xbcon1__fields,    ARRAY_SIZE(xbus_xbcon1__fields)},
    {"XBCON1_5",    XBUS_XBCON1_5,  xbus_xbcon1__fields,    ARRAY_SIZE(xbus_xbcon1__fields)},
};

const DebugRegs c166_xbus_debug_regs = {
    .regs = xbus_regs,
    .count = ARRAY_SIZE(xbus_regs),
    .reg_size = 2,
    .addr_digits = 8,
};
