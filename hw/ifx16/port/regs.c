#include "qemu/osdep.h"
#include "regs.h"

static const DebugRegField port_padie_fields[] = {
    {"UNK0",    PORT_PADIE_UNK0,    PORT_PADIE_UNK0_SHIFT,  NULL,   0},
    {"KP6",     PORT_PADIE_KP6,     PORT_PADIE_KP6_SHIFT,   NULL,   0},
    {"KP7",     PORT_PADIE_KP7,     PORT_PADIE_KP7_SHIFT,   NULL,   0},
    {"KP8",     PORT_PADIE_KP8,     PORT_PADIE_KP8_SHIFT,   NULL,   0},
    {"KP9",     PORT_PADIE_KP9,     PORT_PADIE_KP9_SHIFT,   NULL,   0},
};

static const DebugRegField port_padod_fields[] = {
    {"UNK0",    PORT_PADOD_UNK0,    PORT_PADOD_UNK0_SHIFT,  NULL,   0},
    {"UNK5",    PORT_PADOD_UNK5,    PORT_PADOD_UNK5_SHIFT,  NULL,   0},
    {"SDA",     PORT_PADOD_SDA,     PORT_PADOD_SDA_SHIFT,   NULL,   0},
};

static const DebugRegField port_padpu_fields[] = {
    {"KP6",     PORT_PADPU_KP6,     PORT_PADPU_KP6_SHIFT,   NULL,   0},
    {"KP7",     PORT_PADPU_KP7,     PORT_PADPU_KP7_SHIFT,   NULL,   0},
    {"KP8",     PORT_PADPU_KP8,     PORT_PADPU_KP8_SHIFT,   NULL,   0},
    {"KP9",     PORT_PADPU_KP9,     PORT_PADPU_KP9_SHIFT,   NULL,   0},
    {"P3_10",   PORT_PADPU_P3_10,   PORT_PADPU_P3_10_SHIFT, NULL,   0},
};

static const DebugReg port_regs[] = {
    {"DP0L",    PORT_DP0L,      NULL,               0},
    {"DP0H",    PORT_DP0H,      NULL,               0},
    {"DP1L",    PORT_DP1L,      NULL,               0},
    {"DP1H",    PORT_DP1H,      NULL,               0},
    {"P3ALT0",  PORT_P3ALT0,    NULL,               0},
    {"P3ALT1",  PORT_P3ALT1,    NULL,               0},
    {"P4ALT0",  PORT_P4ALT0,    NULL,               0},
    {"P4ALT1",  PORT_P4ALT1,    NULL,               0},
    {"P6ALT0",  PORT_P6ALT0,    NULL,               0},
    {"P6ALT1",  PORT_P6ALT1,    NULL,               0},
    {"P7ALT0",  PORT_P7ALT0,    NULL,               0},
    {"P7ALT1",  PORT_P7ALT1,    NULL,               0},
    {"P8ALT0",  PORT_P8ALT0,    NULL,               0},
    {"P8ALT1",  PORT_P8ALT1,    NULL,               0},
    {"PADIE",   PORT_PADIE,     port_padie_fields,  ARRAY_SIZE(port_padie_fields)},
    {"PADOD",   PORT_PADOD,     port_padod_fields,  ARRAY_SIZE(port_padod_fields)},
    {"PADPU",   PORT_PADPU,     port_padpu_fields,  ARRAY_SIZE(port_padpu_fields)},
    {"P0L",     PORT_P0L,       NULL,               0},
    {"P0H",     PORT_P0H,       NULL,               0},
    {"P1L",     PORT_P1L,       NULL,               0},
    {"P1H",     PORT_P1H,       NULL,               0},
    {"P5",      PORT_P5,        NULL,               0},
    {"P2",      PORT_P2,        NULL,               0},
    {"DP2",     PORT_DP2,       NULL,               0},
    {"P3",      PORT_P3,        NULL,               0},
    {"DP3",     PORT_DP3,       NULL,               0},
    {"P4",      PORT_P4,        NULL,               0},
    {"DP4",     PORT_DP4,       NULL,               0},
    {"P6",      PORT_P6,        NULL,               0},
    {"DP6",     PORT_DP6,       NULL,               0},
    {"P7",      PORT_P7,        NULL,               0},
    {"DP7",     PORT_DP7,       NULL,               0},
    {"P8",      PORT_P8,        NULL,               0},
    {"DP8",     PORT_DP8,       NULL,               0},
};

const DebugRegs c166_port_debug_regs = {
    .regs = port_regs,
    .count = ARRAY_SIZE(port_regs),
    .reg_size = 2,
    .addr_digits = 8,
};
