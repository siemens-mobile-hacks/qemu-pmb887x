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

static const DebugRegField cgu_core_clk_fields[] = {
    {"DIV", CGU_CORE_CLK_DIV,   CGU_CORE_CLK_DIV_SHIFT, cgu_cgu_core_clk_div_values,    ARRAY_SIZE(cgu_cgu_core_clk_div_values)},
};

static const DebugRegValue cgu_cgu_mod_clk_asc0_values[] = {
    {"DIV2",    CGU_MOD_CLK_ASC0_DIV2},
    {"DIV1",    CGU_MOD_CLK_ASC0_DIV1},
};

static const DebugRegValue cgu_cgu_mod_clk_gpt_values[] = {
    {"DIV4",    CGU_MOD_CLK_GPT_DIV4},
    {"DIV1",    CGU_MOD_CLK_GPT_DIV1},
};

static const DebugRegField cgu_mod_clk_fields[] = {
    {"ASC0",    CGU_MOD_CLK_ASC0,   CGU_MOD_CLK_ASC0_SHIFT, cgu_cgu_mod_clk_asc0_values,    ARRAY_SIZE(cgu_cgu_mod_clk_asc0_values)},
    {"SSC",     CGU_MOD_CLK_SSC,    CGU_MOD_CLK_SSC_SHIFT,  NULL,                           0},
    {"GPT",     CGU_MOD_CLK_GPT,    CGU_MOD_CLK_GPT_SHIFT,  cgu_cgu_mod_clk_gpt_values,     ARRAY_SIZE(cgu_cgu_mod_clk_gpt_values)},
};

static const DebugReg cgu_regs[] = {
    {"ID",          CGU_ID,         cgu_id_fields,          ARRAY_SIZE(cgu_id_fields)},
    {"CORE_CLK",    CGU_CORE_CLK,   cgu_core_clk_fields,    ARRAY_SIZE(cgu_core_clk_fields)},
    {"MOD_CLK",     CGU_MOD_CLK,    cgu_mod_clk_fields,     ARRAY_SIZE(cgu_mod_clk_fields)},
};

const DebugRegs c166_cgu_debug_regs = {
    .regs = cgu_regs,
    .count = ARRAY_SIZE(cgu_regs),
    .reg_size = 2,
    .addr_digits = 8,
};
