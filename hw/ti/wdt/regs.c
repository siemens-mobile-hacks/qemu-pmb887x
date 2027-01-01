#include "qemu/osdep.h"
#include "regs.h"

static const DebugRegValue wdt_wdt_cntl_timer_st_values[] = {
    {"STOP",    WDT_CNTL_TIMER_ST_STOP},
    {"START",   WDT_CNTL_TIMER_ST_START},
};

static const DebugRegValue wdt_wdt_cntl_timer_ar_values[] = {
    {"ONE_SHOT",    WDT_CNTL_TIMER_AR_ONE_SHOT},
    {"AUTORELOAD",  WDT_CNTL_TIMER_AR_AUTORELOAD},
};

static const DebugRegField wdt_cntl_timer_fields[] = {
    {"FREE",    WDT_CNTL_TIMER_FREE,    WDT_CNTL_TIMER_FREE_SHIFT,  NULL,                           0},
    {"ST",      WDT_CNTL_TIMER_ST,      WDT_CNTL_TIMER_ST_SHIFT,    wdt_wdt_cntl_timer_st_values,   ARRAY_SIZE(wdt_wdt_cntl_timer_st_values)},
    {"AR",      WDT_CNTL_TIMER_AR,      WDT_CNTL_TIMER_AR_SHIFT,    wdt_wdt_cntl_timer_ar_values,   ARRAY_SIZE(wdt_wdt_cntl_timer_ar_values)},
    {"PTV",     WDT_CNTL_TIMER_PTV,     WDT_CNTL_TIMER_PTV_SHIFT,   NULL,                           0},
};

static const DebugRegField wdt_timer_mode_fields[] = {
    {"WATCHDOG_DIS",    WDT_TIMER_MODE_WATCHDOG_DIS,    WDT_TIMER_MODE_WATCHDOG_DIS_SHIFT,  NULL,   0},
    {"WATCHDOG",        WDT_TIMER_MODE_WATCHDOG,        WDT_TIMER_MODE_WATCHDOG_SHIFT,      NULL,   0},
};

static const DebugReg wdt_regs[] = {
    {"CNTL_TIMER",  WDT_CNTL_TIMER, wdt_cntl_timer_fields,  ARRAY_SIZE(wdt_cntl_timer_fields)},
    {"LOAD_TIM",    WDT_LOAD_TIM,   NULL,                   0},
    {"READ_TIM",    WDT_READ_TIM,   NULL,                   0},
    {"TIMER_MODE",  WDT_TIMER_MODE, wdt_timer_mode_fields,  ARRAY_SIZE(wdt_timer_mode_fields)},
};

const DebugRegs ti_wdt_debug_regs = {
    .regs = wdt_regs,
    .count = ARRAY_SIZE(wdt_regs),
    .reg_size = 4,
    .addr_digits = 8,
};
