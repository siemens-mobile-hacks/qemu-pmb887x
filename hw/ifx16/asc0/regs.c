#include "qemu/osdep.h"
#include "regs.h"

static const DebugRegField usart_pisel_fields[] = {
    {"RIS", USART_PISEL_RIS,    USART_PISEL_RIS_SHIFT,  NULL,   0},
};

static const DebugRegField usart_id_fields[] = {
    {"REV",     USART_ID_REV,       USART_ID_REV_SHIFT,     NULL,   0},
    {"CFG",     USART_ID_CFG,       USART_ID_CFG_SHIFT,     NULL,   0},
    {"NUMBER",  USART_ID_NUMBER,    USART_ID_NUMBER_SHIFT,  NULL,   0},
};

static const DebugRegValue usart_usart_con_m_values[] = {
    {"SYNC_8BIT",           USART_CON_M_SYNC_8BIT},
    {"ASYNC_8BIT",          USART_CON_M_ASYNC_8BIT},
    {"ASYNC_IRDA_8BIT",     USART_CON_M_ASYNC_IRDA_8BIT},
    {"ASYNC_PARITY_7BIT",   USART_CON_M_ASYNC_PARITY_7BIT},
    {"ASYNC_9BIT",          USART_CON_M_ASYNC_9BIT},
    {"ASYNC_WAKE_UP_8BIT",  USART_CON_M_ASYNC_WAKE_UP_8BIT},
    {"ASYNC_PARITY_8BIT",   USART_CON_M_ASYNC_PARITY_8BIT},
};

static const DebugRegValue usart_usart_con_stp_values[] = {
    {"ONE", USART_CON_STP_ONE},
    {"TWO", USART_CON_STP_TWO},
};

static const DebugRegValue usart_usart_con_brs_values[] = {
    {"DIV2",    USART_CON_BRS_DIV2},
    {"DIV3",    USART_CON_BRS_DIV3},
};

static const DebugRegField usart_con_fields[] = {
    {"M",       USART_CON_M,        USART_CON_M_SHIFT,      usart_usart_con_m_values,   ARRAY_SIZE(usart_usart_con_m_values)},
    {"STP",     USART_CON_STP,      USART_CON_STP_SHIFT,    usart_usart_con_stp_values, ARRAY_SIZE(usart_usart_con_stp_values)},
    {"REN",     USART_CON_REN,      USART_CON_REN_SHIFT,    NULL,                       0},
    {"PEN",     USART_CON_PEN,      USART_CON_PEN_SHIFT,    NULL,                       0},
    {"FEN",     USART_CON_FEN,      USART_CON_FEN_SHIFT,    NULL,                       0},
    {"OEN",     USART_CON_OEN,      USART_CON_OEN_SHIFT,    NULL,                       0},
    {"PE",      USART_CON_PE,       USART_CON_PE_SHIFT,     NULL,                       0},
    {"FE",      USART_CON_FE,       USART_CON_FE_SHIFT,     NULL,                       0},
    {"OE",      USART_CON_OE,       USART_CON_OE_SHIFT,     NULL,                       0},
    {"FDE",     USART_CON_FDE,      USART_CON_FDE_SHIFT,    NULL,                       0},
    {"ODD",     USART_CON_ODD,      USART_CON_ODD_SHIFT,    NULL,                       0},
    {"BRS",     USART_CON_BRS,      USART_CON_BRS_SHIFT,    usart_usart_con_brs_values, ARRAY_SIZE(usart_usart_con_brs_values)},
    {"LB",      USART_CON_LB,       USART_CON_LB_SHIFT,     NULL,                       0},
    {"CON_R",   USART_CON_CON_R,    USART_CON_CON_R_SHIFT,  NULL,                       0},
};

static const DebugRegField usart_bg_fields[] = {
    {"BR_VALUE",    USART_BG_BR_VALUE,  USART_BG_BR_VALUE_SHIFT,    NULL,   0},
};

static const DebugRegField usart_fdv_fields[] = {
    {"FD_VALUE",    USART_FDV_FD_VALUE, USART_FDV_FD_VALUE_SHIFT,   NULL,   0},
};

static const DebugRegValue usart_usart_pmw_irpw_values[] = {
    {"BIT_TIME_3_16",   USART_PMW_IRPW_BIT_TIME_3_16},
    {"PW_VALUE",        USART_PMW_IRPW_PW_VALUE},
};

static const DebugRegField usart_pmw_fields[] = {
    {"PW_VALUE",    USART_PMW_PW_VALUE, USART_PMW_PW_VALUE_SHIFT,   NULL,                           0},
    {"IRPW",        USART_PMW_IRPW,     USART_PMW_IRPW_SHIFT,       usart_usart_pmw_irpw_values,    ARRAY_SIZE(usart_usart_pmw_irpw_values)},
};

static const DebugRegField usart_txb_fields[] = {
    {"TD_VALUE",    USART_TXB_TD_VALUE, USART_TXB_TD_VALUE_SHIFT,   NULL,   0},
};

static const DebugRegField usart_rxb_fields[] = {
    {"RD_VALUE",    USART_RXB_RD_VALUE, USART_RXB_RD_VALUE_SHIFT,   NULL,   0},
};

static const DebugRegField usart_abcon_fields[] = {
    {"ABEN",                USART_ABCON_ABEN,               USART_ABCON_ABEN_SHIFT,             NULL,   0},
    {"AUREN",               USART_ABCON_AUREN,              USART_ABCON_AUREN_SHIFT,            NULL,   0},
    {"ABSTEN",              USART_ABCON_ABSTEN,             USART_ABCON_ABSTEN_SHIFT,           NULL,   0},
    {"ABDETEN",             USART_ABCON_ABDETEN,            USART_ABCON_ABDETEN_SHIFT,          NULL,   0},
    {"FCDETEN",             USART_ABCON_FCDETEN,            USART_ABCON_FCDETEN_SHIFT,          NULL,   0},
    {"ABEM_ECHO_DET",       USART_ABCON_ABEM_ECHO_DET,      USART_ABCON_ABEM_ECHO_DET_SHIFT,    NULL,   0},
    {"ABEM_ECHO_ALWAYS",    USART_ABCON_ABEM_ECHO_ALWAYS,   USART_ABCON_ABEM_ECHO_ALWAYS_SHIFT, NULL,   0},
    {"TXINV",               USART_ABCON_TXINV,              USART_ABCON_TXINV_SHIFT,            NULL,   0},
    {"RXINV",               USART_ABCON_RXINV,              USART_ABCON_RXINV_SHIFT,            NULL,   0},
};

static const DebugRegField usart_abstat_fields[] = {
    {"FCSDET",  USART_ABSTAT_FCSDET,    USART_ABSTAT_FCSDET_SHIFT,  NULL,   0},
    {"FCCDET",  USART_ABSTAT_FCCDET,    USART_ABSTAT_FCCDET_SHIFT,  NULL,   0},
    {"SCSDET",  USART_ABSTAT_SCSDET,    USART_ABSTAT_SCSDET_SHIFT,  NULL,   0},
    {"SCCDET",  USART_ABSTAT_SCCDET,    USART_ABSTAT_SCCDET_SHIFT,  NULL,   0},
    {"DETWAIT", USART_ABSTAT_DETWAIT,   USART_ABSTAT_DETWAIT_SHIFT, NULL,   0},
};

static const DebugRegField usart_rxfcon_fields[] = {
    {"RXFEN",   USART_RXFCON_RXFEN,     USART_RXFCON_RXFEN_SHIFT,   NULL,   0},
    {"RXFFLU",  USART_RXFCON_RXFFLU,    USART_RXFCON_RXFFLU_SHIFT,  NULL,   0},
    {"RXTMEN",  USART_RXFCON_RXTMEN,    USART_RXFCON_RXTMEN_SHIFT,  NULL,   0},
    {"RXFITL",  USART_RXFCON_RXFITL,    USART_RXFCON_RXFITL_SHIFT,  NULL,   0},
};

static const DebugRegField usart_txfcon_fields[] = {
    {"TXFEN",   USART_TXFCON_TXFEN,     USART_TXFCON_TXFEN_SHIFT,   NULL,   0},
    {"TXFFLU",  USART_TXFCON_TXFFLU,    USART_TXFCON_TXFFLU_SHIFT,  NULL,   0},
    {"TXTMEN",  USART_TXFCON_TXTMEN,    USART_TXFCON_TXTMEN_SHIFT,  NULL,   0},
    {"TXFITL",  USART_TXFCON_TXFITL,    USART_TXFCON_TXFITL_SHIFT,  NULL,   0},
};

static const DebugRegField usart_fstat_fields[] = {
    {"RXFFL",   USART_FSTAT_RXFFL,  USART_FSTAT_RXFFL_SHIFT,    NULL,   0},
    {"TXFFL",   USART_FSTAT_TXFFL,  USART_FSTAT_TXFFL_SHIFT,    NULL,   0},
};

static const DebugRegField usart_fccon_fields[] = {
    {"RTSEN",       USART_FCCON_RTSEN,          USART_FCCON_RTSEN_SHIFT,        NULL,   0},
    {"CTSEN",       USART_FCCON_CTSEN,          USART_FCCON_CTSEN_SHIFT,        NULL,   0},
    {"RTS",         USART_FCCON_RTS,            USART_FCCON_RTS_SHIFT,          NULL,   0},
    {"RTS_TRIGGER", USART_FCCON_RTS_TRIGGER,    USART_FCCON_RTS_TRIGGER_SHIFT,  NULL,   0},
};

static const DebugRegField usart_fcstat_fields[] = {
    {"CTS", USART_FCSTAT_CTS,   USART_FCSTAT_CTS_SHIFT, NULL,   0},
};

static const DebugRegField usart_tmo_fields[] = {
    {"TMO", USART_TMO_TMO,  USART_TMO_TMO_SHIFT,    NULL,   0},
};

static const DebugReg usart_regs[] = {
    {"PISEL",   USART_PISEL,    usart_pisel_fields,     ARRAY_SIZE(usart_pisel_fields)},
    {"ID",      USART_ID,       usart_id_fields,        ARRAY_SIZE(usart_id_fields)},
    {"CON",     USART_CON,      usart_con_fields,       ARRAY_SIZE(usart_con_fields)},
    {"BG",      USART_BG,       usart_bg_fields,        ARRAY_SIZE(usart_bg_fields)},
    {"FDV",     USART_FDV,      usart_fdv_fields,       ARRAY_SIZE(usart_fdv_fields)},
    {"PMW",     USART_PMW,      usart_pmw_fields,       ARRAY_SIZE(usart_pmw_fields)},
    {"TXB",     USART_TXB,      usart_txb_fields,       ARRAY_SIZE(usart_txb_fields)},
    {"RXB",     USART_RXB,      usart_rxb_fields,       ARRAY_SIZE(usart_rxb_fields)},
    {"ABCON",   USART_ABCON,    usart_abcon_fields,     ARRAY_SIZE(usart_abcon_fields)},
    {"ABSTAT",  USART_ABSTAT,   usart_abstat_fields,    ARRAY_SIZE(usart_abstat_fields)},
    {"RXFCON",  USART_RXFCON,   usart_rxfcon_fields,    ARRAY_SIZE(usart_rxfcon_fields)},
    {"TXFCON",  USART_TXFCON,   usart_txfcon_fields,    ARRAY_SIZE(usart_txfcon_fields)},
    {"FSTAT",   USART_FSTAT,    usart_fstat_fields,     ARRAY_SIZE(usart_fstat_fields)},
    {"FCCON",   USART_FCCON,    usart_fccon_fields,     ARRAY_SIZE(usart_fccon_fields)},
    {"FCSTAT",  USART_FCSTAT,   usart_fcstat_fields,    ARRAY_SIZE(usart_fcstat_fields)},
    {"TMO",     USART_TMO,      usart_tmo_fields,       ARRAY_SIZE(usart_tmo_fields)},
};

const DebugRegs c166_usart_debug_regs = {
    .regs = usart_regs,
    .count = ARRAY_SIZE(usart_regs),
    .reg_size = 2,
    .addr_digits = 8,
};
