#include "qemu/osdep.h"
#include "regs.h"

static const DebugRegField l2f50021p00_caset_fields[] = {
    { "END_HIGH",   L2F50021P00_CASET_END_HIGH,     L2F50021P00_CASET_END_HIGH_SHIFT,   NULL,   0 },
    { "END_LOW",    L2F50021P00_CASET_END_LOW,      L2F50021P00_CASET_END_LOW_SHIFT,    NULL,   0 },
    { "START_HIGH", L2F50021P00_CASET_START_HIGH,   L2F50021P00_CASET_START_HIGH_SHIFT, NULL,   0 },
    { "START_LOW",  L2F50021P00_CASET_START_LOW,    L2F50021P00_CASET_START_LOW_SHIFT,  NULL,   0 },
};

static const DebugRegField l2f50021p00_epsrwr_fields[] = {
    { "EVR",            L2F50021P00_EPSRWR_EVR,         L2F50021P00_EPSRWR_EVR_SHIFT,           NULL,   0 },
    { "INSTRUCTION",    L2F50021P00_EPSRWR_INSTRUCTION, L2F50021P00_EPSRWR_INSTRUCTION_SHIFT,   NULL,   0 },
};

static const DebugRegField l2f50021p00_paset_fields[] = {
    { "END",    L2F50021P00_PASET_END,      L2F50021P00_PASET_END_SHIFT,    NULL,   0 },
    { "START",  L2F50021P00_PASET_START,    L2F50021P00_PASET_START_SHIFT,  NULL,   0 },
};

static const DebugRegField l2f50021p00_ptlin_fields[] = {
    { "END_PAGE",   L2F50021P00_PTLIN_END_PAGE,     L2F50021P00_PTLIN_END_PAGE_SHIFT,   NULL,   0 },
    { "START_PAGE", L2F50021P00_PTLIN_START_PAGE,   L2F50021P00_PTLIN_START_PAGE_SHIFT, NULL,   0 },
};

static const DebugRegValue l2f50021p00_ascset_fields_mode_values[] = {
    { "CENTER", L2F50021P00_ASCSET_MODE_CENTER },
    { "TOP",    L2F50021P00_ASCSET_MODE_TOP },
    { "BOTTOM", L2F50021P00_ASCSET_MODE_BOTTOM },
    { "FULL",   L2F50021P00_ASCSET_MODE_FULL },
};

static const DebugRegField l2f50021p00_ascset_fields[] = {
    { "MODE",           L2F50021P00_ASCSET_MODE,            L2F50021P00_ASCSET_MODE_SHIFT,              l2f50021p00_ascset_fields_mode_values,  ARRAY_SIZE(l2f50021p00_ascset_fields_mode_values) },
    { "SPECIFIED_PAGE", L2F50021P00_ASCSET_SPECIFIED_PAGE,  L2F50021P00_ASCSET_SPECIFIED_PAGE_SHIFT,    NULL,                                   0 },
    { "END_PAGE",       L2F50021P00_ASCSET_END_PAGE,        L2F50021P00_ASCSET_END_PAGE_SHIFT,          NULL,                                   0 },
    { "START_PAGE",     L2F50021P00_ASCSET_START_PAGE,      L2F50021P00_ASCSET_START_PAGE_SHIFT,        NULL,                                   0 },
};

static const DebugRegField l2f50021p00_scstart_fields[] = {
    { "START_PAGE", L2F50021P00_SCSTART_START_PAGE, L2F50021P00_SCSTART_START_PAGE_SHIFT,   NULL,   0 },
};

static const DebugRegValue l2f50021p00_datctl_fields_mode_values[] = {
    { "MODE_666_8",     L2F50021P00_DATCTL_MODE_MODE_666_8 },
    { "MODE_332_8",     L2F50021P00_DATCTL_MODE_MODE_332_8 },
    { "MODE_565_16",    L2F50021P00_DATCTL_MODE_MODE_565_16 },
    { "MODE_444_8",     L2F50021P00_DATCTL_MODE_MODE_444_8 },
};

static const DebugRegField l2f50021p00_datctl_fields[] = {
    { "MODE_565_8", L2F50021P00_DATCTL_MODE_565_8,  L2F50021P00_DATCTL_MODE_565_8_SHIFT,    NULL,                                   0 },
    { "MODE",       L2F50021P00_DATCTL_MODE,        L2F50021P00_DATCTL_MODE_SHIFT,          l2f50021p00_datctl_fields_mode_values,  ARRAY_SIZE(l2f50021p00_datctl_fields_mode_values) },
};

static const DebugRegValue l2f50021p00_gsset_fields_grayscale_values[] = {
    { "GRAY_64",    L2F50021P00_GSSET_GRAYSCALE_GRAY_64 },
    { "GRAY_16",    L2F50021P00_GSSET_GRAYSCALE_GRAY_16 },
    { "GRAY_2",     L2F50021P00_GSSET_GRAYSCALE_GRAY_2 },
};

static const DebugRegField l2f50021p00_gsset_fields[] = {
    { "GRAYSCALE",  L2F50021P00_GSSET_GRAYSCALE,    L2F50021P00_GSSET_GRAYSCALE_SHIFT,  l2f50021p00_gsset_fields_grayscale_values,  ARRAY_SIZE(l2f50021p00_gsset_fields_grayscale_values) },
};

static const DebugReg l2f50021p00_regs[] = {
    { "UNK07",      L2F50021P00_UNK07,      NULL,                       0 },
    { "CASET",      L2F50021P00_CASET,      l2f50021p00_caset_fields,   ARRAY_SIZE(l2f50021p00_caset_fields) },
    { "UNK16",      L2F50021P00_UNK16,      NULL,                       0 },
    { "NOP",        L2F50021P00_NOP,        NULL,                       0 },
    { "RAMWR",      L2F50021P00_RAMWR,      NULL,                       0 },
    { "RAMRD",      L2F50021P00_RAMRD,      NULL,                       0 },
    { "EPCTIN",     L2F50021P00_EPCTIN,     NULL,                       0 },
    { "EPCTOUT",    L2F50021P00_EPCTOUT,    NULL,                       0 },
    { "EPSRWR",     L2F50021P00_EPSRWR,     l2f50021p00_epsrwr_fields,  ARRAY_SIZE(l2f50021p00_epsrwr_fields) },
    { "EPMWR",      L2F50021P00_EPMWR,      NULL,                       0 },
    { "EPMRD",      L2F50021P00_EPMRD,      NULL,                       0 },
    { "EPSRRD",     L2F50021P00_EPSRRD,     NULL,                       0 },
    { "PASET",      L2F50021P00_PASET,      l2f50021p00_paset_fields,   ARRAY_SIZE(l2f50021p00_paset_fields) },
    { "UNK76",      L2F50021P00_UNK76,      NULL,                       0 },
    { "SLPOUT",     L2F50021P00_SLPOUT,     NULL,                       0 },
    { "SLPIN",      L2F50021P00_SLPIN,      NULL,                       0 },
    { "DISNOR",     L2F50021P00_DISNOR,     NULL,                       0 },
    { "DISINV",     L2F50021P00_DISINV,     NULL,                       0 },
    { "PTLIN",      L2F50021P00_PTLIN,      l2f50021p00_ptlin_fields,   ARRAY_SIZE(l2f50021p00_ptlin_fields) },
    { "PTLOUT",     L2F50021P00_PTLOUT,     NULL,                       0 },
    { "ASCSET",     L2F50021P00_ASCSET,     l2f50021p00_ascset_fields,  ARRAY_SIZE(l2f50021p00_ascset_fields) },
    { "SCSTART",    L2F50021P00_SCSTART,    l2f50021p00_scstart_fields, ARRAY_SIZE(l2f50021p00_scstart_fields) },
    { "DISOFF",     L2F50021P00_DISOFF,     NULL,                       0 },
    { "DISON",      L2F50021P00_DISON,      NULL,                       0 },
    { "DATCTL",     L2F50021P00_DATCTL,     l2f50021p00_datctl_fields,  ARRAY_SIZE(l2f50021p00_datctl_fields) },
    { "VOLCTR",     L2F50021P00_VOLCTR,     NULL,                       0 },
    { "DISCTL",     L2F50021P00_DISCTL,     NULL,                       0 },
    { "GCP64",      L2F50021P00_GCP64,      NULL,                       0 },
    { "GCP16",      L2F50021P00_GCP16,      NULL,                       0 },
    { "GSSET",      L2F50021P00_GSSET,      l2f50021p00_gsset_fields,   ARRAY_SIZE(l2f50021p00_gsset_fields) },
};

const DebugRegs l2f50021p00_debug_regs = {
    .regs = l2f50021p00_regs,
    .count = ARRAY_SIZE(l2f50021p00_regs),
    .reg_size = 1,
    .addr_digits = 2,
};
