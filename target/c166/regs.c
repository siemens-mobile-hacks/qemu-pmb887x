#include "qemu/osdep.h"
#include "regs.h"

static const DebugRegField c166_cpuid_fields[] = {
    {"REV",     C166_CPUID_REV,     C166_CPUID_REV_SHIFT,       NULL,   0},
    {"NUMBER",  C166_CPUID_NUMBER,  C166_CPUID_NUMBER_SHIFT,    NULL,   0},
};

static const DebugRegField c166_dpp_fields[] = {
    {"PN",  C166_DPP_PN,    C166_DPP_PN_SHIFT,  NULL,   0},
};

static const DebugRegField c166_csp_fields[] = {
    {"SEGNR",   C166_CSP_SEGNR, C166_CSP_SEGNR_SHIFT,   NULL,   0},
};

static const DebugRegField c166_cpucon1_fields[] = {
    {"ZCJ",     C166_CPUCON1_ZCJ,       C166_CPUCON1_ZCJ_SHIFT,     NULL,   0},
    {"BP",      C166_CPUCON1_BP,        C166_CPUCON1_BP_SHIFT,      NULL,   0},
    {"INTSCXT", C166_CPUCON1_INTSCXT,   C166_CPUCON1_INTSCXT_SHIFT, NULL,   0},
    {"SGTDIS",  C166_CPUCON1_SGTDIS,    C166_CPUCON1_SGTDIS_SHIFT,  NULL,   0},
    {"WDTCTL",  C166_CPUCON1_WDTCTL,    C166_CPUCON1_WDTCTL_SHIFT,  NULL,   0},
    {"VECSC",   C166_CPUCON1_VECSC,     C166_CPUCON1_VECSC_SHIFT,   NULL,   0},
};

static const DebugRegField c166_mdc_fields[] = {
    {"STEPS",   C166_MDC_STEPS, C166_MDC_STEPS_SHIFT,   NULL,   0},
    {"MDRIU",   C166_MDC_MDRIU, C166_MDC_MDRIU_SHIFT,   NULL,   0},
    {"FLAGS",   C166_MDC_FLAGS, C166_MDC_FLAGS_SHIFT,   NULL,   0},
};

static const DebugRegValue c166_c166_psw_bank_values[] = {
    {"GLOBAL",  C166_PSW_BANK_GLOBAL},
    {"LOCAL1",  C166_PSW_BANK_LOCAL1},
    {"LOCAL2",  C166_PSW_BANK_LOCAL2},
};

static const DebugRegField c166_psw_fields[] = {
    {"N",       C166_PSW_N,     C166_PSW_N_SHIFT,       NULL,                       0},
    {"C",       C166_PSW_C,     C166_PSW_C_SHIFT,       NULL,                       0},
    {"V",       C166_PSW_V,     C166_PSW_V_SHIFT,       NULL,                       0},
    {"Z",       C166_PSW_Z,     C166_PSW_Z_SHIFT,       NULL,                       0},
    {"E",       C166_PSW_E,     C166_PSW_E_SHIFT,       NULL,                       0},
    {"MULIP",   C166_PSW_MULIP, C166_PSW_MULIP_SHIFT,   NULL,                       0},
    {"USR0",    C166_PSW_USR0,  C166_PSW_USR0_SHIFT,    NULL,                       0},
    {"USR1",    C166_PSW_USR1,  C166_PSW_USR1_SHIFT,    NULL,                       0},
    {"BANK",    C166_PSW_BANK,  C166_PSW_BANK_SHIFT,    c166_c166_psw_bank_values,  ARRAY_SIZE(c166_c166_psw_bank_values)},
    {"HLDEN",   C166_PSW_HLDEN, C166_PSW_HLDEN_SHIFT,   NULL,                       0},
    {"IEN",     C166_PSW_IEN,   C166_PSW_IEN_SHIFT,     NULL,                       0},
    {"ILVL",    C166_PSW_ILVL,  C166_PSW_ILVL_SHIFT,    NULL,                       0},
};

static const DebugRegValue c166_c166_syscon_stksz_values[] = {
    {"WORDS256",    C166_SYSCON_STKSZ_WORDS256},
    {"WORDS128",    C166_SYSCON_STKSZ_WORDS128},
    {"WORDS64",     C166_SYSCON_STKSZ_WORDS64},
    {"WORDS32",     C166_SYSCON_STKSZ_WORDS32},
    {"WORDS512",    C166_SYSCON_STKSZ_WORDS512},
    {"LINEAR",      C166_SYSCON_STKSZ_LINEAR},
};

static const DebugRegField c166_syscon_fields[] = {
    {"VISIBLE", C166_SYSCON_VISIBLE,    C166_SYSCON_VISIBLE_SHIFT,  NULL,                           0},
    {"XPEN",    C166_SYSCON_XPEN,       C166_SYSCON_XPEN_SHIFT,     NULL,                           0},
    {"CSCFG",   C166_SYSCON_CSCFG,      C166_SYSCON_CSCFG_SHIFT,    NULL,                           0},
    {"WRCFG",   C166_SYSCON_WRCFG,      C166_SYSCON_WRCFG_SHIFT,    NULL,                           0},
    {"BYTDIS",  C166_SYSCON_BYTDIS,     C166_SYSCON_BYTDIS_SHIFT,   NULL,                           0},
    {"ROMEN",   C166_SYSCON_ROMEN,      C166_SYSCON_ROMEN_SHIFT,    NULL,                           0},
    {"SGTDIS",  C166_SYSCON_SGTDIS,     C166_SYSCON_SGTDIS_SHIFT,   NULL,                           0},
    {"ROMS1",   C166_SYSCON_ROMS1,      C166_SYSCON_ROMS1_SHIFT,    NULL,                           0},
    {"STKSZ",   C166_SYSCON_STKSZ,      C166_SYSCON_STKSZ_SHIFT,    c166_c166_syscon_stksz_values,  ARRAY_SIZE(c166_c166_syscon_stksz_values)},
};

static const DebugRegField c166_tfr_fields[] = {
    {"ILLBUS",  C166_TFR_ILLBUS,    C166_TFR_ILLBUS_SHIFT,  NULL,   0},
    {"ILLINA",  C166_TFR_ILLINA,    C166_TFR_ILLINA_SHIFT,  NULL,   0},
    {"ILLOPA",  C166_TFR_ILLOPA,    C166_TFR_ILLOPA_SHIFT,  NULL,   0},
    {"PRTFLT",  C166_TFR_PRTFLT,    C166_TFR_PRTFLT_SHIFT,  NULL,   0},
    {"UNDOPC",  C166_TFR_UNDOPC,    C166_TFR_UNDOPC_SHIFT,  NULL,   0},
    {"DEBTRAP", C166_TFR_DEBTRAP,   C166_TFR_DEBTRAP_SHIFT, NULL,   0},
    {"STKUF",   C166_TFR_STKUF,     C166_TFR_STKUF_SHIFT,   NULL,   0},
    {"STKOF",   C166_TFR_STKOF,     C166_TFR_STKOF_SHIFT,   NULL,   0},
    {"NMI",     C166_TFR_NMI,       C166_TFR_NMI_SHIFT,     NULL,   0},
};

static const DebugRegField c166_mrw_fields[] = {
    {"COUNT",   C166_MRW_COUNT, C166_MRW_COUNT_SHIFT,   NULL,   0},
};

static const DebugRegField c166_mcw_fields[] = {
    {"MS",  C166_MCW_MS,    C166_MCW_MS_SHIFT,  NULL,   0},
    {"MP",  C166_MCW_MP,    C166_MCW_MP_SHIFT,  NULL,   0},
};

static const DebugRegField c166_msw_fields[] = {
    {"MAE", C166_MSW_MAE,   C166_MSW_MAE_SHIFT, NULL,   0},
    {"MN",  C166_MSW_MN,    C166_MSW_MN_SHIFT,  NULL,   0},
    {"MZ",  C166_MSW_MZ,    C166_MSW_MZ_SHIFT,  NULL,   0},
    {"MC",  C166_MSW_MC,    C166_MSW_MC_SHIFT,  NULL,   0},
    {"MSV", C166_MSW_MSV,   C166_MSW_MSV_SHIFT, NULL,   0},
    {"ME",  C166_MSW_ME,    C166_MSW_ME_SHIFT,  NULL,   0},
    {"MSL", C166_MSW_MSL,   C166_MSW_MSL_SHIFT, NULL,   0},
    {"MV",  C166_MSW_MV,    C166_MSW_MV_SHIFT,  NULL,   0},
};

static const DebugReg c166_regs[] = {
    {"QX0",     C166_QX0,       NULL,                   0},
    {"QX1",     C166_QX1,       NULL,                   0},
    {"QR0",     C166_QR0,       NULL,                   0},
    {"QR1",     C166_QR1,       NULL,                   0},
    {"CPUID",   C166_CPUID,     c166_cpuid_fields,      ARRAY_SIZE(c166_cpuid_fields)},
    {"DPP0",    C166_DPP0,      c166_dpp_fields,        ARRAY_SIZE(c166_dpp_fields)},
    {"DPP1",    C166_DPP1,      c166_dpp_fields,        ARRAY_SIZE(c166_dpp_fields)},
    {"DPP2",    C166_DPP2,      c166_dpp_fields,        ARRAY_SIZE(c166_dpp_fields)},
    {"DPP3",    C166_DPP3,      c166_dpp_fields,        ARRAY_SIZE(c166_dpp_fields)},
    {"CSP",     C166_CSP,       c166_csp_fields,        ARRAY_SIZE(c166_csp_fields)},
    {"MDH",     C166_MDH,       NULL,                   0},
    {"MDL",     C166_MDL,       NULL,                   0},
    {"CP",      C166_CP,        NULL,                   0},
    {"SP",      C166_SP,        NULL,                   0},
    {"STKOV",   C166_STKOV,     NULL,                   0},
    {"STKUN",   C166_STKUN,     NULL,                   0},
    {"CPUCON1", C166_CPUCON1,   c166_cpucon1_fields,    ARRAY_SIZE(c166_cpucon1_fields)},
    {"CPUCON2", C166_CPUCON2,   NULL,                   0},
    {"MAL",     C166_MAL,       NULL,                   0},
    {"MAH",     C166_MAH,       NULL,                   0},
    {"IDX0",    C166_IDX0,      NULL,                   0},
    {"IDX1",    C166_IDX1,      NULL,                   0},
    {"MDC",     C166_MDC,       c166_mdc_fields,        ARRAY_SIZE(c166_mdc_fields)},
    {"PSW",     C166_PSW,       c166_psw_fields,        ARRAY_SIZE(c166_psw_fields)},
    {"SYSCON",  C166_SYSCON,    c166_syscon_fields,     ARRAY_SIZE(c166_syscon_fields)},
    {"ZEROS",   C166_ZEROS,     NULL,                   0},
    {"ONES",    C166_ONES,      NULL,                   0},
    {"TFR",     C166_TFR,       c166_tfr_fields,        ARRAY_SIZE(c166_tfr_fields)},
    {"MRW",     C166_MRW,       c166_mrw_fields,        ARRAY_SIZE(c166_mrw_fields)},
    {"MCW",     C166_MCW,       c166_mcw_fields,        ARRAY_SIZE(c166_mcw_fields)},
    {"MSW",     C166_MSW,       c166_msw_fields,        ARRAY_SIZE(c166_msw_fields)},
};

const DebugRegs c166_debug_regs = {
    .regs = c166_regs,
    .count = ARRAY_SIZE(c166_regs),
    .reg_size = 2,
    .addr_digits = 8,
};
