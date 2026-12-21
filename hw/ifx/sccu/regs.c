#include "qemu/osdep.h"
#include "regs.h"

static const DebugRegField sccu_spcr_fields[] = {
    {"DPDN",    SCCU_SPCR_DPDN,     SCCU_SPCR_DPDN_SHIFT,   NULL,   0},
    {"APDN",    SCCU_SPCR_APDN,     SCCU_SPCR_APDN_SHIFT,   NULL,   0},
    {"DROFF",   SCCU_SPCR_DROFF,    SCCU_SPCR_DROFF_SHIFT,  NULL,   0},
    {"DREN",    SCCU_SPCR_DREN,     SCCU_SPCR_DREN_SHIFT,   NULL,   0},
};

static const DebugRegField sccu_tdmini_fields[] = {
    {"TDMAIN",  SCCU_TDMINI_TDMAIN, SCCU_TDMINI_TDMAIN_SHIFT,   NULL,   0},
};

static const DebugRegField sccu_tdmout_fields[] = {
    {"TDMAOUT", SCCU_TDMOUT_TDMAOUT,    SCCU_TDMOUT_TDMAOUT_SHIFT,  NULL,   0},
};

static const DebugRegField sccu_slpctrl_fields[] = {
    {"REFEN",   SCCU_SLPCTRL_REFEN,     SCCU_SLPCTRL_REFEN_SHIFT,   NULL,   0},
    {"SLPEN",   SCCU_SLPCTRL_SLPEN,     SCCU_SLPCTRL_SLPEN_SHIFT,   NULL,   0},
    {"SLPRST",  SCCU_SLPCTRL_SLPRST,    SCCU_SLPCTRL_SLPRST_SHIFT,  NULL,   0},
    {"SLPSTP",  SCCU_SLPCTRL_SLPSTP,    SCCU_SLPCTRL_SLPSTP_SHIFT,  NULL,   0},
    {"REFERR",  SCCU_SLPCTRL_REFERR,    SCCU_SLPCTRL_REFERR_SHIFT,  NULL,   0},
    {"HWACTDI", SCCU_SLPCTRL_HWACTDI,   SCCU_SLPCTRL_HWACTDI_SHIFT, NULL,   0},
};

static const DebugRegField sccu_refin_fields[] = {
    {"REFIN",   SCCU_REFIN_REFIN,   SCCU_REFIN_REFIN_SHIFT, NULL,   0},
};

static const DebugRegField sccu_ref_fields[] = {
    {"REFOUT",  SCCU_REF_REFOUT,    SCCU_REF_REFOUT_SHIFT,  NULL,   0},
    {"REFPOS",  SCCU_REF_REFPOS,    SCCU_REF_REFPOS_SHIFT,  NULL,   0},
};

static const DebugRegField sccu_nqtz_fields[] = {
    {"NQTZ",    SCCU_NQTZ_NQTZ, SCCU_NQTZ_NQTZ_SHIFT,   NULL,   0},
};

static const DebugRegField sccu_scctrl_fields[] = {
    {"UCSLP",   SCCU_SCCTRL_UCSLP,  SCCU_SCCTRL_UCSLP_SHIFT,    NULL,   0},
    {"UCWUP",   SCCU_SCCTRL_UCWUP,  SCCU_SCCTRL_UCWUP_SHIFT,    NULL,   0},
    {"SSCRST",  SCCU_SCCTRL_SSCRST, SCCU_SCCTRL_SSCRST_SHIFT,   NULL,   0},
};

static const DebugRegField sccu_wait_fields[] = {
    {"WAIT",    SCCU_WAIT_WAIT,     SCCU_WAIT_WAIT_SHIFT,   NULL,   0},
    {"PREWUP",  SCCU_WAIT_PREWUP,   SCCU_WAIT_PREWUP_SHIFT, NULL,   0},
};

static const DebugRegField sccu_hwwakeup_fields[] = {
    {"RTC_EN",  SCCU_HWWAKEUP_RTC_EN,   SCCU_HWWAKEUP_RTC_EN_SHIFT, NULL,   0},
    {"KPD_EN",  SCCU_HWWAKEUP_KPD_EN,   SCCU_HWWAKEUP_KPD_EN_SHIFT, NULL,   0},
    {"SIM_EN",  SCCU_HWWAKEUP_SIM_EN,   SCCU_HWWAKEUP_SIM_EN_SHIFT, NULL,   0},
    {"EXT_EN",  SCCU_HWWAKEUP_EXT_EN,   SCCU_HWWAKEUP_EXT_EN_SHIFT, NULL,   0},
    {"ICU_EN",  SCCU_HWWAKEUP_ICU_EN,   SCCU_HWWAKEUP_ICU_EN_SHIFT, NULL,   0},
};

static const DebugRegField sccu_sccuclksta_fields[] = {
    {"CPUCLK",  SCCU_SCCUCLKSTA_CPUCLK, SCCU_SCCUCLKSTA_CPUCLK_SHIFT,   NULL,   0},
    {"GSMCLK",  SCCU_SCCUCLKSTA_GSMCLK, SCCU_SCCUCLKSTA_GSMCLK_SHIFT,   NULL,   0},
};

static const DebugRegField sccu_sccumsta_fields[] = {
    {"UC_ON",       SCCU_SCCUMSTA_UC_ON,    SCCU_SCCUMSTA_UC_ON_SHIFT,      NULL,   0},
    {"UC_OFF",      SCCU_SCCUMSTA_UC_OFF,   SCCU_SCCUMSTA_UC_OFF_SHIFT,     NULL,   0},
    {"TCXO_OFF",    SCCU_SCCUMSTA_TCXO_OFF, SCCU_SCCUMSTA_TCXO_OFF_SHIFT,   NULL,   0},
    {"TCXO_ON",     SCCU_SCCUMSTA_TCXO_ON,  SCCU_SCCUMSTA_TCXO_ON_SHIFT,    NULL,   0},
    {"SHAP_ON",     SCCU_SCCUMSTA_SHAP_ON,  SCCU_SCCUMSTA_SHAP_ON_SHIFT,    NULL,   0},
};

static const DebugRegField sccu_wake_src_fields[] = {
    {"SRPN",    MOD_SRC_SRPN,   MOD_SRC_SRPN_SHIFT, NULL,   0},
    {"TOS",     MOD_SRC_TOS,    MOD_SRC_TOS_SHIFT,  NULL,   0},
    {"SRE",     MOD_SRC_SRE,    MOD_SRC_SRE_SHIFT,  NULL,   0},
    {"SRR",     MOD_SRC_SRR,    MOD_SRC_SRR_SHIFT,  NULL,   0},
    {"CLRR",    MOD_SRC_CLRR,   MOD_SRC_CLRR_SHIFT, NULL,   0},
    {"SETR",    MOD_SRC_SETR,   MOD_SRC_SETR_SHIFT, NULL,   0},
};

static const DebugRegField sccu_hwwup_src_fields[] = {
    {"SRPN",    MOD_SRC_SRPN,   MOD_SRC_SRPN_SHIFT, NULL,   0},
    {"TOS",     MOD_SRC_TOS,    MOD_SRC_TOS_SHIFT,  NULL,   0},
    {"SRE",     MOD_SRC_SRE,    MOD_SRC_SRE_SHIFT,  NULL,   0},
    {"SRR",     MOD_SRC_SRR,    MOD_SRC_SRR_SHIFT,  NULL,   0},
    {"CLRR",    MOD_SRC_CLRR,   MOD_SRC_CLRR_SHIFT, NULL,   0},
    {"SETR",    MOD_SRC_SETR,   MOD_SRC_SETR_SHIFT, NULL,   0},
};

static const DebugReg sccu_regs[] = {
    {"SPCR",        SCCU_SPCR,          sccu_spcr_fields,       ARRAY_SIZE(sccu_spcr_fields)},
    {"TDMINI",      SCCU_TDMINI,        sccu_tdmini_fields,     ARRAY_SIZE(sccu_tdmini_fields)},
    {"TDMOUT",      SCCU_TDMOUT,        sccu_tdmout_fields,     ARRAY_SIZE(sccu_tdmout_fields)},
    {"SLPCTRL",     SCCU_SLPCTRL,       sccu_slpctrl_fields,    ARRAY_SIZE(sccu_slpctrl_fields)},
    {"REFIN",       SCCU_REFIN,         sccu_refin_fields,      ARRAY_SIZE(sccu_refin_fields)},
    {"REF",         SCCU_REF,           sccu_ref_fields,        ARRAY_SIZE(sccu_ref_fields)},
    {"NQTZ",        SCCU_NQTZ,          sccu_nqtz_fields,       ARRAY_SIZE(sccu_nqtz_fields)},
    {"SCCTRL",      SCCU_SCCTRL,        sccu_scctrl_fields,     ARRAY_SIZE(sccu_scctrl_fields)},
    {"WAIT",        SCCU_WAIT,          sccu_wait_fields,       ARRAY_SIZE(sccu_wait_fields)},
    {"HWWAKEUP",    SCCU_HWWAKEUP,      sccu_hwwakeup_fields,   ARRAY_SIZE(sccu_hwwakeup_fields)},
    {"SCCUCLKSTA",  SCCU_SCCUCLKSTA,    sccu_sccuclksta_fields, ARRAY_SIZE(sccu_sccuclksta_fields)},
    {"SCCUMSTA",    SCCU_SCCUMSTA,      sccu_sccumsta_fields,   ARRAY_SIZE(sccu_sccumsta_fields)},
    {"WAKE_SRC",    SCCU_WAKE_SRC,      sccu_wake_src_fields,   ARRAY_SIZE(sccu_wake_src_fields)},
    {"HWWUP_SRC",   SCCU_HWWUP_SRC,     sccu_hwwup_src_fields,  ARRAY_SIZE(sccu_hwwup_src_fields)},
};

const DebugRegs ifx_sccu_debug_regs = {
    .regs = sccu_regs,
    .count = ARRAY_SIZE(sccu_regs),
    .reg_size = 4,
    .addr_digits = 8,
};
