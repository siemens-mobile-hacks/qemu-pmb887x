#include "qemu/osdep.h"
#include "regs.h"

static const DebugRegField gpt_pisel_fields[] = {
    {"T2INIS",  GPT_PISEL_T2INIS,   GPT_PISEL_T2INIS_SHIFT,     NULL,   0},
    {"T3INIS",  GPT_PISEL_T3INIS,   GPT_PISEL_T3INIS_SHIFT,     NULL,   0},
    {"T4INIS",  GPT_PISEL_T4INIS,   GPT_PISEL_T4INIS_SHIFT,     NULL,   0},
    {"T2EUDIS", GPT_PISEL_T2EUDIS,  GPT_PISEL_T2EUDIS_SHIFT,    NULL,   0},
    {"T3EUDIS", GPT_PISEL_T3EUDIS,  GPT_PISEL_T3EUDIS_SHIFT,    NULL,   0},
    {"T4EUDIS", GPT_PISEL_T4EUDIS,  GPT_PISEL_T4EUDIS_SHIFT,    NULL,   0},
    {"T5INIS",  GPT_PISEL_T5INIS,   GPT_PISEL_T5INIS_SHIFT,     NULL,   0},
    {"T6INIS",  GPT_PISEL_T6INIS,   GPT_PISEL_T6INIS_SHIFT,     NULL,   0},
    {"CAPINIS", GPT_PISEL_CAPINIS,  GPT_PISEL_CAPINIS_SHIFT,    NULL,   0},
    {"T5EUDIS", GPT_PISEL_T5EUDIS,  GPT_PISEL_T5EUDIS_SHIFT,    NULL,   0},
    {"T6EUDIS", GPT_PISEL_T6EUDIS,  GPT_PISEL_T6EUDIS_SHIFT,    NULL,   0},
};

static const DebugRegField gpt_id_fields[] = {
    {"REV",     MOD16_ID_REV,       MOD16_ID_REV_SHIFT,     NULL,   0},
    {"NUMBER",  MOD16_ID_NUMBER,    MOD16_ID_NUMBER_SHIFT,  NULL,   0},
};

static const DebugRegValue gpt_gpt_t2con_t2m_values[] = {
    {"TIMER",               GPT_T2CON_T2M_TIMER},
    {"COUNTER",             GPT_T2CON_T2M_COUNTER},
    {"GATED_LOW",           GPT_T2CON_T2M_GATED_LOW},
    {"GATED_HIGH",          GPT_T2CON_T2M_GATED_HIGH},
    {"RELOAD",              GPT_T2CON_T2M_RELOAD},
    {"CAPTURE",             GPT_T2CON_T2M_CAPTURE},
    {"INCREMENTAL",         GPT_T2CON_T2M_INCREMENTAL},
    {"INCREMENTAL_EDGE",    GPT_T2CON_T2M_INCREMENTAL_EDGE},
};

static const DebugRegField gpt_t2con_fields[] = {
    {"T2I",     GPT_T2CON_T2I,      GPT_T2CON_T2I_SHIFT,        NULL,                       0},
    {"T2M",     GPT_T2CON_T2M,      GPT_T2CON_T2M_SHIFT,        gpt_gpt_t2con_t2m_values,   ARRAY_SIZE(gpt_gpt_t2con_t2m_values)},
    {"T2R",     GPT_T2CON_T2R,      GPT_T2CON_T2R_SHIFT,        NULL,                       0},
    {"T2UD",    GPT_T2CON_T2UD,     GPT_T2CON_T2UD_SHIFT,       NULL,                       0},
    {"T2UDE",   GPT_T2CON_T2UDE,    GPT_T2CON_T2UDE_SHIFT,      NULL,                       0},
    {"T2RC",    GPT_T2CON_T2RC,     GPT_T2CON_T2RC_SHIFT,       NULL,                       0},
    {"T2IRDIS", GPT_T2CON_T2IRDIS,  GPT_T2CON_T2IRDIS_SHIFT,    NULL,                       0},
    {"T2EDGE",  GPT_T2CON_T2EDGE,   GPT_T2CON_T2EDGE_SHIFT,     NULL,                       0},
    {"T2CHDIR", GPT_T2CON_T2CHDIR,  GPT_T2CON_T2CHDIR_SHIFT,    NULL,                       0},
    {"T2RDIR",  GPT_T2CON_T2RDIR,   GPT_T2CON_T2RDIR_SHIFT,     NULL,                       0},
};

static const DebugRegValue gpt_gpt_t3con_t3m_values[] = {
    {"TIMER",               GPT_T3CON_T3M_TIMER},
    {"COUNTER",             GPT_T3CON_T3M_COUNTER},
    {"GATED_LOW",           GPT_T3CON_T3M_GATED_LOW},
    {"GATED_HIGH",          GPT_T3CON_T3M_GATED_HIGH},
    {"INCREMENTAL",         GPT_T3CON_T3M_INCREMENTAL},
    {"INCREMENTAL_EDGE",    GPT_T3CON_T3M_INCREMENTAL_EDGE},
};

static const DebugRegValue gpt_gpt_t3con_bps1_values[] = {
    {"DIV8",    GPT_T3CON_BPS1_DIV8},
    {"DIV4",    GPT_T3CON_BPS1_DIV4},
    {"DIV32",   GPT_T3CON_BPS1_DIV32},
    {"DIV16",   GPT_T3CON_BPS1_DIV16},
};

static const DebugRegField gpt_t3con_fields[] = {
    {"T3I",     GPT_T3CON_T3I,      GPT_T3CON_T3I_SHIFT,        NULL,                       0},
    {"T3M",     GPT_T3CON_T3M,      GPT_T3CON_T3M_SHIFT,        gpt_gpt_t3con_t3m_values,   ARRAY_SIZE(gpt_gpt_t3con_t3m_values)},
    {"T3R",     GPT_T3CON_T3R,      GPT_T3CON_T3R_SHIFT,        NULL,                       0},
    {"T3UD",    GPT_T3CON_T3UD,     GPT_T3CON_T3UD_SHIFT,       NULL,                       0},
    {"T3UDE",   GPT_T3CON_T3UDE,    GPT_T3CON_T3UDE_SHIFT,      NULL,                       0},
    {"T3OE",    GPT_T3CON_T3OE,     GPT_T3CON_T3OE_SHIFT,       NULL,                       0},
    {"T3OTL",   GPT_T3CON_T3OTL,    GPT_T3CON_T3OTL_SHIFT,      NULL,                       0},
    {"BPS1",    GPT_T3CON_BPS1,     GPT_T3CON_BPS1_SHIFT,       gpt_gpt_t3con_bps1_values,  ARRAY_SIZE(gpt_gpt_t3con_bps1_values)},
    {"T3EDGE",  GPT_T3CON_T3EDGE,   GPT_T3CON_T3EDGE_SHIFT,     NULL,                       0},
    {"T3CHDIR", GPT_T3CON_T3CHDIR,  GPT_T3CON_T3CHDIR_SHIFT,    NULL,                       0},
    {"T3RDIR",  GPT_T3CON_T3RDIR,   GPT_T3CON_T3RDIR_SHIFT,     NULL,                       0},
};

static const DebugRegValue gpt_gpt_t4con_t4m_values[] = {
    {"TIMER",               GPT_T4CON_T4M_TIMER},
    {"COUNTER",             GPT_T4CON_T4M_COUNTER},
    {"GATED_LOW",           GPT_T4CON_T4M_GATED_LOW},
    {"GATED_HIGH",          GPT_T4CON_T4M_GATED_HIGH},
    {"RELOAD",              GPT_T4CON_T4M_RELOAD},
    {"CAPTURE",             GPT_T4CON_T4M_CAPTURE},
    {"INCREMENTAL",         GPT_T4CON_T4M_INCREMENTAL},
    {"INCREMENTAL_EDGE",    GPT_T4CON_T4M_INCREMENTAL_EDGE},
};

static const DebugRegField gpt_t4con_fields[] = {
    {"T4I",     GPT_T4CON_T4I,      GPT_T4CON_T4I_SHIFT,        NULL,                       0},
    {"T4M",     GPT_T4CON_T4M,      GPT_T4CON_T4M_SHIFT,        gpt_gpt_t4con_t4m_values,   ARRAY_SIZE(gpt_gpt_t4con_t4m_values)},
    {"T4R",     GPT_T4CON_T4R,      GPT_T4CON_T4R_SHIFT,        NULL,                       0},
    {"T4UD",    GPT_T4CON_T4UD,     GPT_T4CON_T4UD_SHIFT,       NULL,                       0},
    {"T4UDE",   GPT_T4CON_T4UDE,    GPT_T4CON_T4UDE_SHIFT,      NULL,                       0},
    {"T4RC",    GPT_T4CON_T4RC,     GPT_T4CON_T4RC_SHIFT,       NULL,                       0},
    {"T4IRDIS", GPT_T4CON_T4IRDIS,  GPT_T4CON_T4IRDIS_SHIFT,    NULL,                       0},
    {"T4EDGE",  GPT_T4CON_T4EDGE,   GPT_T4CON_T4EDGE_SHIFT,     NULL,                       0},
    {"T4CHDIR", GPT_T4CON_T4CHDIR,  GPT_T4CON_T4CHDIR_SHIFT,    NULL,                       0},
    {"T4RDIR",  GPT_T4CON_T4RDIR,   GPT_T4CON_T4RDIR_SHIFT,     NULL,                       0},
};

static const DebugRegValue gpt_gpt_t5con_t5m_values[] = {
    {"TIMER",       GPT_T5CON_T5M_TIMER},
    {"COUNTER",     GPT_T5CON_T5M_COUNTER},
    {"GATED_LOW",   GPT_T5CON_T5M_GATED_LOW},
    {"GATED_HIGH",  GPT_T5CON_T5M_GATED_HIGH},
};

static const DebugRegValue gpt_gpt_t5con_ci_values[] = {
    {"DISABLED",        GPT_T5CON_CI_DISABLED},
    {"RISING_EDGE",     GPT_T5CON_CI_RISING_EDGE},
    {"FALLING_EDGE",    GPT_T5CON_CI_FALLING_EDGE},
    {"BOTH_EDGES",      GPT_T5CON_CI_BOTH_EDGES},
};

static const DebugRegField gpt_t5con_fields[] = {
    {"T5I",     GPT_T5CON_T5I,      GPT_T5CON_T5I_SHIFT,    NULL,                       0},
    {"T5M",     GPT_T5CON_T5M,      GPT_T5CON_T5M_SHIFT,    gpt_gpt_t5con_t5m_values,   ARRAY_SIZE(gpt_gpt_t5con_t5m_values)},
    {"T5R",     GPT_T5CON_T5R,      GPT_T5CON_T5R_SHIFT,    NULL,                       0},
    {"T5UD",    GPT_T5CON_T5UD,     GPT_T5CON_T5UD_SHIFT,   NULL,                       0},
    {"T5UDE",   GPT_T5CON_T5UDE,    GPT_T5CON_T5UDE_SHIFT,  NULL,                       0},
    {"T5RC",    GPT_T5CON_T5RC,     GPT_T5CON_T5RC_SHIFT,   NULL,                       0},
    {"CT3",     GPT_T5CON_CT3,      GPT_T5CON_CT3_SHIFT,    NULL,                       0},
    {"T5CC",    GPT_T5CON_T5CC,     GPT_T5CON_T5CC_SHIFT,   NULL,                       0},
    {"CI",      GPT_T5CON_CI,       GPT_T5CON_CI_SHIFT,     gpt_gpt_t5con_ci_values,    ARRAY_SIZE(gpt_gpt_t5con_ci_values)},
    {"T5CLR",   GPT_T5CON_T5CLR,    GPT_T5CON_T5CLR_SHIFT,  NULL,                       0},
    {"T5SC",    GPT_T5CON_T5SC,     GPT_T5CON_T5SC_SHIFT,   NULL,                       0},
};

static const DebugRegValue gpt_gpt_t6con_t6m_values[] = {
    {"TIMER",       GPT_T6CON_T6M_TIMER},
    {"COUNTER",     GPT_T6CON_T6M_COUNTER},
    {"GATED_LOW",   GPT_T6CON_T6M_GATED_LOW},
    {"GATED_HIGH",  GPT_T6CON_T6M_GATED_HIGH},
};

static const DebugRegValue gpt_gpt_t6con_bps2_values[] = {
    {"DIV4",    GPT_T6CON_BPS2_DIV4},
    {"DIV2",    GPT_T6CON_BPS2_DIV2},
    {"DIV16",   GPT_T6CON_BPS2_DIV16},
    {"DIV8",    GPT_T6CON_BPS2_DIV8},
};

static const DebugRegField gpt_t6con_fields[] = {
    {"T6I",     GPT_T6CON_T6I,      GPT_T6CON_T6I_SHIFT,    NULL,                       0},
    {"T6M",     GPT_T6CON_T6M,      GPT_T6CON_T6M_SHIFT,    gpt_gpt_t6con_t6m_values,   ARRAY_SIZE(gpt_gpt_t6con_t6m_values)},
    {"T6R",     GPT_T6CON_T6R,      GPT_T6CON_T6R_SHIFT,    NULL,                       0},
    {"T6UD",    GPT_T6CON_T6UD,     GPT_T6CON_T6UD_SHIFT,   NULL,                       0},
    {"T6UDE",   GPT_T6CON_T6UDE,    GPT_T6CON_T6UDE_SHIFT,  NULL,                       0},
    {"T6OE",    GPT_T6CON_T6OE,     GPT_T6CON_T6OE_SHIFT,   NULL,                       0},
    {"T6OTL",   GPT_T6CON_T6OTL,    GPT_T6CON_T6OTL_SHIFT,  NULL,                       0},
    {"BPS2",    GPT_T6CON_BPS2,     GPT_T6CON_BPS2_SHIFT,   gpt_gpt_t6con_bps2_values,  ARRAY_SIZE(gpt_gpt_t6con_bps2_values)},
    {"T6CLR",   GPT_T6CON_T6CLR,    GPT_T6CON_T6CLR_SHIFT,  NULL,                       0},
    {"T6SR",    GPT_T6CON_T6SR,     GPT_T6CON_T6SR_SHIFT,   NULL,                       0},
};

static const DebugReg gpt_regs[] = {
    {"PISEL",   GPT_PISEL,  gpt_pisel_fields,   ARRAY_SIZE(gpt_pisel_fields)},
    {"ID",      GPT_ID,     gpt_id_fields,      ARRAY_SIZE(gpt_id_fields)},
    {"T2CON",   GPT_T2CON,  gpt_t2con_fields,   ARRAY_SIZE(gpt_t2con_fields)},
    {"T3CON",   GPT_T3CON,  gpt_t3con_fields,   ARRAY_SIZE(gpt_t3con_fields)},
    {"T4CON",   GPT_T4CON,  gpt_t4con_fields,   ARRAY_SIZE(gpt_t4con_fields)},
    {"T5CON",   GPT_T5CON,  gpt_t5con_fields,   ARRAY_SIZE(gpt_t5con_fields)},
    {"T6CON",   GPT_T6CON,  gpt_t6con_fields,   ARRAY_SIZE(gpt_t6con_fields)},
    {"CAPREL",  GPT_CAPREL, NULL,               0},
    {"T2",      GPT_T2,     NULL,               0},
    {"T3",      GPT_T3,     NULL,               0},
    {"T4",      GPT_T4,     NULL,               0},
    {"T5",      GPT_T5,     NULL,               0},
    {"T6",      GPT_T6,     NULL,               0},
};

const DebugRegs c166_gpt_debug_regs = {
    .regs = gpt_regs,
    .count = ARRAY_SIZE(gpt_regs),
    .reg_size = 2,
    .addr_digits = 8,
};
