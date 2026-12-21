#include "qemu/osdep.h"
#include "regs.h"

static const DebugRegField cgu_osc_fields[] = {
    {"PLL_POWER_UP",    CGU_OSC_PLL_POWER_UP,       CGU_OSC_PLL_POWER_UP_SHIFT,     NULL,   0},
    {"PHASE1_POWER_UP", CGU_OSC_PHASE1_POWER_UP,    CGU_OSC_PHASE1_POWER_UP_SHIFT,  NULL,   0},
    {"PHASE2_POWER_UP", CGU_OSC_PHASE2_POWER_UP,    CGU_OSC_PHASE2_POWER_UP_SHIFT,  NULL,   0},
    {"PHASE3_POWER_UP", CGU_OSC_PHASE3_POWER_UP,    CGU_OSC_PHASE3_POWER_UP_SHIFT,  NULL,   0},
    {"PHASE4_POWER_UP", CGU_OSC_PHASE4_POWER_UP,    CGU_OSC_PHASE4_POWER_UP_SHIFT,  NULL,   0},
    {"PLL_BYPASS_N",    CGU_OSC_PLL_BYPASS_N,       CGU_OSC_PLL_BYPASS_N_SHIFT,     NULL,   0},
    {"PHASE1_BYPASS_N", CGU_OSC_PHASE1_BYPASS_N,    CGU_OSC_PHASE1_BYPASS_N_SHIFT,  NULL,   0},
    {"PHASE2_BYPASS_N", CGU_OSC_PHASE2_BYPASS_N,    CGU_OSC_PHASE2_BYPASS_N_SHIFT,  NULL,   0},
    {"PHASE3_BYPASS_N", CGU_OSC_PHASE3_BYPASS_N,    CGU_OSC_PHASE3_BYPASS_N_SHIFT,  NULL,   0},
    {"PHASE4_BYPASS_N", CGU_OSC_PHASE4_BYPASS_N,    CGU_OSC_PHASE4_BYPASS_N_SHIFT,  NULL,   0},
    {"NDIV",            CGU_OSC_NDIV,               CGU_OSC_NDIV_SHIFT,             NULL,   0},
    {"MDIV",            CGU_OSC_MDIV,               CGU_OSC_MDIV_SHIFT,             NULL,   0},
};

static const DebugRegField cgu_con0_fields[] = {
    {"PHASE1_CONFIG",   CGU_CON0_PHASE1_CONFIG, CGU_CON0_PHASE1_CONFIG_SHIFT,   NULL,   0},
    {"PHASE1_K2",       CGU_CON0_PHASE1_K2,     CGU_CON0_PHASE1_K2_SHIFT,       NULL,   0},
    {"PHASE1_K1",       CGU_CON0_PHASE1_K1,     CGU_CON0_PHASE1_K1_SHIFT,       NULL,   0},
    {"PHASE2_CONFIG",   CGU_CON0_PHASE2_CONFIG, CGU_CON0_PHASE2_CONFIG_SHIFT,   NULL,   0},
    {"PHASE2_K2",       CGU_CON0_PHASE2_K2,     CGU_CON0_PHASE2_K2_SHIFT,       NULL,   0},
    {"PHASE2_K1",       CGU_CON0_PHASE2_K1,     CGU_CON0_PHASE2_K1_SHIFT,       NULL,   0},
    {"PHASE3_CONFIG",   CGU_CON0_PHASE3_CONFIG, CGU_CON0_PHASE3_CONFIG_SHIFT,   NULL,   0},
    {"PHASE3_K2",       CGU_CON0_PHASE3_K2,     CGU_CON0_PHASE3_K2_SHIFT,       NULL,   0},
    {"PHASE3_K1",       CGU_CON0_PHASE3_K1,     CGU_CON0_PHASE3_K1_SHIFT,       NULL,   0},
    {"PHASE4_CONFIG",   CGU_CON0_PHASE4_CONFIG, CGU_CON0_PHASE4_CONFIG_SHIFT,   NULL,   0},
    {"PHASE4_K2",       CGU_CON0_PHASE4_K2,     CGU_CON0_PHASE4_K2_SHIFT,       NULL,   0},
    {"PHASE4_K1",       CGU_CON0_PHASE4_K1,     CGU_CON0_PHASE4_K1_SHIFT,       NULL,   0},
};

static const DebugRegValue cgu_cgu_con1_fpi1_clksel_values[] = {
    {"OSC",         CGU_CON1_FPI1_CLKSEL_OSC},
    {"CLK32K",      CGU_CON1_FPI1_CLKSEL_CLK32K},
    {"PLL_DIV_2",   CGU_CON1_FPI1_CLKSEL_PLL_DIV_2},
    {"DISABLE",     CGU_CON1_FPI1_CLKSEL_DISABLE},
};

static const DebugRegValue cgu_cgu_con1_fpi1_clkdiv_values[] = {
    {"DIV1",    CGU_CON1_FPI1_CLKDIV_DIV1},
    {"DIV2",    CGU_CON1_FPI1_CLKDIV_DIV2},
    {"DIV4",    CGU_CON1_FPI1_CLKDIV_DIV4},
    {"DIV8",    CGU_CON1_FPI1_CLKDIV_DIV8},
};

static const DebugRegValue cgu_cgu_con1_fsys_clksel_values[] = {
    {"BYPASS",  CGU_CON1_FSYS_CLKSEL_BYPASS},
    {"PLL",     CGU_CON1_FSYS_CLKSEL_PLL},
    {"DISABLE", CGU_CON1_FSYS_CLKSEL_DISABLE},
};

static const DebugRegValue cgu_cgu_con1_ahb_clksel_values[] = {
    {"BYPASS",  CGU_CON1_AHB_CLKSEL_BYPASS},
    {"DISABLE", CGU_CON1_AHB_CLKSEL_DISABLE},
    {"PLL",     CGU_CON1_AHB_CLKSEL_PLL},
    {"PHASE1",  CGU_CON1_AHB_CLKSEL_PHASE1},
    {"PHASE2",  CGU_CON1_AHB_CLKSEL_PHASE2},
    {"PHASE3",  CGU_CON1_AHB_CLKSEL_PHASE3},
    {"PHASE4",  CGU_CON1_AHB_CLKSEL_PHASE4},
};

static const DebugRegValue cgu_cgu_con1_fpi2_clksel_values[] = {
    {"OSC", CGU_CON1_FPI2_CLKSEL_OSC},
    {"PLL", CGU_CON1_FPI2_CLKSEL_PLL},
};

static const DebugRegValue cgu_cgu_con1_fpi2_clkdiv_values[] = {
    {"DIV1",    CGU_CON1_FPI2_CLKDIV_DIV1},
    {"DIV2",    CGU_CON1_FPI2_CLKDIV_DIV2},
    {"DIV4",    CGU_CON1_FPI2_CLKDIV_DIV4},
    {"DIV8",    CGU_CON1_FPI2_CLKDIV_DIV8},
};

static const DebugRegField cgu_con1_fields[] = {
    {"FPI1_CLKSEL",         CGU_CON1_FPI1_CLKSEL,       CGU_CON1_FPI1_CLKSEL_SHIFT,         cgu_cgu_con1_fpi1_clksel_values,    ARRAY_SIZE(cgu_cgu_con1_fpi1_clksel_values)},
    {"FPI1_CLKDIV",         CGU_CON1_FPI1_CLKDIV,       CGU_CON1_FPI1_CLKDIV_SHIFT,         cgu_cgu_con1_fpi1_clkdiv_values,    ARRAY_SIZE(cgu_cgu_con1_fpi1_clkdiv_values)},
    {"FSYS_CLKSEL",         CGU_CON1_FSYS_CLKSEL,       CGU_CON1_FSYS_CLKSEL_SHIFT,         cgu_cgu_con1_fsys_clksel_values,    ARRAY_SIZE(cgu_cgu_con1_fsys_clksel_values)},
    {"AHB_CLKSEL",          CGU_CON1_AHB_CLKSEL,        CGU_CON1_AHB_CLKSEL_SHIFT,          cgu_cgu_con1_ahb_clksel_values,     ARRAY_SIZE(cgu_cgu_con1_ahb_clksel_values)},
    {"FPI2_OSC_DISABLE",    CGU_CON1_FPI2_OSC_DISABLE,  CGU_CON1_FPI2_OSC_DISABLE_SHIFT,    NULL,                               0},
    {"FPI2_CLKSEL",         CGU_CON1_FPI2_CLKSEL,       CGU_CON1_FPI2_CLKSEL_SHIFT,         cgu_cgu_con1_fpi2_clksel_values,    ARRAY_SIZE(cgu_cgu_con1_fpi2_clksel_values)},
    {"FPI2_CLKDIV",         CGU_CON1_FPI2_CLKDIV,       CGU_CON1_FPI2_CLKDIV_SHIFT,         cgu_cgu_con1_fpi2_clkdiv_values,    ARRAY_SIZE(cgu_cgu_con1_fpi2_clkdiv_values)},
};

static const DebugRegValue cgu_cgu_con2_dsp_clksel_values[] = {
    {"OSC",     CGU_CON2_DSP_CLKSEL_OSC},
    {"PLL",     CGU_CON2_DSP_CLKSEL_PLL},
    {"PHASE1",  CGU_CON2_DSP_CLKSEL_PHASE1},
    {"DISABLE", CGU_CON2_DSP_CLKSEL_DISABLE},
};

static const DebugRegValue cgu_cgu_con2_ebu_clksel_values[] = {
    {"OSC",     CGU_CON2_EBU_CLKSEL_OSC},
    {"DISABLE", CGU_CON2_EBU_CLKSEL_DISABLE},
    {"PLL",     CGU_CON2_EBU_CLKSEL_PLL},
    {"PHASE1",  CGU_CON2_EBU_CLKSEL_PHASE1},
    {"PHASE2",  CGU_CON2_EBU_CLKSEL_PHASE2},
    {"PHASE3",  CGU_CON2_EBU_CLKSEL_PHASE3},
    {"PHASE4",  CGU_CON2_EBU_CLKSEL_PHASE4},
    {"AHB",     CGU_CON2_EBU_CLKSEL_AHB},
};

static const DebugRegValue cgu_cgu_con2_clk48m_clksel_values[] = {
    {"OSC",     CGU_CON2_CLK48M_CLKSEL_OSC},
    {"PHASE4",  CGU_CON2_CLK48M_CLKSEL_PHASE4},
    {"DISABLE", CGU_CON2_CLK48M_CLKSEL_DISABLE},
};

static const DebugRegValue cgu_cgu_con2_clkout0_clkdiv_values[] = {
    {"DIV1",    CGU_CON2_CLKOUT0_CLKDIV_DIV1},
    {"DIV2",    CGU_CON2_CLKOUT0_CLKDIV_DIV2},
    {"DIV4",    CGU_CON2_CLKOUT0_CLKDIV_DIV4},
    {"DIV8",    CGU_CON2_CLKOUT0_CLKDIV_DIV8},
};

static const DebugRegValue cgu_cgu_con2_clkout1_clkdiv_values[] = {
    {"DIV1",    CGU_CON2_CLKOUT1_CLKDIV_DIV1},
    {"DIV2",    CGU_CON2_CLKOUT1_CLKDIV_DIV2},
    {"DIV4",    CGU_CON2_CLKOUT1_CLKDIV_DIV4},
    {"DIV8",    CGU_CON2_CLKOUT1_CLKDIV_DIV8},
};

static const DebugRegValue cgu_cgu_con2_ms_clksel_values[] = {
    {"CLK_IN",      CGU_CON2_MS_CLKSEL_CLK_IN},
    {"DISABLE_01",  CGU_CON2_MS_CLKSEL_DISABLE_01},
    {"PLL",         CGU_CON2_MS_CLKSEL_PLL},
    {"DISABLE_11",  CGU_CON2_MS_CLKSEL_DISABLE_11},
};

static const DebugRegField cgu_con2_fields[] = {
    {"DSP_CLKSEL",      CGU_CON2_DSP_CLKSEL,        CGU_CON2_DSP_CLKSEL_SHIFT,      cgu_cgu_con2_dsp_clksel_values,     ARRAY_SIZE(cgu_cgu_con2_dsp_clksel_values)},
    {"EBU_CLKSEL",      CGU_CON2_EBU_CLKSEL,        CGU_CON2_EBU_CLKSEL_SHIFT,      cgu_cgu_con2_ebu_clksel_values,     ARRAY_SIZE(cgu_cgu_con2_ebu_clksel_values)},
    {"CPU_DIV",         CGU_CON2_CPU_DIV,           CGU_CON2_CPU_DIV_SHIFT,         NULL,                               0},
    {"CPU_DIV_EN",      CGU_CON2_CPU_DIV_EN,        CGU_CON2_CPU_DIV_EN_SHIFT,      NULL,                               0},
    {"AFC32K_EN",       CGU_CON2_AFC32K_EN,         CGU_CON2_AFC32K_EN_SHIFT,       NULL,                               0},
    {"CLK48M_CLKSEL",   CGU_CON2_CLK48M_CLKSEL,     CGU_CON2_CLK48M_CLKSEL_SHIFT,   cgu_cgu_con2_clk48m_clksel_values,  ARRAY_SIZE(cgu_cgu_con2_clk48m_clksel_values)},
    {"CLKOUT0_EN",      CGU_CON2_CLKOUT0_EN,        CGU_CON2_CLKOUT0_EN_SHIFT,      NULL,                               0},
    {"CLKOUT0_CLKDIV",  CGU_CON2_CLKOUT0_CLKDIV,    CGU_CON2_CLKOUT0_CLKDIV_SHIFT,  cgu_cgu_con2_clkout0_clkdiv_values, ARRAY_SIZE(cgu_cgu_con2_clkout0_clkdiv_values)},
    {"CLKOUT1_EN",      CGU_CON2_CLKOUT1_EN,        CGU_CON2_CLKOUT1_EN_SHIFT,      NULL,                               0},
    {"CLKOUT1_CLKDIV",  CGU_CON2_CLKOUT1_CLKDIV,    CGU_CON2_CLKOUT1_CLKDIV_SHIFT,  cgu_cgu_con2_clkout1_clkdiv_values, ARRAY_SIZE(cgu_cgu_con2_clkout1_clkdiv_values)},
    {"CLK32K_EN",       CGU_CON2_CLK32K_EN,         CGU_CON2_CLK32K_EN_SHIFT,       NULL,                               0},
    {"MS_CLKSEL",       CGU_CON2_MS_CLKSEL,         CGU_CON2_MS_CLKSEL_SHIFT,       cgu_cgu_con2_ms_clksel_values,      ARRAY_SIZE(cgu_cgu_con2_ms_clksel_values)},
};

static const DebugRegField cgu_stat_fields[] = {
    {"DSP_CLK", CGU_STAT_DSP_CLK,   CGU_STAT_DSP_CLK_SHIFT, NULL,   0},
    {"LOCK",    CGU_STAT_LOCK,      CGU_STAT_LOCK_SHIFT,    NULL,   0},
};

static const DebugRegValue cgu_cgu_con3_ahb_per_clksel_values[] = {
    {"OSC",         CGU_CON3_AHB_PER_CLKSEL_OSC},
    {"CLK32K",      CGU_CON3_AHB_PER_CLKSEL_CLK32K},
    {"PLL_DIV_2",   CGU_CON3_AHB_PER_CLKSEL_PLL_DIV_2},
    {"DISABLE",     CGU_CON3_AHB_PER_CLKSEL_DISABLE},
};

static const DebugRegValue cgu_cgu_con3_ahb_per_clkdiv_values[] = {
    {"DIV1",    CGU_CON3_AHB_PER_CLKDIV_DIV1},
    {"DIV2",    CGU_CON3_AHB_PER_CLKDIV_DIV2},
    {"DIV4",    CGU_CON3_AHB_PER_CLKDIV_DIV4},
    {"DIV8",    CGU_CON3_AHB_PER_CLKDIV_DIV8},
};

static const DebugRegValue cgu_cgu_con3_mmci_clksel_values[] = {
    {"OSC",     CGU_CON3_MMCI_CLKSEL_OSC},
    {"CLK32K",  CGU_CON3_MMCI_CLKSEL_CLK32K},
    {"PHASE4",  CGU_CON3_MMCI_CLKSEL_PHASE4},
    {"DISABLE", CGU_CON3_MMCI_CLKSEL_DISABLE},
};

static const DebugRegValue cgu_cgu_con3_mmci_clkdiv_values[] = {
    {"DIV1",    CGU_CON3_MMCI_CLKDIV_DIV1},
    {"DIV2",    CGU_CON3_MMCI_CLKDIV_DIV2},
    {"DIV4",    CGU_CON3_MMCI_CLKDIV_DIV4},
    {"DIV8",    CGU_CON3_MMCI_CLKDIV_DIV8},
};

static const DebugRegValue cgu_cgu_con3_clkout2_clkdiv_values[] = {
    {"DIV1",    CGU_CON3_CLKOUT2_CLKDIV_DIV1},
    {"DIV2",    CGU_CON3_CLKOUT2_CLKDIV_DIV2},
    {"DIV4",    CGU_CON3_CLKOUT2_CLKDIV_DIV4},
    {"DIV8",    CGU_CON3_CLKOUT2_CLKDIV_DIV8},
};

static const DebugRegValue cgu_cgu_con3_clk48m_clkdiv_values[] = {
    {"DIV1",    CGU_CON3_CLK48M_CLKDIV_DIV1},
    {"DIV2",    CGU_CON3_CLK48M_CLKDIV_DIV2},
    {"DIV4",    CGU_CON3_CLK48M_CLKDIV_DIV4},
    {"DIV8",    CGU_CON3_CLK48M_CLKDIV_DIV8},
};

static const DebugRegField cgu_con3_fields[] = {
    {"AHB_PER_CLKSEL",  CGU_CON3_AHB_PER_CLKSEL,    CGU_CON3_AHB_PER_CLKSEL_SHIFT,  cgu_cgu_con3_ahb_per_clksel_values, ARRAY_SIZE(cgu_cgu_con3_ahb_per_clksel_values)},
    {"AHB_PER_CLKDIV",  CGU_CON3_AHB_PER_CLKDIV,    CGU_CON3_AHB_PER_CLKDIV_SHIFT,  cgu_cgu_con3_ahb_per_clkdiv_values, ARRAY_SIZE(cgu_cgu_con3_ahb_per_clkdiv_values)},
    {"MMCI_CLKSEL",     CGU_CON3_MMCI_CLKSEL,       CGU_CON3_MMCI_CLKSEL_SHIFT,     cgu_cgu_con3_mmci_clksel_values,    ARRAY_SIZE(cgu_cgu_con3_mmci_clksel_values)},
    {"MMCI_CLKDIV",     CGU_CON3_MMCI_CLKDIV,       CGU_CON3_MMCI_CLKDIV_SHIFT,     cgu_cgu_con3_mmci_clkdiv_values,    ARRAY_SIZE(cgu_cgu_con3_mmci_clkdiv_values)},
    {"CLKOUT2_EN",      CGU_CON3_CLKOUT2_EN,        CGU_CON3_CLKOUT2_EN_SHIFT,      NULL,                               0},
    {"CLKOUT2_CLKDIV",  CGU_CON3_CLKOUT2_CLKDIV,    CGU_CON3_CLKOUT2_CLKDIV_SHIFT,  cgu_cgu_con3_clkout2_clkdiv_values, ARRAY_SIZE(cgu_cgu_con3_clkout2_clkdiv_values)},
    {"CLK48M_CLKDIV",   CGU_CON3_CLK48M_CLKDIV,     CGU_CON3_CLK48M_CLKDIV_SHIFT,   cgu_cgu_con3_clk48m_clkdiv_values,  ARRAY_SIZE(cgu_cgu_con3_clk48m_clkdiv_values)},
    {"DMA_CLK_DISABLE", CGU_CON3_DMA_CLK_DISABLE,   CGU_CON3_DMA_CLK_DISABLE_SHIFT, NULL,                               0},
};

static const DebugRegField cgu_src_fields[] = {
    {"SRPN",    MOD_SRC_SRPN,   MOD_SRC_SRPN_SHIFT, NULL,   0},
    {"TOS",     MOD_SRC_TOS,    MOD_SRC_TOS_SHIFT,  NULL,   0},
    {"SRE",     MOD_SRC_SRE,    MOD_SRC_SRE_SHIFT,  NULL,   0},
    {"SRR",     MOD_SRC_SRR,    MOD_SRC_SRR_SHIFT,  NULL,   0},
    {"CLRR",    MOD_SRC_CLRR,   MOD_SRC_CLRR_SHIFT, NULL,   0},
    {"SETR",    MOD_SRC_SETR,   MOD_SRC_SETR_SHIFT, NULL,   0},
};

static const DebugReg cgu_regs[] = {
    {"OSC",     CGU_OSC,    cgu_osc_fields,     ARRAY_SIZE(cgu_osc_fields)},
    {"CON0",    CGU_CON0,   cgu_con0_fields,    ARRAY_SIZE(cgu_con0_fields)},
    {"CON1",    CGU_CON1,   cgu_con1_fields,    ARRAY_SIZE(cgu_con1_fields)},
    {"CON2",    CGU_CON2,   cgu_con2_fields,    ARRAY_SIZE(cgu_con2_fields)},
    {"STAT",    CGU_STAT,   cgu_stat_fields,    ARRAY_SIZE(cgu_stat_fields)},
    {"CON3",    CGU_CON3,   cgu_con3_fields,    ARRAY_SIZE(cgu_con3_fields)},
    {"SRC",     CGU_SRC,    cgu_src_fields,     ARRAY_SIZE(cgu_src_fields)},
};

const DebugRegs ifx_cgu_debug_regs = {
    .regs = cgu_regs,
    .count = ARRAY_SIZE(cgu_regs),
    .reg_size = 4,
    .addr_digits = 8,
};
