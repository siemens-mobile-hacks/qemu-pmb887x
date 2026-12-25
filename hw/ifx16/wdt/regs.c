#include "qemu/osdep.h"
#include "regs.h"

static const DebugRegField wdt_wdtcon_fields[] = {
    {"WDTIN",   WDT_WDTCON_WDTIN,   WDT_WDTCON_WDTIN_SHIFT,     NULL,   0},
    {"WDTR",    WDT_WDTCON_WDTR,    WDT_WDTCON_WDTR_SHIFT,      NULL,   0},
    {"SWR",     WDT_WDTCON_SWR,     WDT_WDTCON_SWR_SHIFT,       NULL,   0},
    {"SHWR",    WDT_WDTCON_SHWR,    WDT_WDTCON_SHWR_SHIFT,      NULL,   0},
    {"LHWR",    WDT_WDTCON_LHWR,    WDT_WDTCON_LHWR_SHIFT,      NULL,   0},
    {"PONR",    WDT_WDTCON_PONR,    WDT_WDTCON_PONR_SHIFT,      NULL,   0},
    {"WDTPRE",  WDT_WDTCON_WDTPRE,  WDT_WDTCON_WDTPRE_SHIFT,    NULL,   0},
    {"WDTREL",  WDT_WDTCON_WDTREL,  WDT_WDTCON_WDTREL_SHIFT,    NULL,   0},
};

static const DebugReg wdt_regs[] = {
    {"WDT",     WDT_WDT,    NULL,               0},
    {"WDTCON",  WDT_WDTCON, wdt_wdtcon_fields,  ARRAY_SIZE(wdt_wdtcon_fields)},
};

const DebugRegs c166_wdt_debug_regs = {
    .regs = wdt_regs,
    .count = ARRAY_SIZE(wdt_regs),
    .reg_size = 2,
    .addr_digits = 8,
};
