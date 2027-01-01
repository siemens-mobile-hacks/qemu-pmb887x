#include "qemu/osdep.h"
#include "regs.h"

static const DebugRegValue clkm_clkm_arm_ckctl_perdiv_values[] = {
    {"DIV1",    CLKM_ARM_CKCTL_PERDIV_DIV1},
    {"DIV2",    CLKM_ARM_CKCTL_PERDIV_DIV2},
    {"DIV4",    CLKM_ARM_CKCTL_PERDIV_DIV4},
    {"DIV8",    CLKM_ARM_CKCTL_PERDIV_DIV8},
};

static const DebugRegValue clkm_clkm_arm_ckctl_lcddiv_values[] = {
    {"DIV1",    CLKM_ARM_CKCTL_LCDDIV_DIV1},
    {"DIV2",    CLKM_ARM_CKCTL_LCDDIV_DIV2},
    {"DIV4",    CLKM_ARM_CKCTL_LCDDIV_DIV4},
    {"DIV8",    CLKM_ARM_CKCTL_LCDDIV_DIV8},
};

static const DebugRegValue clkm_clkm_arm_ckctl_armdiv_values[] = {
    {"DIV1",    CLKM_ARM_CKCTL_ARMDIV_DIV1},
    {"DIV2",    CLKM_ARM_CKCTL_ARMDIV_DIV2},
    {"DIV4",    CLKM_ARM_CKCTL_ARMDIV_DIV4},
    {"DIV8",    CLKM_ARM_CKCTL_ARMDIV_DIV8},
};

static const DebugRegValue clkm_clkm_arm_ckctl_dspdiv_values[] = {
    {"DIV1",    CLKM_ARM_CKCTL_DSPDIV_DIV1},
    {"DIV2",    CLKM_ARM_CKCTL_DSPDIV_DIV2},
    {"DIV4",    CLKM_ARM_CKCTL_DSPDIV_DIV4},
    {"DIV8",    CLKM_ARM_CKCTL_DSPDIV_DIV8},
};

static const DebugRegValue clkm_clkm_arm_ckctl_tcdiv_values[] = {
    {"DIV1",    CLKM_ARM_CKCTL_TCDIV_DIV1},
    {"DIV2",    CLKM_ARM_CKCTL_TCDIV_DIV2},
    {"DIV4",    CLKM_ARM_CKCTL_TCDIV_DIV4},
    {"DIV8",    CLKM_ARM_CKCTL_TCDIV_DIV8},
};

static const DebugRegValue clkm_clkm_arm_ckctl_arm_timxo_values[] = {
    {"CLKIN",   CLKM_ARM_CKCTL_ARM_TIMXO_CLKIN},
    {"CK_GEN1", CLKM_ARM_CKCTL_ARM_TIMXO_CK_GEN1},
};

static const DebugRegValue clkm_clkm_arm_ckctl_arm_inthck_sel_values[] = {
    {"TC_CK",   CLKM_ARM_CKCTL_ARM_INTHCK_SEL_TC_CK},
};

static const DebugRegField clkm_arm_ckctl_fields[] = {
    {"PERDIV",          CLKM_ARM_CKCTL_PERDIV,          CLKM_ARM_CKCTL_PERDIV_SHIFT,            clkm_clkm_arm_ckctl_perdiv_values,          ARRAY_SIZE(clkm_clkm_arm_ckctl_perdiv_values)},
    {"LCDDIV",          CLKM_ARM_CKCTL_LCDDIV,          CLKM_ARM_CKCTL_LCDDIV_SHIFT,            clkm_clkm_arm_ckctl_lcddiv_values,          ARRAY_SIZE(clkm_clkm_arm_ckctl_lcddiv_values)},
    {"ARMDIV",          CLKM_ARM_CKCTL_ARMDIV,          CLKM_ARM_CKCTL_ARMDIV_SHIFT,            clkm_clkm_arm_ckctl_armdiv_values,          ARRAY_SIZE(clkm_clkm_arm_ckctl_armdiv_values)},
    {"DSPDIV",          CLKM_ARM_CKCTL_DSPDIV,          CLKM_ARM_CKCTL_DSPDIV_SHIFT,            clkm_clkm_arm_ckctl_dspdiv_values,          ARRAY_SIZE(clkm_clkm_arm_ckctl_dspdiv_values)},
    {"TCDIV",           CLKM_ARM_CKCTL_TCDIV,           CLKM_ARM_CKCTL_TCDIV_SHIFT,             clkm_clkm_arm_ckctl_tcdiv_values,           ARRAY_SIZE(clkm_clkm_arm_ckctl_tcdiv_values)},
    {"DSPMMUDIV",       CLKM_ARM_CKCTL_DSPMMUDIV,       CLKM_ARM_CKCTL_DSPMMUDIV_SHIFT,         NULL,                                       0},
    {"ARM_TIMXO",       CLKM_ARM_CKCTL_ARM_TIMXO,       CLKM_ARM_CKCTL_ARM_TIMXO_SHIFT,         clkm_clkm_arm_ckctl_arm_timxo_values,       ARRAY_SIZE(clkm_clkm_arm_ckctl_arm_timxo_values)},
    {"EN_DSPCK",        CLKM_ARM_CKCTL_EN_DSPCK,        CLKM_ARM_CKCTL_EN_DSPCK_SHIFT,          NULL,                                       0},
    {"ARM_INTHCK_SEL",  CLKM_ARM_CKCTL_ARM_INTHCK_SEL,  CLKM_ARM_CKCTL_ARM_INTHCK_SEL_SHIFT,    clkm_clkm_arm_ckctl_arm_inthck_sel_values,  ARRAY_SIZE(clkm_clkm_arm_ckctl_arm_inthck_sel_values)},
};

static const DebugRegField clkm_arm_idlect1_fields[] = {
    {"IDLWDT_ARM",  CLKM_ARM_IDLECT1_IDLWDT_ARM,    CLKM_ARM_IDLECT1_IDLWDT_ARM_SHIFT,  NULL,   0},
    {"IDLXORP_ARM", CLKM_ARM_IDLECT1_IDLXORP_ARM,   CLKM_ARM_IDLECT1_IDLXORP_ARM_SHIFT, NULL,   0},
    {"IDLPER_ARM",  CLKM_ARM_IDLECT1_IDLPER_ARM,    CLKM_ARM_IDLECT1_IDLPER_ARM_SHIFT,  NULL,   0},
    {"IDLIF_ARM",   CLKM_ARM_IDLECT1_IDLIF_ARM,     CLKM_ARM_IDLECT1_IDLIF_ARM_SHIFT,   NULL,   0},
    {"IDLDPLL_ARM", CLKM_ARM_IDLECT1_IDLDPLL_ARM,   CLKM_ARM_IDLECT1_IDLDPLL_ARM_SHIFT, NULL,   0},
    {"IDLTIM_ARM",  CLKM_ARM_IDLECT1_IDLTIM_ARM,    CLKM_ARM_IDLECT1_IDLTIM_ARM_SHIFT,  NULL,   0},
    {"WKUP_MODE",   CLKM_ARM_IDLECT1_WKUP_MODE,     CLKM_ARM_IDLECT1_WKUP_MODE_SHIFT,   NULL,   0},
    {"SETARM_IDLE", CLKM_ARM_IDLECT1_SETARM_IDLE,   CLKM_ARM_IDLECT1_SETARM_IDLE_SHIFT, NULL,   0},
};

static const DebugRegField clkm_arm_idlect2_fields[] = {
    {"EN_WDTCK",    CLKM_ARM_IDLECT2_EN_WDTCK,  CLKM_ARM_IDLECT2_EN_WDTCK_SHIFT,    NULL,   0},
    {"EN_XORPCK",   CLKM_ARM_IDLECT2_EN_XORPCK, CLKM_ARM_IDLECT2_EN_XORPCK_SHIFT,   NULL,   0},
    {"EN_PERCK",    CLKM_ARM_IDLECT2_EN_PERCK,  CLKM_ARM_IDLECT2_EN_PERCK_SHIFT,    NULL,   0},
    {"EN_LCDCK",    CLKM_ARM_IDLECT2_EN_LCDCK,  CLKM_ARM_IDLECT2_EN_LCDCK_SHIFT,    NULL,   0},
    {"EN_LBCK",     CLKM_ARM_IDLECT2_EN_LBCK,   CLKM_ARM_IDLECT2_EN_LBCK_SHIFT,     NULL,   0},
    {"EN_APICK",    CLKM_ARM_IDLECT2_EN_APICK,  CLKM_ARM_IDLECT2_EN_APICK_SHIFT,    NULL,   0},
    {"EN_TIMCK",    CLKM_ARM_IDLECT2_EN_TIMCK,  CLKM_ARM_IDLECT2_EN_TIMCK_SHIFT,    NULL,   0},
    {"DMACK_REQ",   CLKM_ARM_IDLECT2_DMACK_REQ, CLKM_ARM_IDLECT2_DMACK_REQ_SHIFT,   NULL,   0},
    {"EN_GPIOCK",   CLKM_ARM_IDLECT2_EN_GPIOCK, CLKM_ARM_IDLECT2_EN_GPIOCK_SHIFT,   NULL,   0},
};

static const DebugRegField clkm_arm_ewupct_fields[] = {
    {"EXTPW",       CLKM_ARM_EWUPCT_EXTPW,      CLKM_ARM_EWUPCT_EXTPW_SHIFT,    NULL,   0},
    {"REPWR_EN",    CLKM_ARM_EWUPCT_REPWR_EN,   CLKM_ARM_EWUPCT_REPWR_EN_SHIFT, NULL,   0},
};

static const DebugRegField clkm_arm_rstct1_fields[] = {
    {"ARM_RST", CLKM_ARM_RSTCT1_ARM_RST,    CLKM_ARM_RSTCT1_ARM_RST_SHIFT,  NULL,   0},
    {"DSP_EN",  CLKM_ARM_RSTCT1_DSP_EN,     CLKM_ARM_RSTCT1_DSP_EN_SHIFT,   NULL,   0},
    {"DSP_RST", CLKM_ARM_RSTCT1_DSP_RST,    CLKM_ARM_RSTCT1_DSP_RST_SHIFT,  NULL,   0},
    {"SW_RST",  CLKM_ARM_RSTCT1_SW_RST,     CLKM_ARM_RSTCT1_SW_RST_SHIFT,   NULL,   0},
};

static const DebugRegField clkm_arm_rstct2_fields[] = {
    {"PER_EN",  CLKM_ARM_RSTCT2_PER_EN, CLKM_ARM_RSTCT2_PER_EN_SHIFT,   NULL,   0},
};

static const DebugRegValue clkm_clkm_arm_sysst_clock_select_values[] = {
    {"FULLY_SYNCHRONOUS",       CLKM_ARM_SYSST_CLOCK_SELECT_FULLY_SYNCHRONOUS},
    {"SYNCHRONOUS_SCALABLE",    CLKM_ARM_SYSST_CLOCK_SELECT_SYNCHRONOUS_SCALABLE},
};

static const DebugRegField clkm_arm_sysst_fields[] = {
    {"DSP_WDRST",       CLKM_ARM_SYSST_DSP_WDRST,       CLKM_ARM_SYSST_DSP_WDRST_SHIFT,     NULL,                                       0},
    {"GLOB_SWRST",      CLKM_ARM_SYSST_GLOB_SWRST,      CLKM_ARM_SYSST_GLOB_SWRST_SHIFT,    NULL,                                       0},
    {"ARM_WDRST",       CLKM_ARM_SYSST_ARM_WDRST,       CLKM_ARM_SYSST_ARM_WDRST_SHIFT,     NULL,                                       0},
    {"ARM_MCRST",       CLKM_ARM_SYSST_ARM_MCRST,       CLKM_ARM_SYSST_ARM_MCRST_SHIFT,     NULL,                                       0},
    {"EXT_RST",         CLKM_ARM_SYSST_EXT_RST,         CLKM_ARM_SYSST_EXT_RST_SHIFT,       NULL,                                       0},
    {"POR",             CLKM_ARM_SYSST_POR,             CLKM_ARM_SYSST_POR_SHIFT,           NULL,                                       0},
    {"IDLE_DSP",        CLKM_ARM_SYSST_IDLE_DSP,        CLKM_ARM_SYSST_IDLE_DSP_SHIFT,      NULL,                                       0},
    {"CLOCK_SELECT",    CLKM_ARM_SYSST_CLOCK_SELECT,    CLKM_ARM_SYSST_CLOCK_SELECT_SHIFT,  clkm_clkm_arm_sysst_clock_select_values,    ARRAY_SIZE(clkm_clkm_arm_sysst_clock_select_values)},
};

static const DebugReg clkm_regs[] = {
    {"ARM_CKCTL",   CLKM_ARM_CKCTL,     clkm_arm_ckctl_fields,      ARRAY_SIZE(clkm_arm_ckctl_fields)},
    {"ARM_IDLECT1", CLKM_ARM_IDLECT1,   clkm_arm_idlect1_fields,    ARRAY_SIZE(clkm_arm_idlect1_fields)},
    {"ARM_IDLECT2", CLKM_ARM_IDLECT2,   clkm_arm_idlect2_fields,    ARRAY_SIZE(clkm_arm_idlect2_fields)},
    {"ARM_EWUPCT",  CLKM_ARM_EWUPCT,    clkm_arm_ewupct_fields,     ARRAY_SIZE(clkm_arm_ewupct_fields)},
    {"ARM_RSTCT1",  CLKM_ARM_RSTCT1,    clkm_arm_rstct1_fields,     ARRAY_SIZE(clkm_arm_rstct1_fields)},
    {"ARM_RSTCT2",  CLKM_ARM_RSTCT2,    clkm_arm_rstct2_fields,     ARRAY_SIZE(clkm_arm_rstct2_fields)},
    {"ARM_SYSST",   CLKM_ARM_SYSST,     clkm_arm_sysst_fields,      ARRAY_SIZE(clkm_arm_sysst_fields)},
};

const DebugRegs ti_clkm_debug_regs = {
    .regs = clkm_regs,
    .count = ARRAY_SIZE(clkm_regs),
    .reg_size = 4,
    .addr_digits = 8,
};
