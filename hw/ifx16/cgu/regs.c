#include "qemu/osdep.h"
#include "regs.h"

static const DebugRegField cgu_id_fields[] = {
    {"REV",     MOD16_ID_REV,       MOD16_ID_REV_SHIFT,     NULL,   0},
    {"NUMBER",  MOD16_ID_NUMBER,    MOD16_ID_NUMBER_SHIFT,  NULL,   0},
};

static const DebugRegValue cgu_cgu_core_clk_div_values[] = {
    {"DIV1",    CGU_CORE_CLK_DIV_DIV1},
    {"DIV2",    CGU_CORE_CLK_DIV_DIV2},
};

static const DebugRegValue cgu_cgu_core_clk_module_clk_values[] = {
    {"DIV2",    CGU_CORE_CLK_MODULE_CLK_DIV2},
    {"DIV1",    CGU_CORE_CLK_MODULE_CLK_DIV1},
};

static const DebugRegField cgu_core_clk_fields[] = {
    {"PLL_ENABLE",  CGU_CORE_CLK_PLL_ENABLE,    CGU_CORE_CLK_PLL_ENABLE_SHIFT,  NULL,                               0},
    {"DSP_PLL",     CGU_CORE_CLK_DSP_PLL,       CGU_CORE_CLK_DSP_PLL_SHIFT,     NULL,                               0},
    {"DIV",         CGU_CORE_CLK_DIV,           CGU_CORE_CLK_DIV_SHIFT,         cgu_cgu_core_clk_div_values,        ARRAY_SIZE(cgu_cgu_core_clk_div_values)},
    {"MODULE_CLK",  CGU_CORE_CLK_MODULE_CLK,    CGU_CORE_CLK_MODULE_CLK_SHIFT,  cgu_cgu_core_clk_module_clk_values, ARRAY_SIZE(cgu_cgu_core_clk_module_clk_values)},
};

static const DebugRegField cgu_clk_req_fields[] = {
    {"AFE",         CGU_CLK_REQ_AFE,        CGU_CLK_REQ_AFE_SHIFT,      NULL,   0},
    {"BASEBAND",    CGU_CLK_REQ_BASEBAND,   CGU_CLK_REQ_BASEBAND_SHIFT, NULL,   0},
    {"DSP",         CGU_CLK_REQ_DSP,        CGU_CLK_REQ_DSP_SHIFT,      NULL,   0},
};

static const DebugRegField cgu_clk_stat_fields[] = {
    {"AFE",         CGU_CLK_STAT_AFE,       CGU_CLK_STAT_AFE_SHIFT,         NULL,   0},
    {"BASEBAND",    CGU_CLK_STAT_BASEBAND,  CGU_CLK_STAT_BASEBAND_SHIFT,    NULL,   0},
    {"DSP",         CGU_CLK_STAT_DSP,       CGU_CLK_STAT_DSP_SHIFT,         NULL,   0},
};

static const DebugRegValue cgu_cgu_mod_clk_asc0_values[] = {
    {"DIV2",    CGU_MOD_CLK_ASC0_DIV2},
    {"DIV1",    CGU_MOD_CLK_ASC0_DIV1},
};

static const DebugRegValue cgu_cgu_mod_clk_ssc_values[] = {
    {"DIV2",    CGU_MOD_CLK_SSC_DIV2},
    {"DIV1_01", CGU_MOD_CLK_SSC_DIV1_01},
    {"DIV1_10", CGU_MOD_CLK_SSC_DIV1_10},
    {"DIV1_11", CGU_MOD_CLK_SSC_DIV1_11},
};

static const DebugRegValue cgu_cgu_mod_clk_capcom_values[] = {
    {"DIV4",    CGU_MOD_CLK_CAPCOM_DIV4},
    {"DIV2",    CGU_MOD_CLK_CAPCOM_DIV2},
    {"DIV1_10", CGU_MOD_CLK_CAPCOM_DIV1_10},
    {"DIV1_11", CGU_MOD_CLK_CAPCOM_DIV1_11},
};

static const DebugRegValue cgu_cgu_mod_clk_gpt_values[] = {
    {"DIV4",    CGU_MOD_CLK_GPT_DIV4},
    {"DIV1",    CGU_MOD_CLK_GPT_DIV1},
};

static const DebugRegField cgu_mod_clk_fields[] = {
    {"ASC0",    CGU_MOD_CLK_ASC0,   CGU_MOD_CLK_ASC0_SHIFT,     cgu_cgu_mod_clk_asc0_values,    ARRAY_SIZE(cgu_cgu_mod_clk_asc0_values)},
    {"SSC",     CGU_MOD_CLK_SSC,    CGU_MOD_CLK_SSC_SHIFT,      cgu_cgu_mod_clk_ssc_values,     ARRAY_SIZE(cgu_cgu_mod_clk_ssc_values)},
    {"CAPCOM",  CGU_MOD_CLK_CAPCOM, CGU_MOD_CLK_CAPCOM_SHIFT,   cgu_cgu_mod_clk_capcom_values,  ARRAY_SIZE(cgu_cgu_mod_clk_capcom_values)},
    {"GPT",     CGU_MOD_CLK_GPT,    CGU_MOD_CLK_GPT_SHIFT,      cgu_cgu_mod_clk_gpt_values,     ARRAY_SIZE(cgu_cgu_mod_clk_gpt_values)},
};

static const DebugRegField cgu_dsp_ctrl_fields[] = {
    {"RESET",   CGU_DSP_CTRL_RESET, CGU_DSP_CTRL_RESET_SHIFT,   NULL,   0},
    {"DIV2",    CGU_DSP_CTRL_DIV2,  CGU_DSP_CTRL_DIV2_SHIFT,    NULL,   0},
};

static const DebugReg cgu_regs[] = {
    {"ID",          CGU_ID,         cgu_id_fields,          ARRAY_SIZE(cgu_id_fields)},
    {"CORE_CLK",    CGU_CORE_CLK,   cgu_core_clk_fields,    ARRAY_SIZE(cgu_core_clk_fields)},
    {"CLK_REQ",     CGU_CLK_REQ,    cgu_clk_req_fields,     ARRAY_SIZE(cgu_clk_req_fields)},
    {"CLK_STAT",    CGU_CLK_STAT,   cgu_clk_stat_fields,    ARRAY_SIZE(cgu_clk_stat_fields)},
    {"MOD_CLK",     CGU_MOD_CLK,    cgu_mod_clk_fields,     ARRAY_SIZE(cgu_mod_clk_fields)},
    {"DSP_CTRL",    CGU_DSP_CTRL,   cgu_dsp_ctrl_fields,    ARRAY_SIZE(cgu_dsp_ctrl_fields)},
};

const DebugRegs c166_cgu_debug_regs = {
    .regs = cgu_regs,
    .count = ARRAY_SIZE(cgu_regs),
    .reg_size = 2,
    .addr_digits = 8,
};
