#include "qemu/osdep.h"
#include "regs-v2.h"

static const DebugRegField wdtv2_wdtcon_fields[] = {
    {"WDTIN",   WDTv2_WDTCON_WDTIN,     WDTv2_WDTCON_WDTIN_SHIFT,   NULL,   0},
    {"WDTR",    WDTv2_WDTCON_WDTR,      WDTv2_WDTCON_WDTR_SHIFT,    NULL,   0},
    {"SWR",     WDTv2_WDTCON_SWR,       WDTv2_WDTCON_SWR_SHIFT,     NULL,   0},
    {"SHWR",    WDTv2_WDTCON_SHWR,      WDTv2_WDTCON_SHWR_SHIFT,    NULL,   0},
    {"LHWR",    WDTv2_WDTCON_LHWR,      WDTv2_WDTCON_LHWR_SHIFT,    NULL,   0},
    {"PONR",    WDTv2_WDTCON_PONR,      WDTv2_WDTCON_PONR_SHIFT,    NULL,   0},
    {"WDTPRE",  WDTv2_WDTCON_WDTPRE,    WDTv2_WDTCON_WDTPRE_SHIFT,  NULL,   0},
    {"WDTREL",  WDTv2_WDTCON_WDTREL,    WDTv2_WDTCON_WDTREL_SHIFT,  NULL,   0},
};

static const DebugReg wdtv2_regs[] = {
    {"WDT",     WDTv2_WDT,      NULL,                   0},
    {"WDTCON",  WDTv2_WDTCON,   wdtv2_wdtcon_fields,    ARRAY_SIZE(wdtv2_wdtcon_fields)},
};

const DebugRegs c166_wdtv2_debug_regs = {
    .regs = wdtv2_regs,
    .count = ARRAY_SIZE(wdtv2_regs),
    .reg_size = 2,
    .addr_digits = 8,
};
