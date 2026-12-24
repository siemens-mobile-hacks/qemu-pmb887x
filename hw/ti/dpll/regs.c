#include "qemu/osdep.h"
#include "regs.h"

static const DebugRegValue dpll_dpll_ctl_reg_bypass_div_values[] = {
    {"DIV1",    DPLL_CTL_REG_BYPASS_DIV_DIV1},
    {"DIV2",    DPLL_CTL_REG_BYPASS_DIV_DIV2},
    {"DIV4",    DPLL_CTL_REG_BYPASS_DIV_DIV4},
};

static const DebugRegValue dpll_dpll_ctl_reg_pll_div_values[] = {
    {"DIV1",    DPLL_CTL_REG_PLL_DIV_DIV1},
    {"DIV2",    DPLL_CTL_REG_PLL_DIV_DIV2},
    {"DIV3",    DPLL_CTL_REG_PLL_DIV_DIV3},
    {"DIV4",    DPLL_CTL_REG_PLL_DIV_DIV4},
};

static const DebugRegField dpll_ctl_reg_fields[] = {
    {"LOCK",        DPLL_CTL_REG_LOCK,          DPLL_CTL_REG_LOCK_SHIFT,        NULL,                                   0},
    {"BREAKLN",     DPLL_CTL_REG_BREAKLN,       DPLL_CTL_REG_BREAKLN_SHIFT,     NULL,                                   0},
    {"BYPASS_DIV",  DPLL_CTL_REG_BYPASS_DIV,    DPLL_CTL_REG_BYPASS_DIV_SHIFT,  dpll_dpll_ctl_reg_bypass_div_values,    ARRAY_SIZE(dpll_dpll_ctl_reg_bypass_div_values)},
    {"PLL_ENABLE",  DPLL_CTL_REG_PLL_ENABLE,    DPLL_CTL_REG_PLL_ENABLE_SHIFT,  NULL,                                   0},
    {"PLL_DIV",     DPLL_CTL_REG_PLL_DIV,       DPLL_CTL_REG_PLL_DIV_SHIFT,     dpll_dpll_ctl_reg_pll_div_values,       ARRAY_SIZE(dpll_dpll_ctl_reg_pll_div_values)},
    {"PLL_MULT",    DPLL_CTL_REG_PLL_MULT,      DPLL_CTL_REG_PLL_MULT_SHIFT,    NULL,                                   0},
    {"IOB",         DPLL_CTL_REG_IOB,           DPLL_CTL_REG_IOB_SHIFT,         NULL,                                   0},
};

static const DebugReg dpll_regs[] = {
    {"CTL_REG", DPLL_CTL_REG,   dpll_ctl_reg_fields,    ARRAY_SIZE(dpll_ctl_reg_fields)},
};

const DebugRegs ti_dpll_debug_regs = {
    .regs = dpll_regs,
    .count = ARRAY_SIZE(dpll_regs),
    .reg_size = 4,
    .addr_digits = 8,
};
