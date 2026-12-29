#include "qemu/osdep.h"
#include "regs.h"

static const DebugRegField tea5767hn_write_byte_1_fields[] = {
    { "PLL_13_08",  TEA5767HN_WRITE_BYTE_1_PLL_13_08,   TEA5767HN_WRITE_BYTE_1_PLL_13_08_SHIFT, NULL,   0 },
    { "SM",         TEA5767HN_WRITE_BYTE_1_SM,          TEA5767HN_WRITE_BYTE_1_SM_SHIFT,        NULL,   0 },
    { "MUTE",       TEA5767HN_WRITE_BYTE_1_MUTE,        TEA5767HN_WRITE_BYTE_1_MUTE_SHIFT,      NULL,   0 },
};

static const DebugRegField tea5767hn_write_byte_2_fields[] = {
    { "PLL_07_00",  TEA5767HN_WRITE_BYTE_2_PLL_07_00,   TEA5767HN_WRITE_BYTE_2_PLL_07_00_SHIFT, NULL,   0 },
};

static const DebugRegValue tea5767hn_write_byte_3_fields_ssl_values[] = {
    { "NOT_ALLOWED",    TEA5767HN_WRITE_BYTE_3_SSL_NOT_ALLOWED },
    { "LOW",            TEA5767HN_WRITE_BYTE_3_SSL_LOW },
    { "MID",            TEA5767HN_WRITE_BYTE_3_SSL_MID },
    { "HIGH",           TEA5767HN_WRITE_BYTE_3_SSL_HIGH },
};

static const DebugRegField tea5767hn_write_byte_3_fields[] = {
    { "SWP1",   TEA5767HN_WRITE_BYTE_3_SWP1,    TEA5767HN_WRITE_BYTE_3_SWP1_SHIFT,  NULL,                                       0 },
    { "ML",     TEA5767HN_WRITE_BYTE_3_ML,      TEA5767HN_WRITE_BYTE_3_ML_SHIFT,    NULL,                                       0 },
    { "MR",     TEA5767HN_WRITE_BYTE_3_MR,      TEA5767HN_WRITE_BYTE_3_MR_SHIFT,    NULL,                                       0 },
    { "MS",     TEA5767HN_WRITE_BYTE_3_MS,      TEA5767HN_WRITE_BYTE_3_MS_SHIFT,    NULL,                                       0 },
    { "HLSI",   TEA5767HN_WRITE_BYTE_3_HLSI,    TEA5767HN_WRITE_BYTE_3_HLSI_SHIFT,  NULL,                                       0 },
    { "SSL",    TEA5767HN_WRITE_BYTE_3_SSL,     TEA5767HN_WRITE_BYTE_3_SSL_SHIFT,   tea5767hn_write_byte_3_fields_ssl_values,   ARRAY_SIZE(tea5767hn_write_byte_3_fields_ssl_values) },
    { "SUD",    TEA5767HN_WRITE_BYTE_3_SUD,     TEA5767HN_WRITE_BYTE_3_SUD_SHIFT,   NULL,                                       0 },
};

static const DebugRegField tea5767hn_write_byte_4_fields[] = {
    { "SI",     TEA5767HN_WRITE_BYTE_4_SI,      TEA5767HN_WRITE_BYTE_4_SI_SHIFT,    NULL,   0 },
    { "SNC",    TEA5767HN_WRITE_BYTE_4_SNC,     TEA5767HN_WRITE_BYTE_4_SNC_SHIFT,   NULL,   0 },
    { "HCC",    TEA5767HN_WRITE_BYTE_4_HCC,     TEA5767HN_WRITE_BYTE_4_HCC_SHIFT,   NULL,   0 },
    { "SMUTE",  TEA5767HN_WRITE_BYTE_4_SMUTE,   TEA5767HN_WRITE_BYTE_4_SMUTE_SHIFT, NULL,   0 },
    { "XTAL",   TEA5767HN_WRITE_BYTE_4_XTAL,    TEA5767HN_WRITE_BYTE_4_XTAL_SHIFT,  NULL,   0 },
    { "BL",     TEA5767HN_WRITE_BYTE_4_BL,      TEA5767HN_WRITE_BYTE_4_BL_SHIFT,    NULL,   0 },
    { "STBY",   TEA5767HN_WRITE_BYTE_4_STBY,    TEA5767HN_WRITE_BYTE_4_STBY_SHIFT,  NULL,   0 },
    { "SWP2",   TEA5767HN_WRITE_BYTE_4_SWP2,    TEA5767HN_WRITE_BYTE_4_SWP2_SHIFT,  NULL,   0 },
};

static const DebugRegField tea5767hn_write_byte_5_fields[] = {
    { "DTC",    TEA5767HN_WRITE_BYTE_5_DTC,     TEA5767HN_WRITE_BYTE_5_DTC_SHIFT,       NULL,   0 },
    { "PLLREF", TEA5767HN_WRITE_BYTE_5_PLLREF,  TEA5767HN_WRITE_BYTE_5_PLLREF_SHIFT,    NULL,   0 },
};

static const DebugRegField tea5767hn_read_byte_1_fields[] = {
    { "PLL_13_08",  TEA5767HN_READ_BYTE_1_PLL_13_08,    TEA5767HN_READ_BYTE_1_PLL_13_08_SHIFT,  NULL,   0 },
    { "BLF",        TEA5767HN_READ_BYTE_1_BLF,          TEA5767HN_READ_BYTE_1_BLF_SHIFT,        NULL,   0 },
    { "RF",         TEA5767HN_READ_BYTE_1_RF,           TEA5767HN_READ_BYTE_1_RF_SHIFT,         NULL,   0 },
};

static const DebugRegField tea5767hn_read_byte_2_fields[] = {
    { "PLL_07_00",  TEA5767HN_READ_BYTE_2_PLL_07_00,    TEA5767HN_READ_BYTE_2_PLL_07_00_SHIFT,  NULL,   0 },
};

static const DebugRegField tea5767hn_read_byte_3_fields[] = {
    { "IF",     TEA5767HN_READ_BYTE_3_IF,       TEA5767HN_READ_BYTE_3_IF_SHIFT,     NULL,   0 },
    { "STEREO", TEA5767HN_READ_BYTE_3_STEREO,   TEA5767HN_READ_BYTE_3_STEREO_SHIFT, NULL,   0 },
};

static const DebugRegField tea5767hn_read_byte_4_fields[] = {
    { "CI",     TEA5767HN_READ_BYTE_4_CI,   TEA5767HN_READ_BYTE_4_CI_SHIFT,     NULL,   0 },
    { "LEV",    TEA5767HN_READ_BYTE_4_LEV,  TEA5767HN_READ_BYTE_4_LEV_SHIFT,    NULL,   0 },
};

static const DebugReg tea5767hn_regs[] = {
    { "WRITE_BYTE_1",   TEA5767HN_WRITE_BYTE_1, tea5767hn_write_byte_1_fields,  ARRAY_SIZE(tea5767hn_write_byte_1_fields) },
    { "WRITE_BYTE_2",   TEA5767HN_WRITE_BYTE_2, tea5767hn_write_byte_2_fields,  ARRAY_SIZE(tea5767hn_write_byte_2_fields) },
    { "WRITE_BYTE_3",   TEA5767HN_WRITE_BYTE_3, tea5767hn_write_byte_3_fields,  ARRAY_SIZE(tea5767hn_write_byte_3_fields) },
    { "WRITE_BYTE_4",   TEA5767HN_WRITE_BYTE_4, tea5767hn_write_byte_4_fields,  ARRAY_SIZE(tea5767hn_write_byte_4_fields) },
    { "WRITE_BYTE_5",   TEA5767HN_WRITE_BYTE_5, tea5767hn_write_byte_5_fields,  ARRAY_SIZE(tea5767hn_write_byte_5_fields) },
    { "READ_BYTE_1",    TEA5767HN_READ_BYTE_1,  tea5767hn_read_byte_1_fields,   ARRAY_SIZE(tea5767hn_read_byte_1_fields) },
    { "READ_BYTE_2",    TEA5767HN_READ_BYTE_2,  tea5767hn_read_byte_2_fields,   ARRAY_SIZE(tea5767hn_read_byte_2_fields) },
    { "READ_BYTE_3",    TEA5767HN_READ_BYTE_3,  tea5767hn_read_byte_3_fields,   ARRAY_SIZE(tea5767hn_read_byte_3_fields) },
    { "READ_BYTE_4",    TEA5767HN_READ_BYTE_4,  tea5767hn_read_byte_4_fields,   ARRAY_SIZE(tea5767hn_read_byte_4_fields) },
    { "READ_BYTE_5",    TEA5767HN_READ_BYTE_5,  NULL,                           0 },
};

const DebugRegs tea5767hn_debug_regs = {
    .regs = tea5767hn_regs,
    .count = ARRAY_SIZE(tea5767hn_regs),
    .reg_size = 1,
    .addr_digits = 2,
};
