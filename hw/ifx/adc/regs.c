#include "qemu/osdep.h"
#include "regs.h"

static const DebugRegField adc_clc_fields[] = {
    {"DISR",    MOD_CLC_DISR,   MOD_CLC_DISR_SHIFT, NULL,   0},
    {"DISS",    MOD_CLC_DISS,   MOD_CLC_DISS_SHIFT, NULL,   0},
    {"SPEN",    MOD_CLC_SPEN,   MOD_CLC_SPEN_SHIFT, NULL,   0},
    {"EDIS",    MOD_CLC_EDIS,   MOD_CLC_EDIS_SHIFT, NULL,   0},
    {"SBWE",    MOD_CLC_SBWE,   MOD_CLC_SBWE_SHIFT, NULL,   0},
    {"FSOE",    MOD_CLC_FSOE,   MOD_CLC_FSOE_SHIFT, NULL,   0},
    {"RMC",     MOD_CLC_RMC,    MOD_CLC_RMC_SHIFT,  NULL,   0},
};

static const DebugRegField adc_id_fields[] = {
    {"REV",     MOD_ID_REV,     MOD_ID_REV_SHIFT,       NULL,   0},
    {"32B",     MOD_ID_32B,     MOD_ID_32B_SHIFT,       NULL,   0},
    {"NUMBER",  MOD_ID_NUMBER,  MOD_ID_NUMBER_SHIFT,    NULL,   0},
};

static const DebugRegValue adc_adc_ana_ctrl_pa_off1_values[] = {
    {"NONE",        ADC_ANA_CTRL_PA_OFF1_NONE},
    {"MINUS_50MV",  ADC_ANA_CTRL_PA_OFF1_MINUS_50MV},
};

static const DebugRegValue adc_adc_ana_ctrl_paopm1_values[] = {
    {"STANDARD",    ADC_ANA_CTRL_PAOPM1_STANDARD},
    {"ENHANCED",    ADC_ANA_CTRL_PAOPM1_ENHANCED},
};

static const DebugRegValue adc_adc_ana_ctrl_tref_values[] = {
    {"0_955V",  ADC_ANA_CTRL_TREF_0_955V},
    {"1_010V",  ADC_ANA_CTRL_TREF_1_010V},
    {"1_065V",  ADC_ANA_CTRL_TREF_1_065V},
    {"1_120V",  ADC_ANA_CTRL_TREF_1_120V},
    {"1_175V",  ADC_ANA_CTRL_TREF_1_175V},
    {"1_230V",  ADC_ANA_CTRL_TREF_1_230V},
    {"1_285V",  ADC_ANA_CTRL_TREF_1_285V},
    {"1_340V",  ADC_ANA_CTRL_TREF_1_340V},
    {"0_900V",  ADC_ANA_CTRL_TREF_0_900V},
};

static const DebugRegField adc_ana_ctrl_fields[] = {
    {"RXREF_PU",    ADC_ANA_CTRL_RXREF_PU,  ADC_ANA_CTRL_RXREF_PU_SHIFT,    NULL,                               0},
    {"BG_PWUP",     ADC_ANA_CTRL_BG_PWUP,   ADC_ANA_CTRL_BG_PWUP_SHIFT,     NULL,                               0},
    {"PA_OFF1",     ADC_ANA_CTRL_PA_OFF1,   ADC_ANA_CTRL_PA_OFF1_SHIFT,     adc_adc_ana_ctrl_pa_off1_values,    ARRAY_SIZE(adc_adc_ana_ctrl_pa_off1_values)},
    {"TX_DIS",      ADC_ANA_CTRL_TX_DIS,    ADC_ANA_CTRL_TX_DIS_SHIFT,      NULL,                               0},
    {"TXREF_PU",    ADC_ANA_CTRL_TXREF_PU,  ADC_ANA_CTRL_TXREF_PU_SHIFT,    NULL,                               0},
    {"PAOPM1",      ADC_ANA_CTRL_PAOPM1,    ADC_ANA_CTRL_PAOPM1_SHIFT,      adc_adc_ana_ctrl_paopm1_values,     ARRAY_SIZE(adc_adc_ana_ctrl_paopm1_values)},
    {"PA_CAL1",     ADC_ANA_CTRL_PA_CAL1,   ADC_ANA_CTRL_PA_CAL1_SHIFT,     NULL,                               0},
    {"TREF",        ADC_ANA_CTRL_TREF,      ADC_ANA_CTRL_TREF_SHIFT,        adc_adc_ana_ctrl_tref_values,       ARRAY_SIZE(adc_adc_ana_ctrl_tref_values)},
};

static const DebugRegValue adc_adc_ctrl_mx_values[] = {
    {"OFF",     ADC_CTRL_MX_OFF},
    {"M0",      ADC_CTRL_MX_M0},
    {"M1",      ADC_CTRL_MX_M1},
    {"M2",      ADC_CTRL_MX_M2},
    {"M7",      ADC_CTRL_MX_M7},
    {"M8",      ADC_CTRL_MX_M8},
    {"M9",      ADC_CTRL_MX_M9},
    {"M10",     ADC_CTRL_MX_M10},
    {"M0_M9_A", ADC_CTRL_MX_M0_M9_A},
    {"M1_M9_A", ADC_CTRL_MX_M1_M9_A},
    {"M2_M9_A", ADC_CTRL_MX_M2_M9_A},
    {"M8_M7_A", ADC_CTRL_MX_M8_M7_A},
    {"M1_M8_A", ADC_CTRL_MX_M1_M8_A},
    {"M2_M7_A", ADC_CTRL_MX_M2_M7_A},
    {"M0_M9_B", ADC_CTRL_MX_M0_M9_B},
    {"M1_M9_B", ADC_CTRL_MX_M1_M9_B},
    {"M2_M9_B", ADC_CTRL_MX_M2_M9_B},
    {"M1_M8_B", ADC_CTRL_MX_M1_M8_B},
    {"M8_M7_B", ADC_CTRL_MX_M8_M7_B},
    {"M2_M7_B", ADC_CTRL_MX_M2_M7_B},
};

static const DebugRegValue adc_adc_ctrl_tc_values[] = {
    {"OFF",     ADC_CTRL_TC_OFF},
    {"I_30",    ADC_CTRL_TC_I_30},
    {"I_60",    ADC_CTRL_TC_I_60},
    {"I_90",    ADC_CTRL_TC_I_90},
    {"I_120",   ADC_CTRL_TC_I_120},
    {"I_150",   ADC_CTRL_TC_I_150},
    {"I_180",   ADC_CTRL_TC_I_180},
    {"I_210",   ADC_CTRL_TC_I_210},
};

static const DebugRegValue adc_adc_ctrl_freq_values[] = {
    {"SINGLE_SHOT", ADC_CTRL_FREQ_SINGLE_SHOT},
    {"DIV_640",     ADC_CTRL_FREQ_DIV_640},
    {"DIV_320",     ADC_CTRL_FREQ_DIV_320},
    {"DIV_160",     ADC_CTRL_FREQ_DIV_160},
    {"DIV_80",      ADC_CTRL_FREQ_DIV_80},
    {"DIV_40",      ADC_CTRL_FREQ_DIV_40},
    {"DIV_20",      ADC_CTRL_FREQ_DIV_20},
    {"DIV_15",      ADC_CTRL_FREQ_DIV_15},
};

static const DebugRegValue adc_adc_ctrl_bufsize_values[] = {
    {"1",   ADC_CTRL_BUFSIZE_1},
    {"2",   ADC_CTRL_BUFSIZE_2},
    {"3",   ADC_CTRL_BUFSIZE_3},
    {"4",   ADC_CTRL_BUFSIZE_4},
    {"5",   ADC_CTRL_BUFSIZE_5},
    {"6",   ADC_CTRL_BUFSIZE_6},
    {"7",   ADC_CTRL_BUFSIZE_7},
    {"8",   ADC_CTRL_BUFSIZE_8},
};

static const DebugRegValue adc_adc_ctrl_mxref_values[] = {
    {"OFF",     ADC_CTRL_MXREF_OFF},
    {"M0",      ADC_CTRL_MXREF_M0},
    {"M1",      ADC_CTRL_MXREF_M1},
    {"M2",      ADC_CTRL_MXREF_M2},
    {"M7",      ADC_CTRL_MXREF_M7},
    {"M8",      ADC_CTRL_MXREF_M8},
    {"M9",      ADC_CTRL_MXREF_M9},
    {"M10",     ADC_CTRL_MXREF_M10},
    {"M0_M9_A", ADC_CTRL_MXREF_M0_M9_A},
    {"M1_M9_A", ADC_CTRL_MXREF_M1_M9_A},
    {"M2_M9_A", ADC_CTRL_MXREF_M2_M9_A},
};

static const DebugRegField adc_ctrl_fields[] = {
    {"MX",      ADC_CTRL_MX,        ADC_CTRL_MX_SHIFT,      adc_adc_ctrl_mx_values,         ARRAY_SIZE(adc_adc_ctrl_mx_values)},
    {"INV",     ADC_CTRL_INV,       ADC_CTRL_INV_SHIFT,     NULL,                           0},
    {"CSEL",    ADC_CTRL_CSEL,      ADC_CTRL_CSEL_SHIFT,    NULL,                           0},
    {"TC",      ADC_CTRL_TC,        ADC_CTRL_TC_SHIFT,      adc_adc_ctrl_tc_values,         ARRAY_SIZE(adc_adc_ctrl_tc_values)},
    {"FREQ",    ADC_CTRL_FREQ,      ADC_CTRL_FREQ_SHIFT,    adc_adc_ctrl_freq_values,       ARRAY_SIZE(adc_adc_ctrl_freq_values)},
    {"BUFSIZE", ADC_CTRL_BUFSIZE,   ADC_CTRL_BUFSIZE_SHIFT, adc_adc_ctrl_bufsize_values,    ARRAY_SIZE(adc_adc_ctrl_bufsize_values)},
    {"MXREF",   ADC_CTRL_MXREF,     ADC_CTRL_MXREF_SHIFT,   adc_adc_ctrl_mxref_values,      ARRAY_SIZE(adc_adc_ctrl_mxref_values)},
    {"ENSTOP",  ADC_CTRL_ENSTOP,    ADC_CTRL_ENSTOP_SHIFT,  NULL,                           0},
    {"ENTRIG",  ADC_CTRL_ENTRIG,    ADC_CTRL_ENTRIG_SHIFT,  NULL,                           0},
    {"ADCON",   ADC_CTRL_ADCON,     ADC_CTRL_ADCON_SHIFT,   NULL,                           0},
    {"START",   ADC_CTRL_START,     ADC_CTRL_START_SHIFT,   NULL,                           0},
};

static const DebugRegField adc_stat_fields[] = {
    {"WPTR",    ADC_STAT_WPTR,  ADC_STAT_WPTR_SHIFT,    NULL,   0},
    {"BUSY",    ADC_STAT_BUSY,  ADC_STAT_BUSY_SHIFT,    NULL,   0},
    {"READY",   ADC_STAT_READY, ADC_STAT_READY_SHIFT,   NULL,   0},
};

static const DebugRegField adc_clk_fields[] = {
    {"K",   ADC_CLK_K,  ADC_CLK_K_SHIFT,    NULL,   0},
    {"L",   ADC_CLK_L,  ADC_CLK_L_SHIFT,    NULL,   0},
};

static const DebugRegField adc_src_fields[] = {
    {"SRPN",    MOD_SRC_SRPN,   MOD_SRC_SRPN_SHIFT, NULL,   0},
    {"TOS",     MOD_SRC_TOS,    MOD_SRC_TOS_SHIFT,  NULL,   0},
    {"SRE",     MOD_SRC_SRE,    MOD_SRC_SRE_SHIFT,  NULL,   0},
    {"SRR",     MOD_SRC_SRR,    MOD_SRC_SRR_SHIFT,  NULL,   0},
    {"CLRR",    MOD_SRC_CLRR,   MOD_SRC_CLRR_SHIFT, NULL,   0},
    {"SETR",    MOD_SRC_SETR,   MOD_SRC_SETR_SHIFT, NULL,   0},
};

static const DebugReg adc_regs[] = {
    {"CLC",         ADC_CLC,        adc_clc_fields,         ARRAY_SIZE(adc_clc_fields)},
    {"ID",          ADC_ID,         adc_id_fields,          ARRAY_SIZE(adc_id_fields)},
    {"ANA_CTRL",    ADC_ANA_CTRL,   adc_ana_ctrl_fields,    ARRAY_SIZE(adc_ana_ctrl_fields)},
    {"CTRL",        ADC_CTRL,       adc_ctrl_fields,        ARRAY_SIZE(adc_ctrl_fields)},
    {"STAT",        ADC_STAT,       adc_stat_fields,        ARRAY_SIZE(adc_stat_fields)},
    {"DATA0",       ADC_DATA0,      NULL,                   0},
    {"DATA1",       ADC_DATA1,      NULL,                   0},
    {"DATA2",       ADC_DATA2,      NULL,                   0},
    {"DATA3",       ADC_DATA3,      NULL,                   0},
    {"DATA4",       ADC_DATA4,      NULL,                   0},
    {"DATA5",       ADC_DATA5,      NULL,                   0},
    {"DATA6",       ADC_DATA6,      NULL,                   0},
    {"DATA7",       ADC_DATA7,      NULL,                   0},
    {"CLK",         ADC_CLK,        adc_clk_fields,         ARRAY_SIZE(adc_clk_fields)},
    {"SRC0",        ADC_SRC0,       adc_src_fields,         ARRAY_SIZE(adc_src_fields)},
    {"SRC1",        ADC_SRC1,       adc_src_fields,         ARRAY_SIZE(adc_src_fields)},
};

const DebugRegs ifx_adc_debug_regs = {
    .regs = adc_regs,
    .count = ARRAY_SIZE(adc_regs),
    .reg_size = 4,
    .addr_digits = 8,
};
