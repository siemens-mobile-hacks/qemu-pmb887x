#include "qemu/osdep.h"
#include "regs-v1.h"

static const DebugRegField i2cv1_clc_fields[] = {
    {"DISR",    MOD_CLC_DISR,   MOD_CLC_DISR_SHIFT, NULL,   0},
    {"DISS",    MOD_CLC_DISS,   MOD_CLC_DISS_SHIFT, NULL,   0},
    {"SPEN",    MOD_CLC_SPEN,   MOD_CLC_SPEN_SHIFT, NULL,   0},
    {"EDIS",    MOD_CLC_EDIS,   MOD_CLC_EDIS_SHIFT, NULL,   0},
    {"SBWE",    MOD_CLC_SBWE,   MOD_CLC_SBWE_SHIFT, NULL,   0},
    {"FSOE",    MOD_CLC_FSOE,   MOD_CLC_FSOE_SHIFT, NULL,   0},
    {"RMC",     MOD_CLC_RMC,    MOD_CLC_RMC_SHIFT,  NULL,   0},
};

static const DebugRegField i2cv1_pisel_fields[] = {
    {"SCL_IS0", I2Cv1_PISEL_SCL_IS0,    I2Cv1_PISEL_SCL_IS0_SHIFT,  NULL,   0},
    {"SCL_IS1", I2Cv1_PISEL_SCL_IS1,    I2Cv1_PISEL_SCL_IS1_SHIFT,  NULL,   0},
    {"SDA_IS0", I2Cv1_PISEL_SDA_IS0,    I2Cv1_PISEL_SDA_IS0_SHIFT,  NULL,   0},
    {"SDA_IS1", I2Cv1_PISEL_SDA_IS1,    I2Cv1_PISEL_SDA_IS1_SHIFT,  NULL,   0},
};

static const DebugRegField i2cv1_id_fields[] = {
    {"REV",     MOD_ID_REV,     MOD_ID_REV_SHIFT,       NULL,   0},
    {"32B",     MOD_ID_32B,     MOD_ID_32B_SHIFT,       NULL,   0},
    {"NUMBER",  MOD_ID_NUMBER,  MOD_ID_NUMBER_SHIFT,    NULL,   0},
};

static const DebugRegValue i2cv1_i2cv1_syscon_mod_values[] = {
    {"DISABLED",        I2Cv1_SYSCON_MOD_DISABLED},
    {"SLAVE",           I2Cv1_SYSCON_MOD_SLAVE},
    {"MASTER",          I2Cv1_SYSCON_MOD_MASTER},
    {"MULTI_MASTER",    I2Cv1_SYSCON_MOD_MULTI_MASTER},
};

static const DebugRegValue i2cv1_i2cv1_syscon_ci_values[] = {
    {"1",   I2Cv1_SYSCON_CI_1},
    {"2",   I2Cv1_SYSCON_CI_2},
    {"3",   I2Cv1_SYSCON_CI_3},
    {"4",   I2Cv1_SYSCON_CI_4},
};

static const DebugRegField i2cv1_syscon_fields[] = {
    {"ADR",     I2Cv1_SYSCON_ADR,       I2Cv1_SYSCON_ADR_SHIFT,     NULL,                           0},
    {"AL",      I2Cv1_SYSCON_AL,        I2Cv1_SYSCON_AL_SHIFT,      NULL,                           0},
    {"SLA",     I2Cv1_SYSCON_SLA,       I2Cv1_SYSCON_SLA_SHIFT,     NULL,                           0},
    {"LRB",     I2Cv1_SYSCON_LRB,       I2Cv1_SYSCON_LRB_SHIFT,     NULL,                           0},
    {"BB",      I2Cv1_SYSCON_BB,        I2Cv1_SYSCON_BB_SHIFT,      NULL,                           0},
    {"IRQD",    I2Cv1_SYSCON_IRQD,      I2Cv1_SYSCON_IRQD_SHIFT,    NULL,                           0},
    {"IRQP",    I2Cv1_SYSCON_IRQP,      I2Cv1_SYSCON_IRQP_SHIFT,    NULL,                           0},
    {"IRQE",    I2Cv1_SYSCON_IRQE,      I2Cv1_SYSCON_IRQE_SHIFT,    NULL,                           0},
    {"CO",      I2Cv1_SYSCON_CO,        I2Cv1_SYSCON_CO_SHIFT,      NULL,                           0},
    {"WM",      I2Cv1_SYSCON_WM,        I2Cv1_SYSCON_WM_SHIFT,      NULL,                           0},
    {"RMEN",    I2Cv1_SYSCON_RMEN,      I2Cv1_SYSCON_RMEN_SHIFT,    NULL,                           0},
    {"M10",     I2Cv1_SYSCON_M10,       I2Cv1_SYSCON_M10_SHIFT,     NULL,                           0},
    {"RSC",     I2Cv1_SYSCON_RSC,       I2Cv1_SYSCON_RSC_SHIFT,     NULL,                           0},
    {"MOD",     I2Cv1_SYSCON_MOD,       I2Cv1_SYSCON_MOD_SHIFT,     i2cv1_i2cv1_syscon_mod_values,  ARRAY_SIZE(i2cv1_i2cv1_syscon_mod_values)},
    {"BUM",     I2Cv1_SYSCON_BUM,       I2Cv1_SYSCON_BUM_SHIFT,     NULL,                           0},
    {"ACKDIS",  I2Cv1_SYSCON_ACKDIS,    I2Cv1_SYSCON_ACKDIS_SHIFT,  NULL,                           0},
    {"INT",     I2Cv1_SYSCON_INT,       I2Cv1_SYSCON_INT_SHIFT,     NULL,                           0},
    {"TRX",     I2Cv1_SYSCON_TRX,       I2Cv1_SYSCON_TRX_SHIFT,     NULL,                           0},
    {"IGE",     I2Cv1_SYSCON_IGE,       I2Cv1_SYSCON_IGE_SHIFT,     NULL,                           0},
    {"RM",      I2Cv1_SYSCON_RM,        I2Cv1_SYSCON_RM_SHIFT,      NULL,                           0},
    {"STP",     I2Cv1_SYSCON_STP,       I2Cv1_SYSCON_STP_SHIFT,     NULL,                           0},
    {"CI",      I2Cv1_SYSCON_CI,        I2Cv1_SYSCON_CI_SHIFT,      i2cv1_i2cv1_syscon_ci_values,   ARRAY_SIZE(i2cv1_i2cv1_syscon_ci_values)},
    {"WMEN",    I2Cv1_SYSCON_WMEN,      I2Cv1_SYSCON_WMEN_SHIFT,    NULL,                           0},
};

static const DebugRegValue i2cv1_i2cv1_buscon_prediv_values[] = {
    {"1",   I2Cv1_BUSCON_PREDIV_1},
    {"8",   I2Cv1_BUSCON_PREDIV_8},
    {"64",  I2Cv1_BUSCON_PREDIV_64},
};

static const DebugRegValue i2cv1_i2cv1_buscon_brpmod_values[] = {
    {"MODE0",   I2Cv1_BUSCON_BRPMOD_MODE0},
    {"MODE1",   I2Cv1_BUSCON_BRPMOD_MODE1},
};

static const DebugRegField i2cv1_buscon_fields[] = {
    {"SDAEN0",  I2Cv1_BUSCON_SDAEN0,    I2Cv1_BUSCON_SDAEN0_SHIFT,  NULL,                               0},
    {"SDAEN1",  I2Cv1_BUSCON_SDAEN1,    I2Cv1_BUSCON_SDAEN1_SHIFT,  NULL,                               0},
    {"SCLEN0",  I2Cv1_BUSCON_SCLEN0,    I2Cv1_BUSCON_SCLEN0_SHIFT,  NULL,                               0},
    {"SCLEN1",  I2Cv1_BUSCON_SCLEN1,    I2Cv1_BUSCON_SCLEN1_SHIFT,  NULL,                               0},
    {"BRP",     I2Cv1_BUSCON_BRP,       I2Cv1_BUSCON_BRP_SHIFT,     NULL,                               0},
    {"ICA",     I2Cv1_BUSCON_ICA,       I2Cv1_BUSCON_ICA_SHIFT,     NULL,                               0},
    {"PREDIV",  I2Cv1_BUSCON_PREDIV,    I2Cv1_BUSCON_PREDIV_SHIFT,  i2cv1_i2cv1_buscon_prediv_values,   ARRAY_SIZE(i2cv1_i2cv1_buscon_prediv_values)},
    {"BRPMOD",  I2Cv1_BUSCON_BRPMOD,    I2Cv1_BUSCON_BRPMOD_SHIFT,  i2cv1_i2cv1_buscon_brpmod_values,   ARRAY_SIZE(i2cv1_i2cv1_buscon_brpmod_values)},
};

static const DebugRegField i2cv1_rtb_fields[] = {
    {"BYTE0",   I2Cv1_RTB_BYTE0,    I2Cv1_RTB_BYTE0_SHIFT,  NULL,   0},
    {"BYTE1",   I2Cv1_RTB_BYTE1,    I2Cv1_RTB_BYTE1_SHIFT,  NULL,   0},
    {"BYTE2",   I2Cv1_RTB_BYTE2,    I2Cv1_RTB_BYTE2_SHIFT,  NULL,   0},
    {"BYTE3",   I2Cv1_RTB_BYTE3,    I2Cv1_RTB_BYTE3_SHIFT,  NULL,   0},
};

static const DebugRegField i2cv1_whbsyscon_fields[] = {
    {"CLRAL",       I2Cv1_WHBSYSCON_CLRAL,      I2Cv1_WHBSYSCON_CLRAL_SHIFT,        NULL,   0},
    {"SETAL",       I2Cv1_WHBSYSCON_SETAL,      I2Cv1_WHBSYSCON_SETAL_SHIFT,        NULL,   0},
    {"CLRIRQD",     I2Cv1_WHBSYSCON_CLRIRQD,    I2Cv1_WHBSYSCON_CLRIRQD_SHIFT,      NULL,   0},
    {"CLRIRQP",     I2Cv1_WHBSYSCON_CLRIRQP,    I2Cv1_WHBSYSCON_CLRIRQP_SHIFT,      NULL,   0},
    {"CLRIRQE",     I2Cv1_WHBSYSCON_CLRIRQE,    I2Cv1_WHBSYSCON_CLRIRQE_SHIFT,      NULL,   0},
    {"SETIRQD",     I2Cv1_WHBSYSCON_SETIRQD,    I2Cv1_WHBSYSCON_SETIRQD_SHIFT,      NULL,   0},
    {"SETIRQP",     I2Cv1_WHBSYSCON_SETIRQP,    I2Cv1_WHBSYSCON_SETIRQP_SHIFT,      NULL,   0},
    {"SETIRQE",     I2Cv1_WHBSYSCON_SETIRQE,    I2Cv1_WHBSYSCON_SETIRQE_SHIFT,      NULL,   0},
    {"CLRRMEN",     I2Cv1_WHBSYSCON_CLRRMEN,    I2Cv1_WHBSYSCON_CLRRMEN_SHIFT,      NULL,   0},
    {"SETRMEN",     I2Cv1_WHBSYSCON_SETRMEN,    I2Cv1_WHBSYSCON_SETRMEN_SHIFT,      NULL,   0},
    {"CLRRSC",      I2Cv1_WHBSYSCON_CLRRSC,     I2Cv1_WHBSYSCON_CLRRSC_SHIFT,       NULL,   0},
    {"SETRSC",      I2Cv1_WHBSYSCON_SETRSC,     I2Cv1_WHBSYSCON_SETRSC_SHIFT,       NULL,   0},
    {"CLRBUM",      I2Cv1_WHBSYSCON_CLRBUM,     I2Cv1_WHBSYSCON_CLRBUM_SHIFT,       NULL,   0},
    {"SETBUM",      I2Cv1_WHBSYSCON_SETBUM,     I2Cv1_WHBSYSCON_SETBUM_SHIFT,       NULL,   0},
    {"CLRACKDIS",   I2Cv1_WHBSYSCON_CLRACKDIS,  I2Cv1_WHBSYSCON_CLRACKDIS_SHIFT,    NULL,   0},
    {"SETACKDIS",   I2Cv1_WHBSYSCON_SETACKDIS,  I2Cv1_WHBSYSCON_SETACKDIS_SHIFT,    NULL,   0},
    {"CLRTRX",      I2Cv1_WHBSYSCON_CLRTRX,     I2Cv1_WHBSYSCON_CLRTRX_SHIFT,       NULL,   0},
    {"SETTRX",      I2Cv1_WHBSYSCON_SETTRX,     I2Cv1_WHBSYSCON_SETTRX_SHIFT,       NULL,   0},
    {"CLRSTP",      I2Cv1_WHBSYSCON_CLRSTP,     I2Cv1_WHBSYSCON_CLRSTP_SHIFT,       NULL,   0},
    {"SETSTP",      I2Cv1_WHBSYSCON_SETSTP,     I2Cv1_WHBSYSCON_SETSTP_SHIFT,       NULL,   0},
    {"CLRWMEN",     I2Cv1_WHBSYSCON_CLRWMEN,    I2Cv1_WHBSYSCON_CLRWMEN_SHIFT,      NULL,   0},
    {"SETWMEN",     I2Cv1_WHBSYSCON_SETWMEN,    I2Cv1_WHBSYSCON_SETWMEN_SHIFT,      NULL,   0},
};

static const DebugRegField i2cv1_end_src_fields[] = {
    {"SRPN",    MOD_SRC_SRPN,   MOD_SRC_SRPN_SHIFT, NULL,   0},
    {"TOS",     MOD_SRC_TOS,    MOD_SRC_TOS_SHIFT,  NULL,   0},
    {"SRE",     MOD_SRC_SRE,    MOD_SRC_SRE_SHIFT,  NULL,   0},
    {"SRR",     MOD_SRC_SRR,    MOD_SRC_SRR_SHIFT,  NULL,   0},
    {"CLRR",    MOD_SRC_CLRR,   MOD_SRC_CLRR_SHIFT, NULL,   0},
    {"SETR",    MOD_SRC_SETR,   MOD_SRC_SETR_SHIFT, NULL,   0},
};

static const DebugRegField i2cv1_proto_src_fields[] = {
    {"SRPN",    MOD_SRC_SRPN,   MOD_SRC_SRPN_SHIFT, NULL,   0},
    {"TOS",     MOD_SRC_TOS,    MOD_SRC_TOS_SHIFT,  NULL,   0},
    {"SRE",     MOD_SRC_SRE,    MOD_SRC_SRE_SHIFT,  NULL,   0},
    {"SRR",     MOD_SRC_SRR,    MOD_SRC_SRR_SHIFT,  NULL,   0},
    {"CLRR",    MOD_SRC_CLRR,   MOD_SRC_CLRR_SHIFT, NULL,   0},
    {"SETR",    MOD_SRC_SETR,   MOD_SRC_SETR_SHIFT, NULL,   0},
};

static const DebugRegField i2cv1_data_src_fields[] = {
    {"SRPN",    MOD_SRC_SRPN,   MOD_SRC_SRPN_SHIFT, NULL,   0},
    {"TOS",     MOD_SRC_TOS,    MOD_SRC_TOS_SHIFT,  NULL,   0},
    {"SRE",     MOD_SRC_SRE,    MOD_SRC_SRE_SHIFT,  NULL,   0},
    {"SRR",     MOD_SRC_SRR,    MOD_SRC_SRR_SHIFT,  NULL,   0},
    {"CLRR",    MOD_SRC_CLRR,   MOD_SRC_CLRR_SHIFT, NULL,   0},
    {"SETR",    MOD_SRC_SETR,   MOD_SRC_SETR_SHIFT, NULL,   0},
};

static const DebugReg i2cv1_regs[] = {
    {"CLC",         I2Cv1_CLC,          i2cv1_clc_fields,       ARRAY_SIZE(i2cv1_clc_fields)},
    {"PISEL",       I2Cv1_PISEL,        i2cv1_pisel_fields,     ARRAY_SIZE(i2cv1_pisel_fields)},
    {"ID",          I2Cv1_ID,           i2cv1_id_fields,        ARRAY_SIZE(i2cv1_id_fields)},
    {"SYSCON",      I2Cv1_SYSCON,       i2cv1_syscon_fields,    ARRAY_SIZE(i2cv1_syscon_fields)},
    {"BUSCON",      I2Cv1_BUSCON,       i2cv1_buscon_fields,    ARRAY_SIZE(i2cv1_buscon_fields)},
    {"RTB",         I2Cv1_RTB,          i2cv1_rtb_fields,       ARRAY_SIZE(i2cv1_rtb_fields)},
    {"WHBSYSCON",   I2Cv1_WHBSYSCON,    i2cv1_whbsyscon_fields, ARRAY_SIZE(i2cv1_whbsyscon_fields)},
    {"END_SRC",     I2Cv1_END_SRC,      i2cv1_end_src_fields,   ARRAY_SIZE(i2cv1_end_src_fields)},
    {"PROTO_SRC",   I2Cv1_PROTO_SRC,    i2cv1_proto_src_fields, ARRAY_SIZE(i2cv1_proto_src_fields)},
    {"DATA_SRC",    I2Cv1_DATA_SRC,     i2cv1_data_src_fields,  ARRAY_SIZE(i2cv1_data_src_fields)},
};

const DebugRegs ifx_i2cv1_debug_regs = {
    .regs = i2cv1_regs,
    .count = ARRAY_SIZE(i2cv1_regs),
    .reg_size = 4,
    .addr_digits = 8,
};
