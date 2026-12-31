#include "qemu/osdep.h"
#include "regs-16.h"

static const DebugRegField tpu_id_fields[] = {
    {"REV",     MOD16_ID_REV,       MOD16_ID_REV_SHIFT,     NULL,   0},
    {"NUMBER",  MOD16_ID_NUMBER,    MOD16_ID_NUMBER_SHIFT,  NULL,   0},
};

static const DebugRegValue tpu_tpu_rfcon1_rfisscp_values[] = {
    {"IDLE_LOW",    TPU_RFCON1_RFISSCP_IDLE_LOW},
    {"IDLE_HIGH",   TPU_RFCON1_RFISSCP_IDLE_HIGH},
};

static const DebugRegValue tpu_tpu_rfcon1_ramtype_values[] = {
    {"1",   TPU_RFCON1_RAMTYPE_1},
    {"2",   TPU_RFCON1_RAMTYPE_2},
};

static const DebugRegField tpu_rfcon1_fields[] = {
    {"STBSEL",  TPU_RFCON1_STBSEL,  TPU_RFCON1_STBSEL_SHIFT,    NULL,                           0},
    {"RFISSCP", TPU_RFCON1_RFISSCP, TPU_RFCON1_RFISSCP_SHIFT,   tpu_tpu_rfcon1_rfisscp_values,  ARRAY_SIZE(tpu_tpu_rfcon1_rfisscp_values)},
    {"RAMTYPE", TPU_RFCON1_RAMTYPE, TPU_RFCON1_RAMTYPE_SHIFT,   tpu_tpu_rfcon1_ramtype_values,  ARRAY_SIZE(tpu_tpu_rfcon1_ramtype_values)},
};

static const DebugRegValue tpu_tpu_rfcon2_sschb_values[] = {
    {"LSB", TPU_RFCON2_SSCHB_LSB},
    {"MSB", TPU_RFCON2_SSCHB_MSB},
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
    {"SSCBM",   TPU_RFCON2_SSCBM,   TPU_RFCON2_SSCBM_SHIFT, NULL,                           0},
    {"SSCHB",   TPU_RFCON2_SSCHB,   TPU_RFCON2_SSCHB_SHIFT, tpu_tpu_rfcon2_sschb_values,    ARRAY_SIZE(tpu_tpu_rfcon2_sschb_values)},
    {"SSCPB",   TPU_RFCON2_SSCPB,   TPU_RFCON2_SSCPB_SHIFT, NULL,                           0},
    {"SSCSB",   TPU_RFCON2_SSCSB,   TPU_RFCON2_SSCSB_SHIFT, tpu_tpu_rfcon2_sscsb_values,    ARRAY_SIZE(tpu_tpu_rfcon2_sscsb_values)},
    {"SSCFB",   TPU_RFCON2_SSCFB,   TPU_RFCON2_SSCFB_SHIFT, tpu_tpu_rfcon2_sscfb_values,    ARRAY_SIZE(tpu_tpu_rfcon2_sscfb_values)},
    {"SSCEN",   TPU_RFCON2_SSCEN,   TPU_RFCON2_SSCEN_SHIFT, NULL,                           0},
};

static const DebugRegField tpu_tcor_fields[] = {
    {"TCOR",    TPU_TCOR_TCOR,  TPU_TCOR_TCOR_SHIFT,    NULL,   0},
    {"CTRL",    TPU_TCOR_CTRL,  TPU_TCOR_CTRL_SHIFT,    NULL,   0},
};

static const DebugRegField tpu_tovf_fields[] = {
    {"TOVF",    TPU_TOVF_TOVF,  TPU_TOVF_TOVF_SHIFT,    NULL,   0},
};

static const DebugRegField tpu_tint1_fields[] = {
    {"TINT",    TPU_TINT1_TINT, TPU_TINT1_TINT_SHIFT,   NULL,   0},
};

static const DebugRegField tpu_tint2_fields[] = {
    {"TINT",    TPU_TINT2_TINT, TPU_TINT2_TINT_SHIFT,   NULL,   0},
};

static const DebugRegField tpu_toffset_fields[] = {
    {"TCOFF",   TPU_TOFFSET_TCOFF,  TPU_TOFFSET_TCOFF_SHIFT,    NULL,   0},
    {"CTRL",    TPU_TOFFSET_CTRL,   TPU_TOFFSET_CTRL_SHIFT,     NULL,   0},
};

static const DebugRegField tpu_tfskip_fields[] = {
    {"SKIPN",   TPU_TFSKIP_SKIPN,   TPU_TFSKIP_SKIPN_SHIFT, NULL,   0},
    {"SKIPC",   TPU_TFSKIP_SKIPC,   TPU_TFSKIP_SKIPC_SHIFT, NULL,   0},
};

static const DebugRegField tpu_tclt_fields[] = {
    {"TCLT",    TPU_TCLT_TCLT,  TPU_TCLT_TCLT_SHIFT,    NULL,   0},
};

static const DebugRegField tpu_tceap_fields[] = {
    {"TCEAP",   TPU_TCEAP_TCEAP,    TPU_TCEAP_TCEAP_SHIFT,  NULL,   0},
};

static const DebugRegField tpu_teapt_fields[] = {
    {"TEAPT",   TPU_TEAPT_TEAPT,    TPU_TEAPT_TEAPT_SHIFT,  NULL,   0},
};

static const DebugRegField tpu_teapb_fields[] = {
    {"TEAPB",   TPU_TEAPB_TEAPB,    TPU_TEAPB_TEAPB_SHIFT,  NULL,   0},
};

static const DebugRegField tpu_tpara_fields[] = {
    {"TINI",    TPU_TPARA_TINI, TPU_TPARA_TINI_SHIFT,   NULL,   0},
    {"FDIS",    TPU_TPARA_FDIS, TPU_TPARA_FDIS_SHIFT,   NULL,   0},
};

static const DebugRegField tpu_tfade2_fields[] = {
    {"TFADE",   TPU_TFADE2_TFADE,   TPU_TFADE2_TFADE_SHIFT, NULL,   0},
};

static const DebugRegField tpu_gsmclk1t_fields[] = {
    {"K",   TPU_GSMCLK1T_K, TPU_GSMCLK1T_K_SHIFT,   NULL,   0},
};

static const DebugRegField tpu_gsmclk2t_fields[] = {
    {"L",   TPU_GSMCLK2T_L, TPU_GSMCLK2T_L_SHIFT,   NULL,   0},
};

static const DebugRegField tpu_gsmclk3_fields[] = {
    {"LOAD",    TPU_GSMCLK3_LOAD,   TPU_GSMCLK3_LOAD_SHIFT, NULL,   0},
    {"INIT",    TPU_GSMCLK3_INIT,   TPU_GSMCLK3_INIT_SHIFT, NULL,   0},
};

static const DebugReg tpu_regs[] = {
    {"ID",          TPU_ID,         tpu_id_fields,          ARRAY_SIZE(tpu_id_fields)},
    {"RFCON1",      TPU_RFCON1,     tpu_rfcon1_fields,      ARRAY_SIZE(tpu_rfcon1_fields)},
    {"RFCON2",      TPU_RFCON2,     tpu_rfcon2_fields,      ARRAY_SIZE(tpu_rfcon2_fields)},
    {"RFSSCTB",     TPU_RFSSCTB,    NULL,                   0},
    {"TCOR",        TPU_TCOR,       tpu_tcor_fields,        ARRAY_SIZE(tpu_tcor_fields)},
    {"TOVF",        TPU_TOVF,       tpu_tovf_fields,        ARRAY_SIZE(tpu_tovf_fields)},
    {"TINT1",       TPU_TINT1,      tpu_tint1_fields,       ARRAY_SIZE(tpu_tint1_fields)},
    {"TINT2",       TPU_TINT2,      tpu_tint2_fields,       ARRAY_SIZE(tpu_tint2_fields)},
    {"TOFFSET",     TPU_TOFFSET,    tpu_toffset_fields,     ARRAY_SIZE(tpu_toffset_fields)},
    {"TFSKIP",      TPU_TFSKIP,     tpu_tfskip_fields,      ARRAY_SIZE(tpu_tfskip_fields)},
    {"TCLT",        TPU_TCLT,       tpu_tclt_fields,        ARRAY_SIZE(tpu_tclt_fields)},
    {"TCEAP",       TPU_TCEAP,      tpu_tceap_fields,       ARRAY_SIZE(tpu_tceap_fields)},
    {"TEAPT",       TPU_TEAPT,      tpu_teapt_fields,       ARRAY_SIZE(tpu_teapt_fields)},
    {"TEAPB",       TPU_TEAPB,      tpu_teapb_fields,       ARRAY_SIZE(tpu_teapb_fields)},
    {"TGERB",       TPU_TGERB,      NULL,                   0},
    {"TGERT",       TPU_TGERT,      NULL,                   0},
    {"TPARA",       TPU_TPARA,      tpu_tpara_fields,       ARRAY_SIZE(tpu_tpara_fields)},
    {"TFADE1",      TPU_TFADE1,     NULL,                   0},
    {"TFADE2",      TPU_TFADE2,     tpu_tfade2_fields,      ARRAY_SIZE(tpu_tfade2_fields)},
    {"GSMCLK1B",    TPU_GSMCLK1B,   NULL,                   0},
    {"GSMCLK1T",    TPU_GSMCLK1T,   tpu_gsmclk1t_fields,    ARRAY_SIZE(tpu_gsmclk1t_fields)},
    {"GSMCLK2B",    TPU_GSMCLK2B,   NULL,                   0},
    {"GSMCLK2T",    TPU_GSMCLK2T,   tpu_gsmclk2t_fields,    ARRAY_SIZE(tpu_gsmclk2t_fields)},
    {"GSMCLK3",     TPU_GSMCLK3,    tpu_gsmclk3_fields,     ARRAY_SIZE(tpu_gsmclk3_fields)},
};

static const DebugRegion tpu_regions[] = {
    {"RFRAM",   TPU_RFRAM_BASE, 0x380},
    {"RAM",     TPU_RAM_BASE,   0x400},
};

const DebugRegs ifx_tpu_16_debug_regs = {
    .regs = tpu_regs,
    .count = ARRAY_SIZE(tpu_regs),
    .regions = tpu_regions,
    .regions_count = ARRAY_SIZE(tpu_regions),
    .reg_size = 2,
    .addr_digits = 8,
};
