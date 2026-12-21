#include "qemu/osdep.h"
#include "regs-v2.h"

static const DebugRegField i2cv2_clc_fields[] = {
    {"DISR",    MOD_CLC_DISR,   MOD_CLC_DISR_SHIFT, NULL,   0},
    {"DISS",    MOD_CLC_DISS,   MOD_CLC_DISS_SHIFT, NULL,   0},
    {"SPEN",    MOD_CLC_SPEN,   MOD_CLC_SPEN_SHIFT, NULL,   0},
    {"EDIS",    MOD_CLC_EDIS,   MOD_CLC_EDIS_SHIFT, NULL,   0},
    {"SBWE",    MOD_CLC_SBWE,   MOD_CLC_SBWE_SHIFT, NULL,   0},
    {"FSOE",    MOD_CLC_FSOE,   MOD_CLC_FSOE_SHIFT, NULL,   0},
    {"RMC",     MOD_CLC_RMC,    MOD_CLC_RMC_SHIFT,  NULL,   0},
};

static const DebugRegField i2cv2_id_fields[] = {
    {"REV",     MOD_ID_REV,     MOD_ID_REV_SHIFT,       NULL,   0},
    {"32B",     MOD_ID_32B,     MOD_ID_32B_SHIFT,       NULL,   0},
    {"NUMBER",  MOD_ID_NUMBER,  MOD_ID_NUMBER_SHIFT,    NULL,   0},
};

static const DebugRegField i2cv2_runctrl_fields[] = {
    {"RUN", I2Cv2_RUNCTRL_RUN,  I2Cv2_RUNCTRL_RUN_SHIFT,    NULL,   0},
};

static const DebugRegField i2cv2_enddctrl_fields[] = {
    {"SETRSC",  I2Cv2_ENDDCTRL_SETRSC,  I2Cv2_ENDDCTRL_SETRSC_SHIFT,    NULL,   0},
    {"SETEND",  I2Cv2_ENDDCTRL_SETEND,  I2Cv2_ENDDCTRL_SETEND_SHIFT,    NULL,   0},
};

static const DebugRegField i2cv2_fdivcfg_fields[] = {
    {"DEC", I2Cv2_FDIVCFG_DEC,  I2Cv2_FDIVCFG_DEC_SHIFT,    NULL,   0},
    {"INC", I2Cv2_FDIVCFG_INC,  I2Cv2_FDIVCFG_INC_SHIFT,    NULL,   0},
};

static const DebugRegField i2cv2_fdivhighcfg_fields[] = {
    {"DEC", I2Cv2_FDIVHIGHCFG_DEC,  I2Cv2_FDIVHIGHCFG_DEC_SHIFT,    NULL,   0},
    {"INC", I2Cv2_FDIVHIGHCFG_INC,  I2Cv2_FDIVHIGHCFG_INC_SHIFT,    NULL,   0},
};

static const DebugRegField i2cv2_addrcfg_fields[] = {
    {"ADR",     I2Cv2_ADDRCFG_ADR,  I2Cv2_ADDRCFG_ADR_SHIFT,    NULL,   0},
    {"TBAM",    I2Cv2_ADDRCFG_TBAM, I2Cv2_ADDRCFG_TBAM_SHIFT,   NULL,   0},
    {"GCE",     I2Cv2_ADDRCFG_GCE,  I2Cv2_ADDRCFG_GCE_SHIFT,    NULL,   0},
    {"MCE",     I2Cv2_ADDRCFG_MCE,  I2Cv2_ADDRCFG_MCE_SHIFT,    NULL,   0},
    {"MnS",     I2Cv2_ADDRCFG_MnS,  I2Cv2_ADDRCFG_MnS_SHIFT,    NULL,   0},
    {"SONA",    I2Cv2_ADDRCFG_SONA, I2Cv2_ADDRCFG_SONA_SHIFT,   NULL,   0},
    {"SOPE",    I2Cv2_ADDRCFG_SOPE, I2Cv2_ADDRCFG_SOPE_SHIFT,   NULL,   0},
};

static const DebugRegValue i2cv2_i2cv2_busstat_bs_values[] = {
    {"FREE",                I2Cv2_BUSSTAT_BS_FREE},
    {"BUSY_OTHER_MASTER",   I2Cv2_BUSSTAT_BS_BUSY_OTHER_MASTER},
    {"BUSY_MASTER",         I2Cv2_BUSSTAT_BS_BUSY_MASTER},
    {"BUSY_SLAVE",          I2Cv2_BUSSTAT_BS_BUSY_SLAVE},
};

static const DebugRegField i2cv2_busstat_fields[] = {
    {"BS",  I2Cv2_BUSSTAT_BS,   I2Cv2_BUSSTAT_BS_SHIFT,     i2cv2_i2cv2_busstat_bs_values,  ARRAY_SIZE(i2cv2_i2cv2_busstat_bs_values)},
    {"RnW", I2Cv2_BUSSTAT_RnW,  I2Cv2_BUSSTAT_RnW_SHIFT,    NULL,                           0},
};

static const DebugRegValue i2cv2_i2cv2_fifocfg_rxbs_values[] = {
    {"1_WORD",  I2Cv2_FIFOCFG_RXBS_1_WORD},
    {"2_WORD",  I2Cv2_FIFOCFG_RXBS_2_WORD},
    {"4_WORD",  I2Cv2_FIFOCFG_RXBS_4_WORD},
};

static const DebugRegValue i2cv2_i2cv2_fifocfg_txbs_values[] = {
    {"1_WORD",  I2Cv2_FIFOCFG_TXBS_1_WORD},
    {"2_WORD",  I2Cv2_FIFOCFG_TXBS_2_WORD},
    {"4_WORD",  I2Cv2_FIFOCFG_TXBS_4_WORD},
};

static const DebugRegValue i2cv2_i2cv2_fifocfg_rxfa_values[] = {
    {"1",   I2Cv2_FIFOCFG_RXFA_1},
    {"2",   I2Cv2_FIFOCFG_RXFA_2},
    {"4",   I2Cv2_FIFOCFG_RXFA_4},
};

static const DebugRegValue i2cv2_i2cv2_fifocfg_txfa_values[] = {
    {"1",   I2Cv2_FIFOCFG_TXFA_1},
    {"2",   I2Cv2_FIFOCFG_TXFA_2},
    {"4",   I2Cv2_FIFOCFG_TXFA_4},
};

static const DebugRegField i2cv2_fifocfg_fields[] = {
    {"RXBS",    I2Cv2_FIFOCFG_RXBS, I2Cv2_FIFOCFG_RXBS_SHIFT,   i2cv2_i2cv2_fifocfg_rxbs_values,    ARRAY_SIZE(i2cv2_i2cv2_fifocfg_rxbs_values)},
    {"TXBS",    I2Cv2_FIFOCFG_TXBS, I2Cv2_FIFOCFG_TXBS_SHIFT,   i2cv2_i2cv2_fifocfg_txbs_values,    ARRAY_SIZE(i2cv2_i2cv2_fifocfg_txbs_values)},
    {"RXFA",    I2Cv2_FIFOCFG_RXFA, I2Cv2_FIFOCFG_RXFA_SHIFT,   i2cv2_i2cv2_fifocfg_rxfa_values,    ARRAY_SIZE(i2cv2_i2cv2_fifocfg_rxfa_values)},
    {"TXFA",    I2Cv2_FIFOCFG_TXFA, I2Cv2_FIFOCFG_TXFA_SHIFT,   i2cv2_i2cv2_fifocfg_txfa_values,    ARRAY_SIZE(i2cv2_i2cv2_fifocfg_txfa_values)},
    {"RXFC",    I2Cv2_FIFOCFG_RXFC, I2Cv2_FIFOCFG_RXFC_SHIFT,   NULL,                               0},
    {"TXFC",    I2Cv2_FIFOCFG_TXFC, I2Cv2_FIFOCFG_TXFC_SHIFT,   NULL,                               0},
};

static const DebugRegField i2cv2_mrpsctrl_fields[] = {
    {"MRPS",    I2Cv2_MRPSCTRL_MRPS,    I2Cv2_MRPSCTRL_MRPS_SHIFT,  NULL,   0},
};

static const DebugRegField i2cv2_rpsstat_fields[] = {
    {"RPS", I2Cv2_RPSSTAT_RPS,  I2Cv2_RPSSTAT_RPS_SHIFT,    NULL,   0},
};

static const DebugRegField i2cv2_tpsctrl_fields[] = {
    {"TPS", I2Cv2_TPSCTRL_TPS,  I2Cv2_TPSCTRL_TPS_SHIFT,    NULL,   0},
};

static const DebugRegField i2cv2_ffsstat_fields[] = {
    {"FFS", I2Cv2_FFSSTAT_FFS,  I2Cv2_FFSSTAT_FFS_SHIFT,    NULL,   0},
};

static const DebugRegField i2cv2_timcfg_fields[] = {
    {"SDA_DEL_HD_DAT",      I2Cv2_TIMCFG_SDA_DEL_HD_DAT,    I2Cv2_TIMCFG_SDA_DEL_HD_DAT_SHIFT,      NULL,   0},
    {"HS_SDA_DEL_HD_DAT",   I2Cv2_TIMCFG_HS_SDA_DEL_HD_DAT, I2Cv2_TIMCFG_HS_SDA_DEL_HD_DAT_SHIFT,   NULL,   0},
    {"SCL_DEL_HD_STA",      I2Cv2_TIMCFG_SCL_DEL_HD_STA,    I2Cv2_TIMCFG_SCL_DEL_HD_STA_SHIFT,      NULL,   0},
    {"EN_SCL_LOW_LEN",      I2Cv2_TIMCFG_EN_SCL_LOW_LEN,    I2Cv2_TIMCFG_EN_SCL_LOW_LEN_SHIFT,      NULL,   0},
    {"FS_SCL_LOW",          I2Cv2_TIMCFG_FS_SCL_LOW,        I2Cv2_TIMCFG_FS_SCL_LOW_SHIFT,          NULL,   0},
    {"HS_SDA_DEL",          I2Cv2_TIMCFG_HS_SDA_DEL,        I2Cv2_TIMCFG_HS_SDA_DEL_SHIFT,          NULL,   0},
    {"SCL_LOW_LEN",         I2Cv2_TIMCFG_SCL_LOW_LEN,       I2Cv2_TIMCFG_SCL_LOW_LEN_SHIFT,         NULL,   0},
};

static const DebugRegField i2cv2_errirqsm_fields[] = {
    {"RXF_UFL", I2Cv2_ERRIRQSM_RXF_UFL, I2Cv2_ERRIRQSM_RXF_UFL_SHIFT,   NULL,   0},
    {"RXF_OFL", I2Cv2_ERRIRQSM_RXF_OFL, I2Cv2_ERRIRQSM_RXF_OFL_SHIFT,   NULL,   0},
    {"TXF_UFL", I2Cv2_ERRIRQSM_TXF_UFL, I2Cv2_ERRIRQSM_TXF_UFL_SHIFT,   NULL,   0},
    {"TXF_OFL", I2Cv2_ERRIRQSM_TXF_OFL, I2Cv2_ERRIRQSM_TXF_OFL_SHIFT,   NULL,   0},
};

static const DebugRegField i2cv2_errirqss_fields[] = {
    {"RXF_UFL", I2Cv2_ERRIRQSS_RXF_UFL, I2Cv2_ERRIRQSS_RXF_UFL_SHIFT,   NULL,   0},
    {"RXF_OFL", I2Cv2_ERRIRQSS_RXF_OFL, I2Cv2_ERRIRQSS_RXF_OFL_SHIFT,   NULL,   0},
    {"TXF_UFL", I2Cv2_ERRIRQSS_TXF_UFL, I2Cv2_ERRIRQSS_TXF_UFL_SHIFT,   NULL,   0},
    {"TXF_OFL", I2Cv2_ERRIRQSS_TXF_OFL, I2Cv2_ERRIRQSS_TXF_OFL_SHIFT,   NULL,   0},
};

static const DebugRegField i2cv2_errirqsc_fields[] = {
    {"RXF_UFL", I2Cv2_ERRIRQSC_RXF_UFL, I2Cv2_ERRIRQSC_RXF_UFL_SHIFT,   NULL,   0},
    {"RXF_OFL", I2Cv2_ERRIRQSC_RXF_OFL, I2Cv2_ERRIRQSC_RXF_OFL_SHIFT,   NULL,   0},
    {"TXF_UFL", I2Cv2_ERRIRQSC_TXF_UFL, I2Cv2_ERRIRQSC_TXF_UFL_SHIFT,   NULL,   0},
    {"TXF_OFL", I2Cv2_ERRIRQSC_TXF_OFL, I2Cv2_ERRIRQSC_TXF_OFL_SHIFT,   NULL,   0},
};

static const DebugRegField i2cv2_pirqsm_fields[] = {
    {"AM",      I2Cv2_PIRQSM_AM,        I2Cv2_PIRQSM_AM_SHIFT,      NULL,   0},
    {"GC",      I2Cv2_PIRQSM_GC,        I2Cv2_PIRQSM_GC_SHIFT,      NULL,   0},
    {"MC",      I2Cv2_PIRQSM_MC,        I2Cv2_PIRQSM_MC_SHIFT,      NULL,   0},
    {"AL",      I2Cv2_PIRQSM_AL,        I2Cv2_PIRQSM_AL_SHIFT,      NULL,   0},
    {"NACK",    I2Cv2_PIRQSM_NACK,      I2Cv2_PIRQSM_NACK_SHIFT,    NULL,   0},
    {"TX_END",  I2Cv2_PIRQSM_TX_END,    I2Cv2_PIRQSM_TX_END_SHIFT,  NULL,   0},
    {"RX",      I2Cv2_PIRQSM_RX,        I2Cv2_PIRQSM_RX_SHIFT,      NULL,   0},
};

static const DebugRegField i2cv2_pirqss_fields[] = {
    {"AM",      I2Cv2_PIRQSS_AM,        I2Cv2_PIRQSS_AM_SHIFT,      NULL,   0},
    {"GC",      I2Cv2_PIRQSS_GC,        I2Cv2_PIRQSS_GC_SHIFT,      NULL,   0},
    {"MC",      I2Cv2_PIRQSS_MC,        I2Cv2_PIRQSS_MC_SHIFT,      NULL,   0},
    {"AL",      I2Cv2_PIRQSS_AL,        I2Cv2_PIRQSS_AL_SHIFT,      NULL,   0},
    {"NACK",    I2Cv2_PIRQSS_NACK,      I2Cv2_PIRQSS_NACK_SHIFT,    NULL,   0},
    {"TX_END",  I2Cv2_PIRQSS_TX_END,    I2Cv2_PIRQSS_TX_END_SHIFT,  NULL,   0},
    {"RX",      I2Cv2_PIRQSS_RX,        I2Cv2_PIRQSS_RX_SHIFT,      NULL,   0},
};

static const DebugRegField i2cv2_pirqsc_fields[] = {
    {"AM",      I2Cv2_PIRQSC_AM,        I2Cv2_PIRQSC_AM_SHIFT,      NULL,   0},
    {"GC",      I2Cv2_PIRQSC_GC,        I2Cv2_PIRQSC_GC_SHIFT,      NULL,   0},
    {"MC",      I2Cv2_PIRQSC_MC,        I2Cv2_PIRQSC_MC_SHIFT,      NULL,   0},
    {"AL",      I2Cv2_PIRQSC_AL,        I2Cv2_PIRQSC_AL_SHIFT,      NULL,   0},
    {"NACK",    I2Cv2_PIRQSC_NACK,      I2Cv2_PIRQSC_NACK_SHIFT,    NULL,   0},
    {"TX_END",  I2Cv2_PIRQSC_TX_END,    I2Cv2_PIRQSC_TX_END_SHIFT,  NULL,   0},
    {"RX",      I2Cv2_PIRQSC_RX,        I2Cv2_PIRQSC_RX_SHIFT,      NULL,   0},
};

static const DebugRegField i2cv2_ris_fields[] = {
    {"LSREQ_INT",   I2Cv2_RIS_LSREQ_INT,    I2Cv2_RIS_LSREQ_INT_SHIFT,      NULL,   0},
    {"SREQ_INT",    I2Cv2_RIS_SREQ_INT,     I2Cv2_RIS_SREQ_INT_SHIFT,       NULL,   0},
    {"LBREQ_INT",   I2Cv2_RIS_LBREQ_INT,    I2Cv2_RIS_LBREQ_INT_SHIFT,      NULL,   0},
    {"BREQ_INT",    I2Cv2_RIS_BREQ_INT,     I2Cv2_RIS_BREQ_INT_SHIFT,       NULL,   0},
    {"I2C_ERR_INT", I2Cv2_RIS_I2C_ERR_INT,  I2Cv2_RIS_I2C_ERR_INT_SHIFT,    NULL,   0},
    {"I2C_P_INT",   I2Cv2_RIS_I2C_P_INT,    I2Cv2_RIS_I2C_P_INT_SHIFT,      NULL,   0},
};

static const DebugRegField i2cv2_imsc_fields[] = {
    {"LSREQ_INT",   I2Cv2_IMSC_LSREQ_INT,   I2Cv2_IMSC_LSREQ_INT_SHIFT,     NULL,   0},
    {"SREQ_INT",    I2Cv2_IMSC_SREQ_INT,    I2Cv2_IMSC_SREQ_INT_SHIFT,      NULL,   0},
    {"LBREQ_INT",   I2Cv2_IMSC_LBREQ_INT,   I2Cv2_IMSC_LBREQ_INT_SHIFT,     NULL,   0},
    {"BREQ_INT",    I2Cv2_IMSC_BREQ_INT,    I2Cv2_IMSC_BREQ_INT_SHIFT,      NULL,   0},
    {"I2C_ERR_INT", I2Cv2_IMSC_I2C_ERR_INT, I2Cv2_IMSC_I2C_ERR_INT_SHIFT,   NULL,   0},
    {"I2C_P_INT",   I2Cv2_IMSC_I2C_P_INT,   I2Cv2_IMSC_I2C_P_INT_SHIFT,     NULL,   0},
};

static const DebugRegField i2cv2_mis_fields[] = {
    {"LSREQ_INT",   I2Cv2_MIS_LSREQ_INT,    I2Cv2_MIS_LSREQ_INT_SHIFT,      NULL,   0},
    {"SREQ_INT",    I2Cv2_MIS_SREQ_INT,     I2Cv2_MIS_SREQ_INT_SHIFT,       NULL,   0},
    {"LBREQ_INT",   I2Cv2_MIS_LBREQ_INT,    I2Cv2_MIS_LBREQ_INT_SHIFT,      NULL,   0},
    {"BREQ_INT",    I2Cv2_MIS_BREQ_INT,     I2Cv2_MIS_BREQ_INT_SHIFT,       NULL,   0},
    {"I2C_ERR_INT", I2Cv2_MIS_I2C_ERR_INT,  I2Cv2_MIS_I2C_ERR_INT_SHIFT,    NULL,   0},
    {"I2C_P_INT",   I2Cv2_MIS_I2C_P_INT,    I2Cv2_MIS_I2C_P_INT_SHIFT,      NULL,   0},
};

static const DebugRegField i2cv2_icr_fields[] = {
    {"LSREQ_INT",   I2Cv2_ICR_LSREQ_INT,    I2Cv2_ICR_LSREQ_INT_SHIFT,      NULL,   0},
    {"SREQ_INT",    I2Cv2_ICR_SREQ_INT,     I2Cv2_ICR_SREQ_INT_SHIFT,       NULL,   0},
    {"LBREQ_INT",   I2Cv2_ICR_LBREQ_INT,    I2Cv2_ICR_LBREQ_INT_SHIFT,      NULL,   0},
    {"BREQ_INT",    I2Cv2_ICR_BREQ_INT,     I2Cv2_ICR_BREQ_INT_SHIFT,       NULL,   0},
    {"I2C_ERR_INT", I2Cv2_ICR_I2C_ERR_INT,  I2Cv2_ICR_I2C_ERR_INT_SHIFT,    NULL,   0},
    {"I2C_P_INT",   I2Cv2_ICR_I2C_P_INT,    I2Cv2_ICR_I2C_P_INT_SHIFT,      NULL,   0},
};

static const DebugRegField i2cv2_isr_fields[] = {
    {"LSREQ_INT",   I2Cv2_ISR_LSREQ_INT,    I2Cv2_ISR_LSREQ_INT_SHIFT,      NULL,   0},
    {"SREQ_INT",    I2Cv2_ISR_SREQ_INT,     I2Cv2_ISR_SREQ_INT_SHIFT,       NULL,   0},
    {"LBREQ_INT",   I2Cv2_ISR_LBREQ_INT,    I2Cv2_ISR_LBREQ_INT_SHIFT,      NULL,   0},
    {"BREQ_INT",    I2Cv2_ISR_BREQ_INT,     I2Cv2_ISR_BREQ_INT_SHIFT,       NULL,   0},
    {"I2C_ERR_INT", I2Cv2_ISR_I2C_ERR_INT,  I2Cv2_ISR_I2C_ERR_INT_SHIFT,    NULL,   0},
    {"I2C_P_INT",   I2Cv2_ISR_I2C_P_INT,    I2Cv2_ISR_I2C_P_INT_SHIFT,      NULL,   0},
};

static const DebugRegField i2cv2_dmae_fields[] = {
    {"LSREQ_INT",   I2Cv2_DMAE_LSREQ_INT,   I2Cv2_DMAE_LSREQ_INT_SHIFT, NULL,   0},
    {"SREQ_INT",    I2Cv2_DMAE_SREQ_INT,    I2Cv2_DMAE_SREQ_INT_SHIFT,  NULL,   0},
    {"LBREQ_INT",   I2Cv2_DMAE_LBREQ_INT,   I2Cv2_DMAE_LBREQ_INT_SHIFT, NULL,   0},
    {"BREQ_INT",    I2Cv2_DMAE_BREQ_INT,    I2Cv2_DMAE_BREQ_INT_SHIFT,  NULL,   0},
};

static const DebugRegField i2cv2_txd_fields[] = {
    {"BYTE0",   I2Cv2_TXD_BYTE0,    I2Cv2_TXD_BYTE0_SHIFT,  NULL,   0},
    {"BYTE1",   I2Cv2_TXD_BYTE1,    I2Cv2_TXD_BYTE1_SHIFT,  NULL,   0},
    {"BYTE2",   I2Cv2_TXD_BYTE2,    I2Cv2_TXD_BYTE2_SHIFT,  NULL,   0},
    {"BYTE3",   I2Cv2_TXD_BYTE3,    I2Cv2_TXD_BYTE3_SHIFT,  NULL,   0},
};

static const DebugRegField i2cv2_rxd_fields[] = {
    {"BYTE0",   I2Cv2_RXD_BYTE0,    I2Cv2_RXD_BYTE0_SHIFT,  NULL,   0},
    {"BYTE1",   I2Cv2_RXD_BYTE1,    I2Cv2_RXD_BYTE1_SHIFT,  NULL,   0},
    {"BYTE2",   I2Cv2_RXD_BYTE2,    I2Cv2_RXD_BYTE2_SHIFT,  NULL,   0},
    {"BYTE3",   I2Cv2_RXD_BYTE3,    I2Cv2_RXD_BYTE3_SHIFT,  NULL,   0},
};

static const DebugReg i2cv2_regs[] = {
    {"CLC",         I2Cv2_CLC,          i2cv2_clc_fields,           ARRAY_SIZE(i2cv2_clc_fields)},
    {"ID",          I2Cv2_ID,           i2cv2_id_fields,            ARRAY_SIZE(i2cv2_id_fields)},
    {"RUNCTRL",     I2Cv2_RUNCTRL,      i2cv2_runctrl_fields,       ARRAY_SIZE(i2cv2_runctrl_fields)},
    {"ENDDCTRL",    I2Cv2_ENDDCTRL,     i2cv2_enddctrl_fields,      ARRAY_SIZE(i2cv2_enddctrl_fields)},
    {"FDIVCFG",     I2Cv2_FDIVCFG,      i2cv2_fdivcfg_fields,       ARRAY_SIZE(i2cv2_fdivcfg_fields)},
    {"FDIVHIGHCFG", I2Cv2_FDIVHIGHCFG,  i2cv2_fdivhighcfg_fields,   ARRAY_SIZE(i2cv2_fdivhighcfg_fields)},
    {"ADDRCFG",     I2Cv2_ADDRCFG,      i2cv2_addrcfg_fields,       ARRAY_SIZE(i2cv2_addrcfg_fields)},
    {"BUSSTAT",     I2Cv2_BUSSTAT,      i2cv2_busstat_fields,       ARRAY_SIZE(i2cv2_busstat_fields)},
    {"FIFOCFG",     I2Cv2_FIFOCFG,      i2cv2_fifocfg_fields,       ARRAY_SIZE(i2cv2_fifocfg_fields)},
    {"MRPSCTRL",    I2Cv2_MRPSCTRL,     i2cv2_mrpsctrl_fields,      ARRAY_SIZE(i2cv2_mrpsctrl_fields)},
    {"RPSSTAT",     I2Cv2_RPSSTAT,      i2cv2_rpsstat_fields,       ARRAY_SIZE(i2cv2_rpsstat_fields)},
    {"TPSCTRL",     I2Cv2_TPSCTRL,      i2cv2_tpsctrl_fields,       ARRAY_SIZE(i2cv2_tpsctrl_fields)},
    {"FFSSTAT",     I2Cv2_FFSSTAT,      i2cv2_ffsstat_fields,       ARRAY_SIZE(i2cv2_ffsstat_fields)},
    {"TIMCFG",      I2Cv2_TIMCFG,       i2cv2_timcfg_fields,        ARRAY_SIZE(i2cv2_timcfg_fields)},
    {"ERRIRQSM",    I2Cv2_ERRIRQSM,     i2cv2_errirqsm_fields,      ARRAY_SIZE(i2cv2_errirqsm_fields)},
    {"ERRIRQSS",    I2Cv2_ERRIRQSS,     i2cv2_errirqss_fields,      ARRAY_SIZE(i2cv2_errirqss_fields)},
    {"ERRIRQSC",    I2Cv2_ERRIRQSC,     i2cv2_errirqsc_fields,      ARRAY_SIZE(i2cv2_errirqsc_fields)},
    {"PIRQSM",      I2Cv2_PIRQSM,       i2cv2_pirqsm_fields,        ARRAY_SIZE(i2cv2_pirqsm_fields)},
    {"PIRQSS",      I2Cv2_PIRQSS,       i2cv2_pirqss_fields,        ARRAY_SIZE(i2cv2_pirqss_fields)},
    {"PIRQSC",      I2Cv2_PIRQSC,       i2cv2_pirqsc_fields,        ARRAY_SIZE(i2cv2_pirqsc_fields)},
    {"RIS",         I2Cv2_RIS,          i2cv2_ris_fields,           ARRAY_SIZE(i2cv2_ris_fields)},
    {"IMSC",        I2Cv2_IMSC,         i2cv2_imsc_fields,          ARRAY_SIZE(i2cv2_imsc_fields)},
    {"MIS",         I2Cv2_MIS,          i2cv2_mis_fields,           ARRAY_SIZE(i2cv2_mis_fields)},
    {"ICR",         I2Cv2_ICR,          i2cv2_icr_fields,           ARRAY_SIZE(i2cv2_icr_fields)},
    {"ISR",         I2Cv2_ISR,          i2cv2_isr_fields,           ARRAY_SIZE(i2cv2_isr_fields)},
    {"DMAE",        I2Cv2_DMAE,         i2cv2_dmae_fields,          ARRAY_SIZE(i2cv2_dmae_fields)},
    {"TXD",         I2Cv2_TXD,          i2cv2_txd_fields,           ARRAY_SIZE(i2cv2_txd_fields)},
    {"RXD",         I2Cv2_RXD,          i2cv2_rxd_fields,           ARRAY_SIZE(i2cv2_rxd_fields)},
};

const DebugRegs ifx_i2cv2_debug_regs = {
    .regs = i2cv2_regs,
    .count = ARRAY_SIZE(i2cv2_regs),
    .reg_size = 4,
    .addr_digits = 8,
};
