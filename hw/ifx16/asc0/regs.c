#include "qemu/osdep.h"
#include "regs.h"

static const DebugRegField asc0_id_fields[] = {
    {"REV",     ASC0_ID_REV,    ASC0_ID_REV_SHIFT,      NULL,   0},
    {"CFG",     ASC0_ID_CFG,    ASC0_ID_CFG_SHIFT,      NULL,   0},
    {"NUMBER",  ASC0_ID_NUMBER, ASC0_ID_NUMBER_SHIFT,   NULL,   0},
};

static const DebugRegField asc0_bg_fields[] = {
    {"BR_VALUE",    ASC0_BG_BR_VALUE,   ASC0_BG_BR_VALUE_SHIFT, NULL,   0},
};

static const DebugRegField asc0_fdv_fields[] = {
    {"FD_VALUE",    ASC0_FDV_FD_VALUE,  ASC0_FDV_FD_VALUE_SHIFT,    NULL,   0},
};

static const DebugRegValue asc0_asc0_pwm_irpw_values[] = {
    {"BIT_TIME_3_16",   ASC0_PWM_IRPW_BIT_TIME_3_16},
    {"PW_VALUE",        ASC0_PWM_IRPW_PW_VALUE},
};

static const DebugRegField asc0_pwm_fields[] = {
    {"PW_VALUE",    ASC0_PWM_PW_VALUE,  ASC0_PWM_PW_VALUE_SHIFT,    NULL,                       0},
    {"IRPW",        ASC0_PWM_IRPW,      ASC0_PWM_IRPW_SHIFT,        asc0_asc0_pwm_irpw_values,  ARRAY_SIZE(asc0_asc0_pwm_irpw_values)},
};

static const DebugRegField asc0_tbuf_fields[] = {
    {"TD_VALUE",    ASC0_TBUF_TD_VALUE, ASC0_TBUF_TD_VALUE_SHIFT,   NULL,   0},
};

static const DebugRegField asc0_rbuf_fields[] = {
    {"RD_VALUE",    ASC0_RBUF_RD_VALUE, ASC0_RBUF_RD_VALUE_SHIFT,   NULL,   0},
};

static const DebugRegField asc0_abstat_fields[] = {
    {"FCSDET",  ASC0_ABSTAT_FCSDET,     ASC0_ABSTAT_FCSDET_SHIFT,   NULL,   0},
    {"FCCDET",  ASC0_ABSTAT_FCCDET,     ASC0_ABSTAT_FCCDET_SHIFT,   NULL,   0},
    {"SCSDET",  ASC0_ABSTAT_SCSDET,     ASC0_ABSTAT_SCSDET_SHIFT,   NULL,   0},
    {"SCCDET",  ASC0_ABSTAT_SCCDET,     ASC0_ABSTAT_SCCDET_SHIFT,   NULL,   0},
    {"DETWAIT", ASC0_ABSTAT_DETWAIT,    ASC0_ABSTAT_DETWAIT_SHIFT,  NULL,   0},
};

static const DebugRegField asc0_rxfcon_fields[] = {
    {"RXFEN",   ASC0_RXFCON_RXFEN,  ASC0_RXFCON_RXFEN_SHIFT,    NULL,   0},
    {"RXFFLU",  ASC0_RXFCON_RXFFLU, ASC0_RXFCON_RXFFLU_SHIFT,   NULL,   0},
    {"RXTMEN",  ASC0_RXFCON_RXTMEN, ASC0_RXFCON_RXTMEN_SHIFT,   NULL,   0},
    {"RXFITL",  ASC0_RXFCON_RXFITL, ASC0_RXFCON_RXFITL_SHIFT,   NULL,   0},
};

static const DebugRegField asc0_txfcon_fields[] = {
    {"TXFEN",   ASC0_TXFCON_TXFEN,  ASC0_TXFCON_TXFEN_SHIFT,    NULL,   0},
    {"TXFFLU",  ASC0_TXFCON_TXFFLU, ASC0_TXFCON_TXFFLU_SHIFT,   NULL,   0},
    {"TXTMEN",  ASC0_TXFCON_TXTMEN, ASC0_TXFCON_TXTMEN_SHIFT,   NULL,   0},
    {"TXFITL",  ASC0_TXFCON_TXFITL, ASC0_TXFCON_TXFITL_SHIFT,   NULL,   0},
};

static const DebugRegField asc0_fstat_fields[] = {
    {"RXFFL",   ASC0_FSTAT_RXFFL,   ASC0_FSTAT_RXFFL_SHIFT, NULL,   0},
    {"TXFFL",   ASC0_FSTAT_TXFFL,   ASC0_FSTAT_TXFFL_SHIFT, NULL,   0},
};

static const DebugRegField asc0_tmo_fields[] = {
    {"TMO", ASC0_TMO_TMO,   ASC0_TMO_TMO_SHIFT, NULL,   0},
};

static const DebugRegField asc0_pisel_fields[] = {
    {"RIS", ASC0_PISEL_RIS, ASC0_PISEL_RIS_SHIFT,   NULL,   0},
};

static const DebugRegValue asc0_asc0_con_m_values[] = {
    {"SYNC_8BIT",           ASC0_CON_M_SYNC_8BIT},
    {"ASYNC_8BIT",          ASC0_CON_M_ASYNC_8BIT},
    {"ASYNC_IRDA_8BIT",     ASC0_CON_M_ASYNC_IRDA_8BIT},
    {"ASYNC_PARITY_7BIT",   ASC0_CON_M_ASYNC_PARITY_7BIT},
    {"ASYNC_9BIT",          ASC0_CON_M_ASYNC_9BIT},
    {"ASYNC_WAKE_UP_8BIT",  ASC0_CON_M_ASYNC_WAKE_UP_8BIT},
    {"ASYNC_PARITY_8BIT",   ASC0_CON_M_ASYNC_PARITY_8BIT},
};

static const DebugRegValue asc0_asc0_con_stp_values[] = {
    {"ONE", ASC0_CON_STP_ONE},
    {"TWO", ASC0_CON_STP_TWO},
};

static const DebugRegValue asc0_asc0_con_brs_values[] = {
    {"DIV2",    ASC0_CON_BRS_DIV2},
    {"DIV3",    ASC0_CON_BRS_DIV3},
};

static const DebugRegField asc0_con_fields[] = {
    {"M",       ASC0_CON_M,     ASC0_CON_M_SHIFT,       asc0_asc0_con_m_values,     ARRAY_SIZE(asc0_asc0_con_m_values)},
    {"STP",     ASC0_CON_STP,   ASC0_CON_STP_SHIFT,     asc0_asc0_con_stp_values,   ARRAY_SIZE(asc0_asc0_con_stp_values)},
    {"REN",     ASC0_CON_REN,   ASC0_CON_REN_SHIFT,     NULL,                       0},
    {"PEN",     ASC0_CON_PEN,   ASC0_CON_PEN_SHIFT,     NULL,                       0},
    {"FEN",     ASC0_CON_FEN,   ASC0_CON_FEN_SHIFT,     NULL,                       0},
    {"OEN",     ASC0_CON_OEN,   ASC0_CON_OEN_SHIFT,     NULL,                       0},
    {"PE",      ASC0_CON_PE,    ASC0_CON_PE_SHIFT,      NULL,                       0},
    {"FE",      ASC0_CON_FE,    ASC0_CON_FE_SHIFT,      NULL,                       0},
    {"OE",      ASC0_CON_OE,    ASC0_CON_OE_SHIFT,      NULL,                       0},
    {"FDE",     ASC0_CON_FDE,   ASC0_CON_FDE_SHIFT,     NULL,                       0},
    {"ODD",     ASC0_CON_ODD,   ASC0_CON_ODD_SHIFT,     NULL,                       0},
    {"BRS",     ASC0_CON_BRS,   ASC0_CON_BRS_SHIFT,     asc0_asc0_con_brs_values,   ARRAY_SIZE(asc0_asc0_con_brs_values)},
    {"LB",      ASC0_CON_LB,    ASC0_CON_LB_SHIFT,      NULL,                       0},
    {"CON_R",   ASC0_CON_CON_R, ASC0_CON_CON_R_SHIFT,   NULL,                       0},
};

static const DebugRegValue asc0_asc0_abcon_abem_values[] = {
    {"OFF",         ASC0_ABCON_ABEM_OFF},
    {"DETECTION",   ASC0_ABCON_ABEM_DETECTION},
    {"ALWAYS",      ASC0_ABCON_ABEM_ALWAYS},
};

static const DebugRegField asc0_abcon_fields[] = {
    {"ABEN",    ASC0_ABCON_ABEN,    ASC0_ABCON_ABEN_SHIFT,      NULL,                           0},
    {"AUREN",   ASC0_ABCON_AUREN,   ASC0_ABCON_AUREN_SHIFT,     NULL,                           0},
    {"ABSTEN",  ASC0_ABCON_ABSTEN,  ASC0_ABCON_ABSTEN_SHIFT,    NULL,                           0},
    {"ABDETEN", ASC0_ABCON_ABDETEN, ASC0_ABCON_ABDETEN_SHIFT,   NULL,                           0},
    {"FCDETEN", ASC0_ABCON_FCDETEN, ASC0_ABCON_FCDETEN_SHIFT,   NULL,                           0},
    {"ABEM",    ASC0_ABCON_ABEM,    ASC0_ABCON_ABEM_SHIFT,      asc0_asc0_abcon_abem_values,    ARRAY_SIZE(asc0_asc0_abcon_abem_values)},
    {"TXINV",   ASC0_ABCON_TXINV,   ASC0_ABCON_TXINV_SHIFT,     NULL,                           0},
    {"RXINV",   ASC0_ABCON_RXINV,   ASC0_ABCON_RXINV_SHIFT,     NULL,                           0},
};

static const DebugRegField asc0_fccon_fields[] = {
    {"RTSEN",       ASC0_FCCON_RTSEN,       ASC0_FCCON_RTSEN_SHIFT,         NULL,   0},
    {"CTSEN",       ASC0_FCCON_CTSEN,       ASC0_FCCON_CTSEN_SHIFT,         NULL,   0},
    {"RTS",         ASC0_FCCON_RTS,         ASC0_FCCON_RTS_SHIFT,           NULL,   0},
    {"RTS_TRIGGER", ASC0_FCCON_RTS_TRIGGER, ASC0_FCCON_RTS_TRIGGER_SHIFT,   NULL,   0},
};

static const DebugRegField asc0_fcstat_fields[] = {
    {"CTS", ASC0_FCSTAT_CTS,    ASC0_FCSTAT_CTS_SHIFT,  NULL,   0},
};

static const DebugReg asc0_regs[] = {
    {"ID",      ASC0_ID,        asc0_id_fields,     ARRAY_SIZE(asc0_id_fields)},
    {"BG",      ASC0_BG,        asc0_bg_fields,     ARRAY_SIZE(asc0_bg_fields)},
    {"FDV",     ASC0_FDV,       asc0_fdv_fields,    ARRAY_SIZE(asc0_fdv_fields)},
    {"PWM",     ASC0_PWM,       asc0_pwm_fields,    ARRAY_SIZE(asc0_pwm_fields)},
    {"TBUF",    ASC0_TBUF,      asc0_tbuf_fields,   ARRAY_SIZE(asc0_tbuf_fields)},
    {"RBUF",    ASC0_RBUF,      asc0_rbuf_fields,   ARRAY_SIZE(asc0_rbuf_fields)},
    {"ABSTAT",  ASC0_ABSTAT,    asc0_abstat_fields, ARRAY_SIZE(asc0_abstat_fields)},
    {"RXFCON",  ASC0_RXFCON,    asc0_rxfcon_fields, ARRAY_SIZE(asc0_rxfcon_fields)},
    {"TXFCON",  ASC0_TXFCON,    asc0_txfcon_fields, ARRAY_SIZE(asc0_txfcon_fields)},
    {"FSTAT",   ASC0_FSTAT,     asc0_fstat_fields,  ARRAY_SIZE(asc0_fstat_fields)},
    {"TMO",     ASC0_TMO,       asc0_tmo_fields,    ARRAY_SIZE(asc0_tmo_fields)},
    {"PISEL",   ASC0_PISEL,     asc0_pisel_fields,  ARRAY_SIZE(asc0_pisel_fields)},
    {"CON",     ASC0_CON,       asc0_con_fields,    ARRAY_SIZE(asc0_con_fields)},
    {"ABCON",   ASC0_ABCON,     asc0_abcon_fields,  ARRAY_SIZE(asc0_abcon_fields)},
    {"FCCON",   ASC0_FCCON,     asc0_fccon_fields,  ARRAY_SIZE(asc0_fccon_fields)},
    {"FCSTAT",  ASC0_FCSTAT,    asc0_fcstat_fields, ARRAY_SIZE(asc0_fcstat_fields)},
};

const DebugRegs c166_asc0_debug_regs = {
    .regs = asc0_regs,
    .count = ARRAY_SIZE(asc0_regs),
    .reg_size = 2,
    .addr_digits = 8,
};
