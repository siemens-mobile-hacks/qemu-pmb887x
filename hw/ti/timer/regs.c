#include "qemu/osdep.h"
#include "regs.h"

static const DebugRegValue timer_timer_cntl_timer_st_values[] = {
    {"STOP",    TIMER_CNTL_TIMER_ST_STOP},
    {"START",   TIMER_CNTL_TIMER_ST_START},
};

static const DebugRegValue timer_timer_cntl_timer_ar_values[] = {
    {"ONE_SHOT",    TIMER_CNTL_TIMER_AR_ONE_SHOT},
    {"AUTORELOAD",  TIMER_CNTL_TIMER_AR_AUTORELOAD},
};

static const DebugRegValue timer_timer_cntl_timer_ptv_values[] = {
    {"DIV2",    TIMER_CNTL_TIMER_PTV_DIV2},
    {"DIV4",    TIMER_CNTL_TIMER_PTV_DIV4},
    {"DIV8",    TIMER_CNTL_TIMER_PTV_DIV8},
    {"DIV16",   TIMER_CNTL_TIMER_PTV_DIV16},
    {"DIV32",   TIMER_CNTL_TIMER_PTV_DIV32},
    {"DIV64",   TIMER_CNTL_TIMER_PTV_DIV64},
    {"DIV128",  TIMER_CNTL_TIMER_PTV_DIV128},
    {"DIV256",  TIMER_CNTL_TIMER_PTV_DIV256},
};

static const DebugRegField timer_cntl_timer_fields[] = {
    {"ST",              TIMER_CNTL_TIMER_ST,            TIMER_CNTL_TIMER_ST_SHIFT,              timer_timer_cntl_timer_st_values,   ARRAY_SIZE(timer_timer_cntl_timer_st_values)},
    {"AR",              TIMER_CNTL_TIMER_AR,            TIMER_CNTL_TIMER_AR_SHIFT,              timer_timer_cntl_timer_ar_values,   ARRAY_SIZE(timer_timer_cntl_timer_ar_values)},
    {"PTV",             TIMER_CNTL_TIMER_PTV,           TIMER_CNTL_TIMER_PTV_SHIFT,             timer_timer_cntl_timer_ptv_values,  ARRAY_SIZE(timer_timer_cntl_timer_ptv_values)},
    {"CLOCK_ENABLE",    TIMER_CNTL_TIMER_CLOCK_ENABLE,  TIMER_CNTL_TIMER_CLOCK_ENABLE_SHIFT,    NULL,                               0},
    {"FREE",            TIMER_CNTL_TIMER_FREE,          TIMER_CNTL_TIMER_FREE_SHIFT,            NULL,                               0},
};

static const DebugReg timer_regs[] = {
    {"CNTL_TIMER",  TIMER_CNTL_TIMER,   timer_cntl_timer_fields,    ARRAY_SIZE(timer_cntl_timer_fields)},
    {"LOAD_TIM",    TIMER_LOAD_TIM,     NULL,                       0},
    {"READ_TIM",    TIMER_READ_TIM,     NULL,                       0},
};

const DebugRegs ti_timer_debug_regs = {
    .regs = timer_regs,
    .count = ARRAY_SIZE(timer_regs),
    .reg_size = 4,
    .addr_digits = 8,
};
