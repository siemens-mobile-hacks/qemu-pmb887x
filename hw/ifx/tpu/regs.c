#include "qemu/osdep.h"
#include "regs.h"

static const DebugRegField tpu_clc_fields[] = {
    {"DISR",    MOD_CLC_DISR,   MOD_CLC_DISR_SHIFT, NULL,   0},
    {"DISS",    MOD_CLC_DISS,   MOD_CLC_DISS_SHIFT, NULL,   0},
    {"SPEN",    MOD_CLC_SPEN,   MOD_CLC_SPEN_SHIFT, NULL,   0},
    {"EDIS",    MOD_CLC_EDIS,   MOD_CLC_EDIS_SHIFT, NULL,   0},
    {"SBWE",    MOD_CLC_SBWE,   MOD_CLC_SBWE_SHIFT, NULL,   0},
    {"FSOE",    MOD_CLC_FSOE,   MOD_CLC_FSOE_SHIFT, NULL,   0},
    {"RMC",     MOD_CLC_RMC,    MOD_CLC_RMC_SHIFT,  NULL,   0},
};

static const DebugRegField tpu_id_fields[] = {
    {"REV",     MOD_ID_REV,     MOD_ID_REV_SHIFT,       NULL,   0},
    {"32B",     MOD_ID_32B,     MOD_ID_32B_SHIFT,       NULL,   0},
    {"NUMBER",  MOD_ID_NUMBER,  MOD_ID_NUMBER_SHIFT,    NULL,   0},
};

static const DebugRegValue tpu_tpu_rfcon1_stbsel_values[] = {
    {"ACTIVE_LOW",  TPU_RFCON1_STBSEL_ACTIVE_LOW},
    {"ACTIVE_HIGH", TPU_RFCON1_STBSEL_ACTIVE_HIGH},
};

static const DebugRegValue tpu_tpu_rfcon1_rfisscp_values[] = {
    {"IDLE_LOW_LEADING_RISE",   TPU_RFCON1_RFISSCP_IDLE_LOW_LEADING_RISE},
    {"IDLE_HIGH_LEADING_FALL",  TPU_RFCON1_RFISSCP_IDLE_HIGH_LEADING_FALL},
};

static const DebugRegValue tpu_tpu_rfcon1_ramtype_values[] = {
    {"1",   TPU_RFCON1_RAMTYPE_1},
    {"2",   TPU_RFCON1_RAMTYPE_2},
};

static const DebugRegField tpu_rfcon1_fields[] = {
    {"STBSEL",  TPU_RFCON1_STBSEL,  TPU_RFCON1_STBSEL_SHIFT,    tpu_tpu_rfcon1_stbsel_values,   ARRAY_SIZE(tpu_tpu_rfcon1_stbsel_values)},
    {"RFISSCP", TPU_RFCON1_RFISSCP, TPU_RFCON1_RFISSCP_SHIFT,   tpu_tpu_rfcon1_rfisscp_values,  ARRAY_SIZE(tpu_tpu_rfcon1_rfisscp_values)},
    {"RAMTYPE", TPU_RFCON1_RAMTYPE, TPU_RFCON1_RAMTYPE_SHIFT,   tpu_tpu_rfcon1_ramtype_values,  ARRAY_SIZE(tpu_tpu_rfcon1_ramtype_values)},
};

static const DebugRegValue tpu_tpu_rfcon2_sscbm_values[] = {
    {"2",   TPU_RFCON2_SSCBM_2},
    {"3",   TPU_RFCON2_SSCBM_3},
    {"4",   TPU_RFCON2_SSCBM_4},
    {"5",   TPU_RFCON2_SSCBM_5},
    {"6",   TPU_RFCON2_SSCBM_6},
    {"7",   TPU_RFCON2_SSCBM_7},
    {"8",   TPU_RFCON2_SSCBM_8},
    {"9",   TPU_RFCON2_SSCBM_9},
    {"10",  TPU_RFCON2_SSCBM_10},
    {"11",  TPU_RFCON2_SSCBM_11},
    {"12",  TPU_RFCON2_SSCBM_12},
    {"13",  TPU_RFCON2_SSCBM_13},
    {"14",  TPU_RFCON2_SSCBM_14},
    {"15",  TPU_RFCON2_SSCBM_15},
    {"16",  TPU_RFCON2_SSCBM_16},
};

static const DebugRegValue tpu_tpu_rfcon2_sschb_values[] = {
    {"LSB", TPU_RFCON2_SSCHB_LSB},
    {"MSB", TPU_RFCON2_SSCHB_MSB},
};

static const DebugRegValue tpu_tpu_rfcon2_sscpb_values[] = {
    {"LEADING_EDGE",    TPU_RFCON2_SSCPB_LEADING_EDGE},
    {"TRAILING_EDGE",   TPU_RFCON2_SSCPB_TRAILING_EDGE},
};

static const DebugRegValue tpu_tpu_rfcon2_sscsb_values[] = {
    {"RFSTR0",  TPU_RFCON2_SSCSB_RFSTR0},
    {"RFSTR1",  TPU_RFCON2_SSCSB_RFSTR1},
    {"RFSTR2",  TPU_RFCON2_SSCSB_RFSTR2},
    {"RFSTR3",  TPU_RFCON2_SSCSB_RFSTR3},
};

static const DebugRegValue tpu_tpu_rfcon2_sscfb_values[] = {
    {"6_50MHZ", TPU_RFCON2_SSCFB_6_50MHZ},
    {"3_25MHZ", TPU_RFCON2_SSCFB_3_25MHZ},
};

static const DebugRegField tpu_rfcon2_fields[] = {
    {"SSCBM",   TPU_RFCON2_SSCBM,   TPU_RFCON2_SSCBM_SHIFT, tpu_tpu_rfcon2_sscbm_values,    ARRAY_SIZE(tpu_tpu_rfcon2_sscbm_values)},
    {"SSCHB",   TPU_RFCON2_SSCHB,   TPU_RFCON2_SSCHB_SHIFT, tpu_tpu_rfcon2_sschb_values,    ARRAY_SIZE(tpu_tpu_rfcon2_sschb_values)},
    {"SSCPB",   TPU_RFCON2_SSCPB,   TPU_RFCON2_SSCPB_SHIFT, tpu_tpu_rfcon2_sscpb_values,    ARRAY_SIZE(tpu_tpu_rfcon2_sscpb_values)},
    {"SSCSB",   TPU_RFCON2_SSCSB,   TPU_RFCON2_SSCSB_SHIFT, tpu_tpu_rfcon2_sscsb_values,    ARRAY_SIZE(tpu_tpu_rfcon2_sscsb_values)},
    {"SSCFB",   TPU_RFCON2_SSCFB,   TPU_RFCON2_SSCFB_SHIFT, tpu_tpu_rfcon2_sscfb_values,    ARRAY_SIZE(tpu_tpu_rfcon2_sscfb_values)},
    {"SSCEN",   TPU_RFCON2_SSCEN,   TPU_RFCON2_SSCEN_SHIFT, NULL,                           0},
};

static const DebugRegField tpu_rfssctb_fields[] = {
    {"VALUE",   TPU_RFSSCTB_VALUE,  TPU_RFSSCTB_VALUE_SHIFT,    NULL,   0},
};

static const DebugRegField tpu_correction_fields[] = {
    {"VALUE",   TPU_CORRECTION_VALUE,   TPU_CORRECTION_VALUE_SHIFT, NULL,   0},
    {"CTRL",    TPU_CORRECTION_CTRL,    TPU_CORRECTION_CTRL_SHIFT,  NULL,   0},
};

static const DebugRegField tpu_overflow_fields[] = {
    {"VALUE",   TPU_OVERFLOW_VALUE, TPU_OVERFLOW_VALUE_SHIFT,   NULL,   0},
};

static const DebugRegField tpu_int_fields[] = {
    {"VALUE",   TPU_INT_VALUE,  TPU_INT_VALUE_SHIFT,    NULL,   0},
};

static const DebugRegField tpu_offset_fields[] = {
    {"VALUE",   TPU_OFFSET_VALUE,   TPU_OFFSET_VALUE_SHIFT, NULL,   0},
    {"CTRL",    TPU_OFFSET_CTRL,    TPU_OFFSET_CTRL_SHIFT,  NULL,   0},
};

static const DebugRegField tpu_skip_fields[] = {
    {"SKIPN",   TPU_SKIP_SKIPN, TPU_SKIP_SKIPN_SHIFT,   NULL,   0},
    {"SKIPC",   TPU_SKIP_SKIPC, TPU_SKIP_SKIPC_SHIFT,   NULL,   0},
};

static const DebugRegField tpu_counter_fields[] = {
    {"VALUE",   TPU_COUNTER_VALUE,  TPU_COUNTER_VALUE_SHIFT,    NULL,   0},
};

static const DebugRegField tpu_ceap_fields[] = {
    {"VALUE",   TPU_CEAP_VALUE, TPU_CEAP_VALUE_SHIFT,   NULL,   0},
};

static const DebugRegField tpu_eapt_fields[] = {
    {"VALUE",   TPU_EAPT_VALUE, TPU_EAPT_VALUE_SHIFT,   NULL,   0},
};

static const DebugRegField tpu_eapb_fields[] = {
    {"VALUE",   TPU_EAPB_VALUE, TPU_EAPB_VALUE_SHIFT,   NULL,   0},
};

static const DebugRegField tpu_param_fields[] = {
    {"TINI",    TPU_PARAM_TINI, TPU_PARAM_TINI_SHIFT,   NULL,   0},
    {"FDIS",    TPU_PARAM_FDIS, TPU_PARAM_FDIS_SHIFT,   NULL,   0},
};

static const DebugRegField tpu_gsmclk1_fields[] = {
    {"K",   TPU_GSMCLK1_K,  TPU_GSMCLK1_K_SHIFT,    NULL,   0},
};

static const DebugRegField tpu_gsmclk2_fields[] = {
    {"L",   TPU_GSMCLK2_L,  TPU_GSMCLK2_L_SHIFT,    NULL,   0},
};

static const DebugRegField tpu_gsmclk3_fields[] = {
    {"LOAD",    TPU_GSMCLK3_LOAD,   TPU_GSMCLK3_LOAD_SHIFT, NULL,   0},
    {"INIT",    TPU_GSMCLK3_INIT,   TPU_GSMCLK3_INIT_SHIFT, NULL,   0},
};

static const DebugRegField tpu_rfssc_src_fields[] = {
    {"SRPN",    MOD_SRC_SRPN,   MOD_SRC_SRPN_SHIFT, NULL,   0},
    {"TOS",     MOD_SRC_TOS,    MOD_SRC_TOS_SHIFT,  NULL,   0},
    {"SRE",     MOD_SRC_SRE,    MOD_SRC_SRE_SHIFT,  NULL,   0},
    {"SRR",     MOD_SRC_SRR,    MOD_SRC_SRR_SHIFT,  NULL,   0},
    {"CLRR",    MOD_SRC_CLRR,   MOD_SRC_CLRR_SHIFT, NULL,   0},
    {"SETR",    MOD_SRC_SETR,   MOD_SRC_SETR_SHIFT, NULL,   0},
};

static const DebugRegField tpu_gp_src_fields[] = {
    {"SRPN",    MOD_SRC_SRPN,   MOD_SRC_SRPN_SHIFT, NULL,   0},
    {"TOS",     MOD_SRC_TOS,    MOD_SRC_TOS_SHIFT,  NULL,   0},
    {"SRE",     MOD_SRC_SRE,    MOD_SRC_SRE_SHIFT,  NULL,   0},
    {"SRR",     MOD_SRC_SRR,    MOD_SRC_SRR_SHIFT,  NULL,   0},
    {"CLRR",    MOD_SRC_CLRR,   MOD_SRC_CLRR_SHIFT, NULL,   0},
    {"SETR",    MOD_SRC_SETR,   MOD_SRC_SETR_SHIFT, NULL,   0},
};

static const DebugRegField tpu_src_fields[] = {
    {"SRPN",    MOD_SRC_SRPN,   MOD_SRC_SRPN_SHIFT, NULL,   0},
    {"TOS",     MOD_SRC_TOS,    MOD_SRC_TOS_SHIFT,  NULL,   0},
    {"SRE",     MOD_SRC_SRE,    MOD_SRC_SRE_SHIFT,  NULL,   0},
    {"SRR",     MOD_SRC_SRR,    MOD_SRC_SRR_SHIFT,  NULL,   0},
    {"CLRR",    MOD_SRC_CLRR,   MOD_SRC_CLRR_SHIFT, NULL,   0},
    {"SETR",    MOD_SRC_SETR,   MOD_SRC_SETR_SHIFT, NULL,   0},
};

static const DebugReg tpu_regs[] = {
    {"CLC",         TPU_CLC,        tpu_clc_fields,         ARRAY_SIZE(tpu_clc_fields)},
    {"ID",          TPU_ID,         tpu_id_fields,          ARRAY_SIZE(tpu_id_fields)},
    {"RFCON1",      TPU_RFCON1,     tpu_rfcon1_fields,      ARRAY_SIZE(tpu_rfcon1_fields)},
    {"RFCON2",      TPU_RFCON2,     tpu_rfcon2_fields,      ARRAY_SIZE(tpu_rfcon2_fields)},
    {"RFSSCTB",     TPU_RFSSCTB,    tpu_rfssctb_fields,     ARRAY_SIZE(tpu_rfssctb_fields)},
    {"CORRECTION",  TPU_CORRECTION, tpu_correction_fields,  ARRAY_SIZE(tpu_correction_fields)},
    {"OVERFLOW",    TPU_OVERFLOW,   tpu_overflow_fields,    ARRAY_SIZE(tpu_overflow_fields)},
    {"INT0",        TPU_INT0,       tpu_int_fields,         ARRAY_SIZE(tpu_int_fields)},
    {"INT1",        TPU_INT1,       tpu_int_fields,         ARRAY_SIZE(tpu_int_fields)},
    {"OFFSET",      TPU_OFFSET,     tpu_offset_fields,      ARRAY_SIZE(tpu_offset_fields)},
    {"SKIP",        TPU_SKIP,       tpu_skip_fields,        ARRAY_SIZE(tpu_skip_fields)},
    {"COUNTER",     TPU_COUNTER,    tpu_counter_fields,     ARRAY_SIZE(tpu_counter_fields)},
    {"CEAP",        TPU_CEAP,       tpu_ceap_fields,        ARRAY_SIZE(tpu_ceap_fields)},
    {"EAPT",        TPU_EAPT,       tpu_eapt_fields,        ARRAY_SIZE(tpu_eapt_fields)},
    {"EAPB",        TPU_EAPB,       tpu_eapb_fields,        ARRAY_SIZE(tpu_eapb_fields)},
    {"TGER",        TPU_TGER,       NULL,                   0},
    {"PARAM",       TPU_PARAM,      tpu_param_fields,       ARRAY_SIZE(tpu_param_fields)},
    {"FADE",        TPU_FADE,       NULL,                   0},
    {"GSMCLK1",     TPU_GSMCLK1,    tpu_gsmclk1_fields,     ARRAY_SIZE(tpu_gsmclk1_fields)},
    {"GSMCLK2",     TPU_GSMCLK2,    tpu_gsmclk2_fields,     ARRAY_SIZE(tpu_gsmclk2_fields)},
    {"GSMCLK3",     TPU_GSMCLK3,    tpu_gsmclk3_fields,     ARRAY_SIZE(tpu_gsmclk3_fields)},
    {"UNK",         TPU_UNK,        NULL,                   0},
    {"RFSSC_SRC",   TPU_RFSSC_SRC,  tpu_rfssc_src_fields,   ARRAY_SIZE(tpu_rfssc_src_fields)},
    {"GP_SRC0",     TPU_GP_SRC0,    tpu_gp_src_fields,      ARRAY_SIZE(tpu_gp_src_fields)},
    {"GP_SRC1",     TPU_GP_SRC1,    tpu_gp_src_fields,      ARRAY_SIZE(tpu_gp_src_fields)},
    {"GP_SRC2",     TPU_GP_SRC2,    tpu_gp_src_fields,      ARRAY_SIZE(tpu_gp_src_fields)},
    {"GP_SRC3",     TPU_GP_SRC3,    tpu_gp_src_fields,      ARRAY_SIZE(tpu_gp_src_fields)},
    {"GP_SRC4",     TPU_GP_SRC4,    tpu_gp_src_fields,      ARRAY_SIZE(tpu_gp_src_fields)},
    {"SRC0",        TPU_SRC0,       tpu_src_fields,         ARRAY_SIZE(tpu_src_fields)},
    {"SRC1",        TPU_SRC1,       tpu_src_fields,         ARRAY_SIZE(tpu_src_fields)},
};

static const DebugRegion tpu_regions[] = {
    {"RAM", TPU_RAM_BASE,   0x1000},
};

const DebugRegs ifx_tpu_debug_regs = {
    .regs = tpu_regs,
    .count = ARRAY_SIZE(tpu_regs),
    .regions = tpu_regions,
    .regions_count = ARRAY_SIZE(tpu_regions),
    .reg_size = 4,
    .addr_digits = 8,
};
