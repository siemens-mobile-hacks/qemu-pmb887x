#include "qemu/osdep.h"
#include "regs.h"

static const DebugRegField i2c_rev_fields[] = {
    {"REV", I2C_REV_REV,    I2C_REV_REV_SHIFT,  NULL,   0},
};

static const DebugRegField i2c_ie_fields[] = {
    {"AL_IE",   I2C_IE_AL_IE,   I2C_IE_AL_IE_SHIFT,     NULL,   0},
    {"NACK_IE", I2C_IE_NACK_IE, I2C_IE_NACK_IE_SHIFT,   NULL,   0},
    {"ARDY_IE", I2C_IE_ARDY_IE, I2C_IE_ARDY_IE_SHIFT,   NULL,   0},
    {"RRDY_IE", I2C_IE_RRDY_IE, I2C_IE_RRDY_IE_SHIFT,   NULL,   0},
    {"XRDY_IE", I2C_IE_XRDY_IE, I2C_IE_XRDY_IE_SHIFT,   NULL,   0},
};

static const DebugRegField i2c_stat_fields[] = {
    {"AL",      I2C_STAT_AL,    I2C_STAT_AL_SHIFT,      NULL,   0},
    {"NACK",    I2C_STAT_NACK,  I2C_STAT_NACK_SHIFT,    NULL,   0},
    {"ARDY",    I2C_STAT_ARDY,  I2C_STAT_ARDY_SHIFT,    NULL,   0},
    {"RRDY",    I2C_STAT_RRDY,  I2C_STAT_RRDY_SHIFT,    NULL,   0},
    {"XRDY",    I2C_STAT_XRDY,  I2C_STAT_XRDY_SHIFT,    NULL,   0},
    {"AD0",     I2C_STAT_AD0,   I2C_STAT_AD0_SHIFT,     NULL,   0},
    {"AAS",     I2C_STAT_AAS,   I2C_STAT_AAS_SHIFT,     NULL,   0},
    {"XUDF",    I2C_STAT_XUDF,  I2C_STAT_XUDF_SHIFT,    NULL,   0},
    {"ROVR",    I2C_STAT_ROVR,  I2C_STAT_ROVR_SHIFT,    NULL,   0},
    {"BB",      I2C_STAT_BB,    I2C_STAT_BB_SHIFT,      NULL,   0},
    {"SBD",     I2C_STAT_SBD,   I2C_STAT_SBD_SHIFT,     NULL,   0},
};

static const DebugRegValue i2c_i2c_iv_intcode_values[] = {
    {"NONE",    I2C_IV_INTCODE_NONE},
    {"AL",      I2C_IV_INTCODE_AL},
    {"NACK",    I2C_IV_INTCODE_NACK},
    {"ARDY",    I2C_IV_INTCODE_ARDY},
    {"RRDY",    I2C_IV_INTCODE_RRDY},
    {"XRDY",    I2C_IV_INTCODE_XRDY},
};

static const DebugRegField i2c_iv_fields[] = {
    {"INTCODE", I2C_IV_INTCODE, I2C_IV_INTCODE_SHIFT,   i2c_i2c_iv_intcode_values,  ARRAY_SIZE(i2c_i2c_iv_intcode_values)},
};

static const DebugRegField i2c_buf_fields[] = {
    {"XDMA_EN", I2C_BUF_XDMA_EN,    I2C_BUF_XDMA_EN_SHIFT,  NULL,   0},
    {"RDMA_EN", I2C_BUF_RDMA_EN,    I2C_BUF_RDMA_EN_SHIFT,  NULL,   0},
};

static const DebugRegValue i2c_i2c_con_xa_values[] = {
    {"ADDR_7BIT",   I2C_CON_XA_ADDR_7BIT},
    {"ADDR_10BIT",  I2C_CON_XA_ADDR_10BIT},
};

static const DebugRegValue i2c_i2c_con_trx_values[] = {
    {"RECEIVER",    I2C_CON_TRX_RECEIVER},
    {"TRANSMITTER", I2C_CON_TRX_TRANSMITTER},
};

static const DebugRegValue i2c_i2c_con_mst_values[] = {
    {"SLAVE",   I2C_CON_MST_SLAVE},
    {"MASTER",  I2C_CON_MST_MASTER},
};

static const DebugRegValue i2c_i2c_con_be_values[] = {
    {"LITTLE_ENDIAN",   I2C_CON_BE_LITTLE_ENDIAN},
    {"BIG_ENDIAN",      I2C_CON_BE_BIG_ENDIAN},
};

static const DebugRegField i2c_con_fields[] = {
    {"STT",     I2C_CON_STT,    I2C_CON_STT_SHIFT,      NULL,                   0},
    {"STP",     I2C_CON_STP,    I2C_CON_STP_SHIFT,      NULL,                   0},
    {"RM",      I2C_CON_RM,     I2C_CON_RM_SHIFT,       NULL,                   0},
    {"XA",      I2C_CON_XA,     I2C_CON_XA_SHIFT,       i2c_i2c_con_xa_values,  ARRAY_SIZE(i2c_i2c_con_xa_values)},
    {"TRX",     I2C_CON_TRX,    I2C_CON_TRX_SHIFT,      i2c_i2c_con_trx_values, ARRAY_SIZE(i2c_i2c_con_trx_values)},
    {"MST",     I2C_CON_MST,    I2C_CON_MST_SHIFT,      i2c_i2c_con_mst_values, ARRAY_SIZE(i2c_i2c_con_mst_values)},
    {"STB",     I2C_CON_STB,    I2C_CON_STB_SHIFT,      NULL,                   0},
    {"BE",      I2C_CON_BE,     I2C_CON_BE_SHIFT,       i2c_i2c_con_be_values,  ARRAY_SIZE(i2c_i2c_con_be_values)},
    {"I2C_EN",  I2C_CON_I2C_EN, I2C_CON_I2C_EN_SHIFT,   NULL,                   0},
};

static const DebugRegField i2c_oa_fields[] = {
    {"OA",  I2C_OA_OA,  I2C_OA_OA_SHIFT,    NULL,   0},
};

static const DebugRegField i2c_sa_fields[] = {
    {"SA",  I2C_SA_SA,  I2C_SA_SA_SHIFT,    NULL,   0},
};

static const DebugRegField i2c_psc_fields[] = {
    {"PSC", I2C_PSC_PSC,    I2C_PSC_PSC_SHIFT,  NULL,   0},
};

static const DebugRegField i2c_scll_fields[] = {
    {"SCLL",    I2C_SCLL_SCLL,  I2C_SCLL_SCLL_SHIFT,    NULL,   0},
};

static const DebugRegField i2c_sclh_fields[] = {
    {"SCLH",    I2C_SCLH_SCLH,  I2C_SCLH_SCLH_SHIFT,    NULL,   0},
};

static const DebugRegValue i2c_i2c_systest_tmode_values[] = {
    {"FUNCTIONAL",  I2C_SYSTEST_TMODE_FUNCTIONAL},
    {"SCL_COUNTER", I2C_SYSTEST_TMODE_SCL_COUNTER},
    {"LOOPBACK_IO", I2C_SYSTEST_TMODE_LOOPBACK_IO},
};

static const DebugRegField i2c_systest_fields[] = {
    {"SDA_O",   I2C_SYSTEST_SDA_O,  I2C_SYSTEST_SDA_O_SHIFT,    NULL,                           0},
    {"SDA_I",   I2C_SYSTEST_SDA_I,  I2C_SYSTEST_SDA_I_SHIFT,    NULL,                           0},
    {"SCL_O",   I2C_SYSTEST_SCL_O,  I2C_SYSTEST_SCL_O_SHIFT,    NULL,                           0},
    {"SCL_I",   I2C_SYSTEST_SCL_I,  I2C_SYSTEST_SCL_I_SHIFT,    NULL,                           0},
    {"TMODE",   I2C_SYSTEST_TMODE,  I2C_SYSTEST_TMODE_SHIFT,    i2c_i2c_systest_tmode_values,   ARRAY_SIZE(i2c_i2c_systest_tmode_values)},
    {"FREE",    I2C_SYSTEST_FREE,   I2C_SYSTEST_FREE_SHIFT,     NULL,                           0},
    {"ST_EN",   I2C_SYSTEST_ST_EN,  I2C_SYSTEST_ST_EN_SHIFT,    NULL,                           0},
};

static const DebugReg i2c_regs[] = {
    {"REV",     I2C_REV,        i2c_rev_fields,     ARRAY_SIZE(i2c_rev_fields)},
    {"IE",      I2C_IE,         i2c_ie_fields,      ARRAY_SIZE(i2c_ie_fields)},
    {"STAT",    I2C_STAT,       i2c_stat_fields,    ARRAY_SIZE(i2c_stat_fields)},
    {"IV",      I2C_IV,         i2c_iv_fields,      ARRAY_SIZE(i2c_iv_fields)},
    {"BUF",     I2C_BUF,        i2c_buf_fields,     ARRAY_SIZE(i2c_buf_fields)},
    {"CNT",     I2C_CNT,        NULL,               0},
    {"DATA",    I2C_DATA,       NULL,               0},
    {"CON",     I2C_CON,        i2c_con_fields,     ARRAY_SIZE(i2c_con_fields)},
    {"OA",      I2C_OA,         i2c_oa_fields,      ARRAY_SIZE(i2c_oa_fields)},
    {"SA",      I2C_SA,         i2c_sa_fields,      ARRAY_SIZE(i2c_sa_fields)},
    {"PSC",     I2C_PSC,        i2c_psc_fields,     ARRAY_SIZE(i2c_psc_fields)},
    {"SCLL",    I2C_SCLL,       i2c_scll_fields,    ARRAY_SIZE(i2c_scll_fields)},
    {"SCLH",    I2C_SCLH,       i2c_sclh_fields,    ARRAY_SIZE(i2c_sclh_fields)},
    {"SYSTEST", I2C_SYSTEST,    i2c_systest_fields, ARRAY_SIZE(i2c_systest_fields)},
};

const DebugRegs ti_i2c_debug_regs = {
    .regs = i2c_regs,
    .count = ARRAY_SIZE(i2c_regs),
    .reg_size = 4,
    .addr_digits = 8,
};
