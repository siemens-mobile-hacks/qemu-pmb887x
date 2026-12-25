#include "qemu/osdep.h"
#include "regs.h"

static const DebugRegValue gpt_gpt_t3con_t3m_values[] = {
    {"TIMER",       GPT_T3CON_T3M_TIMER},
    {"COUNTER",     GPT_T3CON_T3M_COUNTER},
    {"GATED_LOW",   GPT_T3CON_T3M_GATED_LOW},
    {"GATED_HIGH",  GPT_T3CON_T3M_GATED_HIGH},
    {"INCREMENTAL", GPT_T3CON_T3M_INCREMENTAL},
};

static const DebugRegField gpt_t3con_fields[] = {
    {"T3I",     GPT_T3CON_T3I,      GPT_T3CON_T3I_SHIFT,        NULL,                       0},
    {"T3M",     GPT_T3CON_T3M,      GPT_T3CON_T3M_SHIFT,        gpt_gpt_t3con_t3m_values,   ARRAY_SIZE(gpt_gpt_t3con_t3m_values)},
    {"T3R",     GPT_T3CON_T3R,      GPT_T3CON_T3R_SHIFT,        NULL,                       0},
    {"T3UD",    GPT_T3CON_T3UD,     GPT_T3CON_T3UD_SHIFT,       NULL,                       0},
    {"T3UDE",   GPT_T3CON_T3UDE,    GPT_T3CON_T3UDE_SHIFT,      NULL,                       0},
    {"T3OE",    GPT_T3CON_T3OE,     GPT_T3CON_T3OE_SHIFT,       NULL,                       0},
    {"T3OTL",   GPT_T3CON_T3OTL,    GPT_T3CON_T3OTL_SHIFT,      NULL,                       0},
    {"BPS1",    GPT_T3CON_BPS1,     GPT_T3CON_BPS1_SHIFT,       NULL,                       0},
    {"T3EDGE",  GPT_T3CON_T3EDGE,   GPT_T3CON_T3EDGE_SHIFT,     NULL,                       0},
    {"T3CHDIR", GPT_T3CON_T3CHDIR,  GPT_T3CON_T3CHDIR_SHIFT,    NULL,                       0},
    {"T3RDIR",  GPT_T3CON_T3RDIR,   GPT_T3CON_T3RDIR_SHIFT,     NULL,                       0},
};

static const DebugReg gpt_regs[] = {
    {"T3",      GPT_T3,     NULL,               0},
    {"T3CON",   GPT_T3CON,  gpt_t3con_fields,   ARRAY_SIZE(gpt_t3con_fields)},
};

const DebugRegs c166_gpt_debug_regs = {
    .regs = gpt_regs,
    .count = ARRAY_SIZE(gpt_regs),
    .reg_size = 2,
    .addr_digits = 8,
};
