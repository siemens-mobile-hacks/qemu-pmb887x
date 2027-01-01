#include "qemu/osdep.h"
#include "regs.h"

static const DebugRegValue s1d19xxx_teon_fields_mode_values[] = {
    { "FRAME",          S1D19XXX_TEON_MODE_FRAME },
    { "FRAME_AND_LINE", S1D19XXX_TEON_MODE_FRAME_AND_LINE },
};

static const DebugRegField s1d19xxx_teon_fields[] = {
    { "MODE",   S1D19XXX_TEON_MODE, S1D19XXX_TEON_MODE_SHIFT,   s1d19xxx_teon_fields_mode_values,   ARRAY_SIZE(s1d19xxx_teon_fields_mode_values) },
};

static const DebugRegField s1d19xxx_madctl_fields[] = {
    { "B0",             S1D19XXX_MADCTL_B0,             S1D19XXX_MADCTL_B0_SHIFT,               NULL,   0 },
    { "BGR",            S1D19XXX_MADCTL_BGR,            S1D19XXX_MADCTL_BGR_SHIFT,              NULL,   0 },
    { "B4",             S1D19XXX_MADCTL_B4,             S1D19XXX_MADCTL_B4_SHIFT,               NULL,   0 },
    { "VERTICAL",       S1D19XXX_MADCTL_VERTICAL,       S1D19XXX_MADCTL_VERTICAL_SHIFT,         NULL,   0 },
    { "RIGHT_TO_LEFT",  S1D19XXX_MADCTL_RIGHT_TO_LEFT,  S1D19XXX_MADCTL_RIGHT_TO_LEFT_SHIFT,    NULL,   0 },
    { "BOTTOM_TO_TOP",  S1D19XXX_MADCTL_BOTTOM_TO_TOP,  S1D19XXX_MADCTL_BOTTOM_TO_TOP_SHIFT,    NULL,   0 },
};

static const DebugRegValue s1d19xxx_colmod_fields_format_values[] = {
    { "444",    S1D19XXX_COLMOD_FORMAT_444 },
    { "565",    S1D19XXX_COLMOD_FORMAT_565 },
    { "666",    S1D19XXX_COLMOD_FORMAT_666 },
    { "888",    S1D19XXX_COLMOD_FORMAT_888 },
};

static const DebugRegField s1d19xxx_colmod_fields[] = {
    { "FORMAT", S1D19XXX_COLMOD_FORMAT, S1D19XXX_COLMOD_FORMAT_SHIFT,   s1d19xxx_colmod_fields_format_values,   ARRAY_SIZE(s1d19xxx_colmod_fields_format_values) },
};

static const DebugReg s1d19xxx_regs[] = {
    { "NOP",        S1D19XXX_NOP,           NULL,                   0 },
    { "SWRESET",    S1D19XXX_SWRESET,       NULL,                   0 },
    { "RDDIDIF",    S1D19XXX_RDDIDIF,       NULL,                   0 },
    { "RDDST",      S1D19XXX_RDDST,         NULL,                   0 },
    { "SLPIN",      S1D19XXX_SLPIN,         NULL,                   0 },
    { "SLPOUT",     S1D19XXX_SLPOUT,        NULL,                   0 },
    { "PTLON",      S1D19XXX_PTLON,         NULL,                   0 },
    { "NORON",      S1D19XXX_NORON,         NULL,                   0 },
    { "GAMSET",     S1D19XXX_GAMSET,        NULL,                   0 },
    { "DISOFF",     S1D19XXX_DISOFF,        NULL,                   0 },
    { "DISON",      S1D19XXX_DISON,         NULL,                   0 },
    { "CASET",      S1D19XXX_CASET,         NULL,                   0 },
    { "PASET",      S1D19XXX_PASET,         NULL,                   0 },
    { "RAMWR",      S1D19XXX_RAMWR,         NULL,                   0 },
    { "RGBSET",     S1D19XXX_RGBSET,        NULL,                   0 },
    { "RAMRD",      S1D19XXX_RAMRD,         NULL,                   0 },
    { "PTLAR",      S1D19XXX_PTLAR,         NULL,                   0 },
    { "TEOFF",      S1D19XXX_TEOFF,         NULL,                   0 },
    { "TEON",       S1D19XXX_TEON,          s1d19xxx_teon_fields,   ARRAY_SIZE(s1d19xxx_teon_fields) },
    { "MADCTL",     S1D19XXX_MADCTL,        s1d19xxx_madctl_fields, ARRAY_SIZE(s1d19xxx_madctl_fields) },
    { "COLMOD",     S1D19XXX_COLMOD,        s1d19xxx_colmod_fields, ARRAY_SIZE(s1d19xxx_colmod_fields) },
    { "DISCTL",     S1D19XXX_DISCTL,        NULL,                   0 },
    { "IFMOD",      S1D19XXX_IFMOD,         NULL,                   0 },
    { "UNKC6",      S1D19XXX_UNKC6,         NULL,                   0 },
    { "UNKC7",      S1D19XXX_UNKC7,         NULL,                   0 },
    { "GCPSET0",    S1D19XXX_GCPSET(0),     NULL,                   0 },
    { "GCPSET1",    S1D19XXX_GCPSET(1),     NULL,                   0 },
    { "GCPSET2",    S1D19XXX_GCPSET(2),     NULL,                   0 },
    { "GCPSET3",    S1D19XXX_GCPSET(3),     NULL,                   0 },
    { "GCPSET4",    S1D19XXX_GCPSET(4),     NULL,                   0 },
    { "GCPSET5",    S1D19XXX_GCPSET(5),     NULL,                   0 },
    { "GCPSET6",    S1D19XXX_GCPSET(6),     NULL,                   0 },
    { "GCPSET7",    S1D19XXX_GCPSET(7),     NULL,                   0 },
    { "GCPSET8",    S1D19XXX_GCPSET(8),     NULL,                   0 },
    { "GCPSET9",    S1D19XXX_GCPSET(9),     NULL,                   0 },
    { "GCPSET10",   S1D19XXX_GCPSET(10),    NULL,                   0 },
    { "GCPSET11",   S1D19XXX_GCPSET(11),    NULL,                   0 },
    { "GCPSET12",   S1D19XXX_GCPSET(12),    NULL,                   0 },
    { "GCPSET13",   S1D19XXX_GCPSET(13),    NULL,                   0 },
};

const DebugRegs s1d19xxx_debug_regs = {
    .regs = s1d19xxx_regs,
    .count = ARRAY_SIZE(s1d19xxx_regs),
    .reg_size = 1,
    .addr_digits = 2,
};
