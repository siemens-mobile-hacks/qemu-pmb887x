#include "qemu/osdep.h"
#include "regs.h"

static const DebugRegField timer32k_tvr_fields[] = {
    {"TICK_VALUE_REG",  TIMER32K_TVR_TICK_VALUE_REG,    TIMER32K_TVR_TICK_VALUE_REG_SHIFT,  NULL,   0},
};

static const DebugRegField timer32k_tcr_fields[] = {
    {"TICK_COUNTER_REG",    TIMER32K_TCR_TICK_COUNTER_REG,  TIMER32K_TCR_TICK_COUNTER_REG_SHIFT,    NULL,   0},
};

static const DebugRegValue timer32k_timer32k_cr_tss_values[] = {
    {"STOP",    TIMER32K_CR_TSS_STOP},
    {"START",   TIMER32K_CR_TSS_START},
};

static const DebugRegValue timer32k_timer32k_cr_arl_values[] = {
    {"ONE_SHOT",    TIMER32K_CR_ARL_ONE_SHOT},
    {"AUTORELOAD",  TIMER32K_CR_ARL_AUTORELOAD},
};

static const DebugRegField timer32k_cr_fields[] = {
    {"TSS",     TIMER32K_CR_TSS,    TIMER32K_CR_TSS_SHIFT,      timer32k_timer32k_cr_tss_values,    ARRAY_SIZE(timer32k_timer32k_cr_tss_values)},
    {"TRB",     TIMER32K_CR_TRB,    TIMER32K_CR_TRB_SHIFT,      NULL,                               0},
    {"IT_ENA",  TIMER32K_CR_IT_ENA, TIMER32K_CR_IT_ENA_SHIFT,   NULL,                               0},
    {"ARL",     TIMER32K_CR_ARL,    TIMER32K_CR_ARL_SHIFT,      timer32k_timer32k_cr_arl_values,    ARRAY_SIZE(timer32k_timer32k_cr_arl_values)},
};

static const DebugReg timer32k_regs[] = {
    {"TVR", TIMER32K_TVR,   timer32k_tvr_fields,    ARRAY_SIZE(timer32k_tvr_fields)},
    {"TCR", TIMER32K_TCR,   timer32k_tcr_fields,    ARRAY_SIZE(timer32k_tcr_fields)},
    {"CR",  TIMER32K_CR,    timer32k_cr_fields,     ARRAY_SIZE(timer32k_cr_fields)},
};

const DebugRegs ti_timer32k_debug_regs = {
    .regs = timer32k_regs,
    .count = ARRAY_SIZE(timer32k_regs),
    .reg_size = 4,
    .addr_digits = 8,
};
