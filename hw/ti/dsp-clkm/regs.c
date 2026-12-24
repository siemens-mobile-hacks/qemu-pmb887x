#include "qemu/osdep.h"
#include "regs.h"

static const DebugRegValue dsp_clkm_dsp_clkm_dsp_ckctl_gpiodiv_values[] = {
    {"DIV1",    DSP_CLKM_DSP_CKCTL_GPIODIV_DIV1},
    {"DIV2",    DSP_CLKM_DSP_CKCTL_GPIODIV_DIV2},
    {"DIV4",    DSP_CLKM_DSP_CKCTL_GPIODIV_DIV4},
    {"DIV8",    DSP_CLKM_DSP_CKCTL_GPIODIV_DIV8},
};

static const DebugRegValue dsp_clkm_dsp_clkm_dsp_ckctl_gpioxo_values[] = {
    {"CLKIN",   DSP_CLKM_DSP_CKCTL_GPIOXO_CLKIN},
    {"CK_GEN2", DSP_CLKM_DSP_CKCTL_GPIOXO_CK_GEN2},
};

static const DebugRegValue dsp_clkm_dsp_clkm_dsp_ckctl_timxo_values[] = {
    {"CLKIN",           DSP_CLKM_DSP_CKCTL_TIMXO_CLKIN},
    {"CK_GEN2_DIV2",    DSP_CLKM_DSP_CKCTL_TIMXO_CK_GEN2_DIV2},
};

static const DebugRegField dsp_clkm_dsp_ckctl_fields[] = {
    {"GPIODIV", DSP_CLKM_DSP_CKCTL_GPIODIV, DSP_CLKM_DSP_CKCTL_GPIODIV_SHIFT,   dsp_clkm_dsp_clkm_dsp_ckctl_gpiodiv_values, ARRAY_SIZE(dsp_clkm_dsp_clkm_dsp_ckctl_gpiodiv_values)},
    {"GPIOXO",  DSP_CLKM_DSP_CKCTL_GPIOXO,  DSP_CLKM_DSP_CKCTL_GPIOXO_SHIFT,    dsp_clkm_dsp_clkm_dsp_ckctl_gpioxo_values,  ARRAY_SIZE(dsp_clkm_dsp_clkm_dsp_ckctl_gpioxo_values)},
    {"TIMXO",   DSP_CLKM_DSP_CKCTL_TIMXO,   DSP_CLKM_DSP_CKCTL_TIMXO_SHIFT,     dsp_clkm_dsp_clkm_dsp_ckctl_timxo_values,   ARRAY_SIZE(dsp_clkm_dsp_clkm_dsp_ckctl_timxo_values)},
};

static const DebugRegField dsp_clkm_dsp_idlect1_fields[] = {
    {"IDLWDT_DSP",  DSP_CLKM_DSP_IDLECT1_IDLWDT_DSP,    DSP_CLKM_DSP_IDLECT1_IDLWDT_DSP_SHIFT,  NULL,   0},
    {"IDLXORP_DSP", DSP_CLKM_DSP_IDLECT1_IDLXORP_DSP,   DSP_CLKM_DSP_IDLECT1_IDLXORP_DSP_SHIFT, NULL,   0},
    {"IDLTIM_DSP",  DSP_CLKM_DSP_IDLECT1_IDLTIM_DSP,    DSP_CLKM_DSP_IDLECT1_IDLTIM_DSP_SHIFT,  NULL,   0},
};

static const DebugRegField dsp_clkm_dsp_idlect2_fields[] = {
    {"EN_WDTCK",    DSP_CLKM_DSP_IDLECT2_EN_WDTCK,  DSP_CLKM_DSP_IDLECT2_EN_WDTCK_SHIFT,    NULL,   0},
    {"EN_XORPCK",   DSP_CLKM_DSP_IDLECT2_EN_XORPCK, DSP_CLKM_DSP_IDLECT2_EN_XORPCK_SHIFT,   NULL,   0},
    {"EN_GPIOCK",   DSP_CLKM_DSP_IDLECT2_EN_GPIOCK, DSP_CLKM_DSP_IDLECT2_EN_GPIOCK_SHIFT,   NULL,   0},
    {"EN_TIMCK",    DSP_CLKM_DSP_IDLECT2_EN_TIMCK,  DSP_CLKM_DSP_IDLECT2_EN_TIMCK_SHIFT,    NULL,   0},
};

static const DebugRegField dsp_clkm_dsp_rstct2_fields[] = {
    {"PER_EN",  DSP_CLKM_DSP_RSTCT2_PER_EN, DSP_CLKM_DSP_RSTCT2_PER_EN_SHIFT,   NULL,   0},
};

static const DebugRegValue dsp_clkm_dsp_clkm_dsp_sysst_clock_select_values[] = {
    {"FULLY_SYNCHRONOUS",       DSP_CLKM_DSP_SYSST_CLOCK_SELECT_FULLY_SYNCHRONOUS},
    {"SYNCHRONOUS_SCALABLE",    DSP_CLKM_DSP_SYSST_CLOCK_SELECT_SYNCHRONOUS_SCALABLE},
};

static const DebugRegField dsp_clkm_dsp_sysst_fields[] = {
    {"DSP_WDRST",       DSP_CLKM_DSP_SYSST_DSP_WDRST,       DSP_CLKM_DSP_SYSST_DSP_WDRST_SHIFT,     NULL,                                               0},
    {"GLOB_SWRST",      DSP_CLKM_DSP_SYSST_GLOB_SWRST,      DSP_CLKM_DSP_SYSST_GLOB_SWRST_SHIFT,    NULL,                                               0},
    {"ARM_WDRST",       DSP_CLKM_DSP_SYSST_ARM_WDRST,       DSP_CLKM_DSP_SYSST_ARM_WDRST_SHIFT,     NULL,                                               0},
    {"DSP_ARM_RST",     DSP_CLKM_DSP_SYSST_DSP_ARM_RST,     DSP_CLKM_DSP_SYSST_DSP_ARM_RST_SHIFT,   NULL,                                               0},
    {"EXT_RST",         DSP_CLKM_DSP_SYSST_EXT_RST,         DSP_CLKM_DSP_SYSST_EXT_RST_SHIFT,       NULL,                                               0},
    {"POR",             DSP_CLKM_DSP_SYSST_POR,             DSP_CLKM_DSP_SYSST_POR_SHIFT,           NULL,                                               0},
    {"IDLE_ARM",        DSP_CLKM_DSP_SYSST_IDLE_ARM,        DSP_CLKM_DSP_SYSST_IDLE_ARM_SHIFT,      NULL,                                               0},
    {"CLOCK_SELECT",    DSP_CLKM_DSP_SYSST_CLOCK_SELECT,    DSP_CLKM_DSP_SYSST_CLOCK_SELECT_SHIFT,  dsp_clkm_dsp_clkm_dsp_sysst_clock_select_values,    ARRAY_SIZE(dsp_clkm_dsp_clkm_dsp_sysst_clock_select_values)},
};

static const DebugReg dsp_clkm_regs[] = {
    {"DSP_CKCTL",   DSP_CLKM_DSP_CKCTL,     dsp_clkm_dsp_ckctl_fields,      ARRAY_SIZE(dsp_clkm_dsp_ckctl_fields)},
    {"DSP_IDLECT1", DSP_CLKM_DSP_IDLECT1,   dsp_clkm_dsp_idlect1_fields,    ARRAY_SIZE(dsp_clkm_dsp_idlect1_fields)},
    {"DSP_IDLECT2", DSP_CLKM_DSP_IDLECT2,   dsp_clkm_dsp_idlect2_fields,    ARRAY_SIZE(dsp_clkm_dsp_idlect2_fields)},
    {"DSP_RSTCT2",  DSP_CLKM_DSP_RSTCT2,    dsp_clkm_dsp_rstct2_fields,     ARRAY_SIZE(dsp_clkm_dsp_rstct2_fields)},
    {"DSP_SYSST",   DSP_CLKM_DSP_SYSST,     dsp_clkm_dsp_sysst_fields,      ARRAY_SIZE(dsp_clkm_dsp_sysst_fields)},
};

const DebugRegs ti_dsp_clkm_debug_regs = {
    .regs = dsp_clkm_regs,
    .count = ARRAY_SIZE(dsp_clkm_regs),
    .reg_size = 4,
    .addr_digits = 8,
};
