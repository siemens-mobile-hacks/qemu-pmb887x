#include "qemu/osdep.h"
#include "regs.h"

static const DebugRegField uart_ier_fields[] = {
    {"RHR_IT",              UART_IER_RHR_IT,            UART_IER_RHR_IT_SHIFT,              NULL,   0},
    {"THR_IT",              UART_IER_THR_IT,            UART_IER_THR_IT_SHIFT,              NULL,   0},
    {"LAST_RX_BYTE_IT",     UART_IER_LAST_RX_BYTE_IT,   UART_IER_LAST_RX_BYTE_IT_SHIFT,     NULL,   0},
    {"LINE_STS_IT",         UART_IER_LINE_STS_IT,       UART_IER_LINE_STS_IT_SHIFT,         NULL,   0},
    {"MODEM_STS_IT",        UART_IER_MODEM_STS_IT,      UART_IER_MODEM_STS_IT_SHIFT,        NULL,   0},
    {"RX_OVERRUN_IT",       UART_IER_RX_OVERRUN_IT,     UART_IER_RX_OVERRUN_IT_SHIFT,       NULL,   0},
    {"SLEEP_MODE",          UART_IER_SLEEP_MODE,        UART_IER_SLEEP_MODE_SHIFT,          NULL,   0},
    {"STS_FIFO_TRIG_IT",    UART_IER_STS_FIFO_TRIG_IT,  UART_IER_STS_FIFO_TRIG_IT_SHIFT,    NULL,   0},
    {"TX_UNDERRUN_IT",      UART_IER_TX_UNDERRUN_IT,    UART_IER_TX_UNDERRUN_IT_SHIFT,      NULL,   0},
    {"XOFF_IT",             UART_IER_XOFF_IT,           UART_IER_XOFF_IT_SHIFT,             NULL,   0},
    {"RTS_IT",              UART_IER_RTS_IT,            UART_IER_RTS_IT_SHIFT,              NULL,   0},
    {"CTS_IT",              UART_IER_CTS_IT,            UART_IER_CTS_IT_SHIFT,              NULL,   0},
    {"EOF_IT",              UART_IER_EOF_IT,            UART_IER_EOF_IT_SHIFT,              NULL,   0},
};

static const DebugRegField uart_efr_fields[] = {
    {"SW_FLOW_CONTROL",     UART_EFR_SW_FLOW_CONTROL,       UART_EFR_SW_FLOW_CONTROL_SHIFT,     NULL,   0},
    {"ENHANCED_EN",         UART_EFR_ENHANCED_EN,           UART_EFR_ENHANCED_EN_SHIFT,         NULL,   0},
    {"SPECIAL_CHAR_DETECT", UART_EFR_SPECIAL_CHAR_DETECT,   UART_EFR_SPECIAL_CHAR_DETECT_SHIFT, NULL,   0},
    {"AUTO_RTS_EN",         UART_EFR_AUTO_RTS_EN,           UART_EFR_AUTO_RTS_EN_SHIFT,         NULL,   0},
    {"AUTO_CTS_EN",         UART_EFR_AUTO_CTS_EN,           UART_EFR_AUTO_CTS_EN_SHIFT,         NULL,   0},
};

static const DebugRegValue uart_uart_fcr_dma_mode_values[] = {
    {"MODE_0",  UART_FCR_DMA_MODE_MODE_0},
    {"MODE_1",  UART_FCR_DMA_MODE_MODE_1},
};

static const DebugRegValue uart_uart_fcr_tx_fifo_trig_values[] = {
    {"CHARS_8",     UART_FCR_TX_FIFO_TRIG_CHARS_8},
    {"CHARS_16",    UART_FCR_TX_FIFO_TRIG_CHARS_16},
    {"CHARS_56",    UART_FCR_TX_FIFO_TRIG_CHARS_56},
    {"CHARS_60",    UART_FCR_TX_FIFO_TRIG_CHARS_60},
};

static const DebugRegValue uart_uart_fcr_rx_fifo_trig_values[] = {
    {"CHARS_8",     UART_FCR_RX_FIFO_TRIG_CHARS_8},
    {"CHARS_16",    UART_FCR_RX_FIFO_TRIG_CHARS_16},
    {"CHARS_56",    UART_FCR_RX_FIFO_TRIG_CHARS_56},
    {"CHARS_60",    UART_FCR_RX_FIFO_TRIG_CHARS_60},
};

static const DebugRegField uart_fcr_fields[] = {
    {"FIFO_EN",         UART_FCR_FIFO_EN,       UART_FCR_FIFO_EN_SHIFT,         NULL,                               0},
    {"RX_FIFO_CLEAR",   UART_FCR_RX_FIFO_CLEAR, UART_FCR_RX_FIFO_CLEAR_SHIFT,   NULL,                               0},
    {"TX_FIFO_CLEAR",   UART_FCR_TX_FIFO_CLEAR, UART_FCR_TX_FIFO_CLEAR_SHIFT,   NULL,                               0},
    {"DMA_MODE",        UART_FCR_DMA_MODE,      UART_FCR_DMA_MODE_SHIFT,        uart_uart_fcr_dma_mode_values,      ARRAY_SIZE(uart_uart_fcr_dma_mode_values)},
    {"TX_FIFO_TRIG",    UART_FCR_TX_FIFO_TRIG,  UART_FCR_TX_FIFO_TRIG_SHIFT,    uart_uart_fcr_tx_fifo_trig_values,  ARRAY_SIZE(uart_uart_fcr_tx_fifo_trig_values)},
    {"RX_FIFO_TRIG",    UART_FCR_RX_FIFO_TRIG,  UART_FCR_RX_FIFO_TRIG_SHIFT,    uart_uart_fcr_rx_fifo_trig_values,  ARRAY_SIZE(uart_uart_fcr_rx_fifo_trig_values)},
};

static const DebugRegValue uart_uart_iir_it_pending_values[] = {
    {"PENDING", UART_IIR_IT_PENDING_PENDING},
    {"NONE",    UART_IIR_IT_PENDING_NONE},
};

static const DebugRegValue uart_uart_iir_it_type_values[] = {
    {"MODEM",       UART_IIR_IT_TYPE_MODEM},
    {"THR",         UART_IIR_IT_TYPE_THR},
    {"RHR",         UART_IIR_IT_TYPE_RHR},
    {"LINE_STS",    UART_IIR_IT_TYPE_LINE_STS},
    {"RX_TIMEOUT",  UART_IIR_IT_TYPE_RX_TIMEOUT},
    {"XOFF",        UART_IIR_IT_TYPE_XOFF},
    {"CTS_RTS_DSR", UART_IIR_IT_TYPE_CTS_RTS_DSR},
};

static const DebugRegField uart_iir_fields[] = {
    {"IT_PENDING",              UART_IIR_IT_PENDING,            UART_IIR_IT_PENDING_SHIFT,              uart_uart_iir_it_pending_values,    ARRAY_SIZE(uart_uart_iir_it_pending_values)},
    {"RHR_IT",                  UART_IIR_RHR_IT,                UART_IIR_RHR_IT_SHIFT,                  NULL,                               0},
    {"IT_TYPE",                 UART_IIR_IT_TYPE,               UART_IIR_IT_TYPE_SHIFT,                 uart_uart_iir_it_type_values,       ARRAY_SIZE(uart_uart_iir_it_type_values)},
    {"THR_IT",                  UART_IIR_THR_IT,                UART_IIR_THR_IT_SHIFT,                  NULL,                               0},
    {"RX_FIFO_LAST_BYTE_IT",    UART_IIR_RX_FIFO_LAST_BYTE_IT,  UART_IIR_RX_FIFO_LAST_BYTE_IT_SHIFT,    NULL,                               0},
    {"RX_OE_IT",                UART_IIR_RX_OE_IT,              UART_IIR_RX_OE_IT_SHIFT,                NULL,                               0},
    {"STS_FIFO_IT",             UART_IIR_STS_FIFO_IT,           UART_IIR_STS_FIFO_IT_SHIFT,             NULL,                               0},
    {"TX_UE_IT",                UART_IIR_TX_UE_IT,              UART_IIR_TX_UE_IT_SHIFT,                NULL,                               0},
    {"FCR_MIRROR",              UART_IIR_FCR_MIRROR,            UART_IIR_FCR_MIRROR_SHIFT,              NULL,                               0},
    {"LINE_STS_IT",             UART_IIR_LINE_STS_IT,           UART_IIR_LINE_STS_IT_SHIFT,             NULL,                               0},
    {"EOF_IT",                  UART_IIR_EOF_IT,                UART_IIR_EOF_IT_SHIFT,                  NULL,                               0},
};

static const DebugRegValue uart_uart_lcr_char_length_values[] = {
    {"BITS_5",  UART_LCR_CHAR_LENGTH_BITS_5},
    {"BITS_6",  UART_LCR_CHAR_LENGTH_BITS_6},
    {"BITS_7",  UART_LCR_CHAR_LENGTH_BITS_7},
    {"BITS_8",  UART_LCR_CHAR_LENGTH_BITS_8},
};

static const DebugRegValue uart_uart_lcr_nb_stop_values[] = {
    {"STOP_1",  UART_LCR_NB_STOP_STOP_1},
    {"STOP_2",  UART_LCR_NB_STOP_STOP_2},
};

static const DebugRegValue uart_uart_lcr_parity_type1_values[] = {
    {"ODD",     UART_LCR_PARITY_TYPE1_ODD},
    {"EVEN",    UART_LCR_PARITY_TYPE1_EVEN},
};

static const DebugRegField uart_lcr_fields[] = {
    {"CHAR_LENGTH",     UART_LCR_CHAR_LENGTH,   UART_LCR_CHAR_LENGTH_SHIFT,     uart_uart_lcr_char_length_values,   ARRAY_SIZE(uart_uart_lcr_char_length_values)},
    {"NB_STOP",         UART_LCR_NB_STOP,       UART_LCR_NB_STOP_SHIFT,         uart_uart_lcr_nb_stop_values,       ARRAY_SIZE(uart_uart_lcr_nb_stop_values)},
    {"PARITY_EN",       UART_LCR_PARITY_EN,     UART_LCR_PARITY_EN_SHIFT,       NULL,                               0},
    {"PARITY_TYPE1",    UART_LCR_PARITY_TYPE1,  UART_LCR_PARITY_TYPE1_SHIFT,    uart_uart_lcr_parity_type1_values,  ARRAY_SIZE(uart_uart_lcr_parity_type1_values)},
    {"PARITY_TYPE2",    UART_LCR_PARITY_TYPE2,  UART_LCR_PARITY_TYPE2_SHIFT,    NULL,                               0},
    {"BREAK_EN",        UART_LCR_BREAK_EN,      UART_LCR_BREAK_EN_SHIFT,        NULL,                               0},
    {"DIV_EN",          UART_LCR_DIV_EN,        UART_LCR_DIV_EN_SHIFT,          NULL,                               0},
};

static const DebugRegValue uart_uart_lcr_mode_mode_values[] = {
    {"CONFIG_B",    UART_LCR_MODE_MODE_CONFIG_B},
};

static const DebugRegField uart_lcr_mode_fields[] = {
    {"MODE",    UART_LCR_MODE_MODE, UART_LCR_MODE_MODE_SHIFT,   uart_uart_lcr_mode_mode_values, ARRAY_SIZE(uart_uart_lcr_mode_mode_values)},
};

static const DebugRegField uart_mcr_fields[] = {
    {"DTR",         UART_MCR_DTR,           UART_MCR_DTR_SHIFT,         NULL,   0},
    {"RTS",         UART_MCR_RTS,           UART_MCR_RTS_SHIFT,         NULL,   0},
    {"LOOPBACK_EN", UART_MCR_LOOPBACK_EN,   UART_MCR_LOOPBACK_EN_SHIFT, NULL,   0},
    {"XON_EN",      UART_MCR_XON_EN,        UART_MCR_XON_EN_SHIFT,      NULL,   0},
    {"TCR_TLR",     UART_MCR_TCR_TLR,       UART_MCR_TCR_TLR_SHIFT,     NULL,   0},
    {"CLKSEL",      UART_MCR_CLKSEL,        UART_MCR_CLKSEL_SHIFT,      NULL,   0},
};

static const DebugRegField uart_lsr_fields[] = {
    {"RX_FIFO_E",   UART_LSR_RX_FIFO_E,     UART_LSR_RX_FIFO_E_SHIFT,   NULL,   0},
    {"RX_OE",       UART_LSR_RX_OE,         UART_LSR_RX_OE_SHIFT,       NULL,   0},
    {"RX_PE",       UART_LSR_RX_PE,         UART_LSR_RX_PE_SHIFT,       NULL,   0},
    {"RX_FE",       UART_LSR_RX_FE,         UART_LSR_RX_FE_SHIFT,       NULL,   0},
    {"RX_BI",       UART_LSR_RX_BI,         UART_LSR_RX_BI_SHIFT,       NULL,   0},
    {"TX_FIFO_E",   UART_LSR_TX_FIFO_E,     UART_LSR_TX_FIFO_E_SHIFT,   NULL,   0},
    {"TX_SR_E",     UART_LSR_TX_SR_E,       UART_LSR_TX_SR_E_SHIFT,     NULL,   0},
    {"RX_FIFO_STS", UART_LSR_RX_FIFO_STS,   UART_LSR_RX_FIFO_STS_SHIFT, NULL,   0},
};

static const DebugRegField uart_sir_lsr_fields[] = {
    {"RX_FIFO_E",       UART_SIR_LSR_RX_FIFO_E,         UART_SIR_LSR_RX_FIFO_E_SHIFT,       NULL,   0},
    {"STS_FIFO_E",      UART_SIR_LSR_STS_FIFO_E,        UART_SIR_LSR_STS_FIFO_E_SHIFT,      NULL,   0},
    {"CRC",             UART_SIR_LSR_CRC,               UART_SIR_LSR_CRC_SHIFT,             NULL,   0},
    {"ABORT",           UART_SIR_LSR_ABORT,             UART_SIR_LSR_ABORT_SHIFT,           NULL,   0},
    {"FRAME_TOO_LONG",  UART_SIR_LSR_FRAME_TOO_LONG,    UART_SIR_LSR_FRAME_TOO_LONG_SHIFT,  NULL,   0},
    {"RX_LAST_BYTE",    UART_SIR_LSR_RX_LAST_BYTE,      UART_SIR_LSR_RX_LAST_BYTE_SHIFT,    NULL,   0},
    {"STS_FIFO_FULL",   UART_SIR_LSR_STS_FIFO_FULL,     UART_SIR_LSR_STS_FIFO_FULL_SHIFT,   NULL,   0},
    {"THR_EMPTY",       UART_SIR_LSR_THR_EMPTY,         UART_SIR_LSR_THR_EMPTY_SHIFT,       NULL,   0},
};

static const DebugRegField uart_msr_fields[] = {
    {"CTS_STS",     UART_MSR_CTS_STS,   UART_MSR_CTS_STS_SHIFT,     NULL,   0},
    {"DSR_STS",     UART_MSR_DSR_STS,   UART_MSR_DSR_STS_SHIFT,     NULL,   0},
    {"NCTS_STS",    UART_MSR_NCTS_STS,  UART_MSR_NCTS_STS_SHIFT,    NULL,   0},
    {"NDSR_STS",    UART_MSR_NDSR_STS,  UART_MSR_NDSR_STS_SHIFT,    NULL,   0},
};

static const DebugRegField uart_tcr_fields[] = {
    {"RX_FIFO_TRIG_HALT",   UART_TCR_RX_FIFO_TRIG_HALT,     UART_TCR_RX_FIFO_TRIG_HALT_SHIFT,   NULL,   0},
    {"RX_FIFO_TRIG_START",  UART_TCR_RX_FIFO_TRIG_START,    UART_TCR_RX_FIFO_TRIG_START_SHIFT,  NULL,   0},
};

static const DebugRegField uart_tlr_fields[] = {
    {"TX_FIFO_TRIG_DMA",    UART_TLR_TX_FIFO_TRIG_DMA,  UART_TLR_TX_FIFO_TRIG_DMA_SHIFT,    NULL,   0},
    {"RX_FIFO_TRIG_DMA",    UART_TLR_RX_FIFO_TRIG_DMA,  UART_TLR_RX_FIFO_TRIG_DMA_SHIFT,    NULL,   0},
};

static const DebugRegValue uart_uart_mdr1_mode_select_values[] = {
    {"UART",            UART_MDR1_MODE_SELECT_UART},
    {"SIR",             UART_MDR1_MODE_SELECT_SIR},
    {"UART_AUTOBAUD",   UART_MDR1_MODE_SELECT_UART_AUTOBAUD},
    {"DISABLE",         UART_MDR1_MODE_SELECT_DISABLE},
};

static const DebugRegValue uart_uart_mdr1_sct_values[] = {
    {"THR_WRITE",   UART_MDR1_SCT_THR_WRITE},
    {"ACREG",       UART_MDR1_SCT_ACREG},
};

static const DebugRegValue uart_uart_mdr1_frame_end_mode_values[] = {
    {"FRAME_LENGTH",    UART_MDR1_FRAME_END_MODE_FRAME_LENGTH},
    {"SET_EOT",         UART_MDR1_FRAME_END_MODE_SET_EOT},
};

static const DebugRegField uart_mdr1_fields[] = {
    {"MODE_SELECT",     UART_MDR1_MODE_SELECT,      UART_MDR1_MODE_SELECT_SHIFT,    uart_uart_mdr1_mode_select_values,      ARRAY_SIZE(uart_uart_mdr1_mode_select_values)},
    {"IR_SLEEP",        UART_MDR1_IR_SLEEP,         UART_MDR1_IR_SLEEP_SHIFT,       NULL,                                   0},
    {"SCT",             UART_MDR1_SCT,              UART_MDR1_SCT_SHIFT,            uart_uart_mdr1_sct_values,              ARRAY_SIZE(uart_uart_mdr1_sct_values)},
    {"FRAME_END_MODE",  UART_MDR1_FRAME_END_MODE,   UART_MDR1_FRAME_END_MODE_SHIFT, uart_uart_mdr1_frame_end_mode_values,   ARRAY_SIZE(uart_uart_mdr1_frame_end_mode_values)},
};

static const DebugRegValue uart_uart_mdr2_sts_fifo_trig_values[] = {
    {"ENTRIES_1",   UART_MDR2_STS_FIFO_TRIG_ENTRIES_1},
    {"ENTRIES_4",   UART_MDR2_STS_FIFO_TRIG_ENTRIES_4},
    {"ENTRIES_7",   UART_MDR2_STS_FIFO_TRIG_ENTRIES_7},
    {"ENTRIES_8",   UART_MDR2_STS_FIFO_TRIG_ENTRIES_8},
};

static const DebugRegField uart_mdr2_fields[] = {
    {"STS_FIFO_TRIG",   UART_MDR2_STS_FIFO_TRIG,    UART_MDR2_STS_FIFO_TRIG_SHIFT,  uart_uart_mdr2_sts_fifo_trig_values,    ARRAY_SIZE(uart_uart_mdr2_sts_fifo_trig_values)},
    {"DIV_1_6M",        UART_MDR2_DIV_1_6M,         UART_MDR2_DIV_1_6M_SHIFT,       NULL,                                   0},
};

static const DebugRegField uart_sflsr_fields[] = {
    {"CRC_ERROR",           UART_SFLSR_CRC_ERROR,           UART_SFLSR_CRC_ERROR_SHIFT,             NULL,   0},
    {"ABORT_DETECT",        UART_SFLSR_ABORT_DETECT,        UART_SFLSR_ABORT_DETECT_SHIFT,          NULL,   0},
    {"FRAME_LENGTH_ERROR",  UART_SFLSR_FRAME_LENGTH_ERROR,  UART_SFLSR_FRAME_LENGTH_ERROR_SHIFT,    NULL,   0},
    {"OE_ERROR",            UART_SFLSR_OE_ERROR,            UART_SFLSR_OE_ERROR_SHIFT,              NULL,   0},
};

static const DebugRegField uart_txflh_fields[] = {
    {"TXFLH",   UART_TXFLH_TXFLH,   UART_TXFLH_TXFLH_SHIFT, NULL,   0},
};

static const DebugRegField uart_rxflh_fields[] = {
    {"RXFLH",   UART_RXFLH_RXFLH,   UART_RXFLH_RXFLH_SHIFT, NULL,   0},
};

static const DebugRegField uart_sfregh_fields[] = {
    {"SFREGH",  UART_SFREGH_SFREGH, UART_SFREGH_SFREGH_SHIFT,   NULL,   0},
};

static const DebugRegValue uart_uart_blr_xbof_type_values[] = {
    {"FF",  UART_BLR_XBOF_TYPE_FF},
    {"C0",  UART_BLR_XBOF_TYPE_C0},
};

static const DebugRegField uart_blr_fields[] = {
    {"XBOF_TYPE",       UART_BLR_XBOF_TYPE,         UART_BLR_XBOF_TYPE_SHIFT,       uart_uart_blr_xbof_type_values, ARRAY_SIZE(uart_uart_blr_xbof_type_values)},
    {"STS_FIFO_RESET",  UART_BLR_STS_FIFO_RESET,    UART_BLR_STS_FIFO_RESET_SHIFT,  NULL,                           0},
};

static const DebugRegValue uart_uart_uasr_speed_values[] = {
    {"NONE",        UART_UASR_SPEED_NONE},
    {"BAUD_115200", UART_UASR_SPEED_BAUD_115200},
    {"BAUD_57600",  UART_UASR_SPEED_BAUD_57600},
    {"BAUD_38400",  UART_UASR_SPEED_BAUD_38400},
    {"BAUD_28800",  UART_UASR_SPEED_BAUD_28800},
    {"BAUD_19200",  UART_UASR_SPEED_BAUD_19200},
    {"BAUD_14400",  UART_UASR_SPEED_BAUD_14400},
    {"BAUD_9600",   UART_UASR_SPEED_BAUD_9600},
    {"BAUD_4800",   UART_UASR_SPEED_BAUD_4800},
    {"BAUD_2400",   UART_UASR_SPEED_BAUD_2400},
    {"BAUD_1200",   UART_UASR_SPEED_BAUD_1200},
};

static const DebugRegValue uart_uart_uasr_bit_by_char_values[] = {
    {"BITS_7",  UART_UASR_BIT_BY_CHAR_BITS_7},
    {"BITS_8",  UART_UASR_BIT_BY_CHAR_BITS_8},
};

static const DebugRegValue uart_uart_uasr_parity_type_values[] = {
    {"NONE",    UART_UASR_PARITY_TYPE_NONE},
    {"SPACE",   UART_UASR_PARITY_TYPE_SPACE},
    {"EVEN",    UART_UASR_PARITY_TYPE_EVEN},
    {"ODD",     UART_UASR_PARITY_TYPE_ODD},
};

static const DebugRegField uart_uasr_fields[] = {
    {"SPEED",       UART_UASR_SPEED,        UART_UASR_SPEED_SHIFT,          uart_uart_uasr_speed_values,        ARRAY_SIZE(uart_uart_uasr_speed_values)},
    {"BIT_BY_CHAR", UART_UASR_BIT_BY_CHAR,  UART_UASR_BIT_BY_CHAR_SHIFT,    uart_uart_uasr_bit_by_char_values,  ARRAY_SIZE(uart_uart_uasr_bit_by_char_values)},
    {"PARITY_TYPE", UART_UASR_PARITY_TYPE,  UART_UASR_PARITY_TYPE_SHIFT,    uart_uart_uasr_parity_type_values,  ARRAY_SIZE(uart_uart_uasr_parity_type_values)},
};

static const DebugRegValue uart_uart_acreg_sd_mod_values[] = {
    {"HIGH",    UART_ACREG_SD_MOD_HIGH},
    {"LOW",     UART_ACREG_SD_MOD_LOW},
};

static const DebugRegValue uart_uart_acreg_pulse_type_values[] = {
    {"BAUD_3_16",   UART_ACREG_PULSE_TYPE_BAUD_3_16},
    {"US_1_6",      UART_ACREG_PULSE_TYPE_US_1_6},
};

static const DebugRegField uart_acreg_fields[] = {
    {"EOT_EN",          UART_ACREG_EOT_EN,          UART_ACREG_EOT_EN_SHIFT,            NULL,                               0},
    {"ABORT_EN",        UART_ACREG_ABORT_EN,        UART_ACREG_ABORT_EN_SHIFT,          NULL,                               0},
    {"SCTX_EN",         UART_ACREG_SCTX_EN,         UART_ACREG_SCTX_EN_SHIFT,           NULL,                               0},
    {"DIS_TX_UNDERRUN", UART_ACREG_DIS_TX_UNDERRUN, UART_ACREG_DIS_TX_UNDERRUN_SHIFT,   NULL,                               0},
    {"DIS_IR_RX",       UART_ACREG_DIS_IR_RX,       UART_ACREG_DIS_IR_RX_SHIFT,         NULL,                               0},
    {"SD_MOD",          UART_ACREG_SD_MOD,          UART_ACREG_SD_MOD_SHIFT,            uart_uart_acreg_sd_mod_values,      ARRAY_SIZE(uart_uart_acreg_sd_mod_values)},
    {"PULSE_TYPE",      UART_ACREG_PULSE_TYPE,      UART_ACREG_PULSE_TYPE_SHIFT,        uart_uart_acreg_pulse_type_values,  ARRAY_SIZE(uart_uart_acreg_pulse_type_values)},
};

static const DebugRegValue uart_uart_scr_dma_mode_ctl_values[] = {
    {"FCR", UART_SCR_DMA_MODE_CTL_FCR},
    {"SCR", UART_SCR_DMA_MODE_CTL_SCR},
};

static const DebugRegValue uart_uart_scr_dma_mode_2_values[] = {
    {"MODE_0",  UART_SCR_DMA_MODE_2_MODE_0},
    {"MODE_1",  UART_SCR_DMA_MODE_2_MODE_1},
    {"MODE_2",  UART_SCR_DMA_MODE_2_MODE_2},
    {"MODE_3",  UART_SCR_DMA_MODE_2_MODE_3},
};

static const DebugRegField uart_scr_fields[] = {
    {"DMA_MODE_CTL",                UART_SCR_DMA_MODE_CTL,              UART_SCR_DMA_MODE_CTL_SHIFT,                uart_uart_scr_dma_mode_ctl_values,  ARRAY_SIZE(uart_uart_scr_dma_mode_ctl_values)},
    {"DMA_MODE_2",                  UART_SCR_DMA_MODE_2,                UART_SCR_DMA_MODE_2_SHIFT,                  uart_uart_scr_dma_mode_2_values,    ARRAY_SIZE(uart_uart_scr_dma_mode_2_values)},
    {"TX_EMPTY_CTL_IT",             UART_SCR_TX_EMPTY_CTL_IT,           UART_SCR_TX_EMPTY_CTL_IT_SHIFT,             NULL,                               0},
    {"RX_CTS_DSR_WAKE_UP_ENABLE",   UART_SCR_RX_CTS_DSR_WAKE_UP_ENABLE, UART_SCR_RX_CTS_DSR_WAKE_UP_ENABLE_SHIFT,   NULL,                               0},
    {"DSR_IT",                      UART_SCR_DSR_IT,                    UART_SCR_DSR_IT_SHIFT,                      NULL,                               0},
    {"TX_TRIG_GRANU1",              UART_SCR_TX_TRIG_GRANU1,            UART_SCR_TX_TRIG_GRANU1_SHIFT,              NULL,                               0},
    {"RX_TRIG_GRANU1",              UART_SCR_RX_TRIG_GRANU1,            UART_SCR_RX_TRIG_GRANU1_SHIFT,              NULL,                               0},
};

static const DebugRegField uart_ssr_fields[] = {
    {"TX_FIFO_FULL",            UART_SSR_TX_FIFO_FULL,              UART_SSR_TX_FIFO_FULL_SHIFT,            NULL,   0},
    {"RX_CTS_DSR_WAKE_UP_STS",  UART_SSR_RX_CTS_DSR_WAKE_UP_STS,    UART_SSR_RX_CTS_DSR_WAKE_UP_STS_SHIFT,  NULL,   0},
};

static const DebugRegField uart_osc_12m_sel_fields[] = {
    {"OSC_12M_SEL", UART_OSC_12M_SEL_OSC_12M_SEL,   UART_OSC_12M_SEL_OSC_12M_SEL_SHIFT, NULL,   0},
};

static const DebugRegField uart_mvr_fields[] = {
    {"MINOR_REV",   UART_MVR_MINOR_REV, UART_MVR_MINOR_REV_SHIFT,   NULL,   0},
    {"MAJOR_REV",   UART_MVR_MAJOR_REV, UART_MVR_MAJOR_REV_SHIFT,   NULL,   0},
};

static const DebugReg uart_regs[] = {
    {"DLL",         UART_DLL,           NULL,                       0},
    {"RHR",         UART_RHR,           NULL,                       0},
    {"THR",         UART_THR,           NULL,                       0},
    {"DLH",         UART_DLH,           NULL,                       0},
    {"IER",         UART_IER,           uart_ier_fields,            ARRAY_SIZE(uart_ier_fields)},
    {"EFR",         UART_EFR,           uart_efr_fields,            ARRAY_SIZE(uart_efr_fields)},
    {"FCR",         UART_FCR,           uart_fcr_fields,            ARRAY_SIZE(uart_fcr_fields)},
    {"IIR",         UART_IIR,           uart_iir_fields,            ARRAY_SIZE(uart_iir_fields)},
    {"LCR",         UART_LCR,           uart_lcr_fields,            ARRAY_SIZE(uart_lcr_fields)},
    {"LCR_MODE",    UART_LCR_MODE,      uart_lcr_mode_fields,       ARRAY_SIZE(uart_lcr_mode_fields)},
    {"MCR",         UART_MCR,           uart_mcr_fields,            ARRAY_SIZE(uart_mcr_fields)},
    {"XON1",        UART_XON1,          NULL,                       0},
    {"LSR",         UART_LSR,           uart_lsr_fields,            ARRAY_SIZE(uart_lsr_fields)},
    {"SIR_LSR",     UART_SIR_LSR,       uart_sir_lsr_fields,        ARRAY_SIZE(uart_sir_lsr_fields)},
    {"XON2",        UART_XON2,          NULL,                       0},
    {"MSR",         UART_MSR,           uart_msr_fields,            ARRAY_SIZE(uart_msr_fields)},
    {"TCR",         UART_TCR,           uart_tcr_fields,            ARRAY_SIZE(uart_tcr_fields)},
    {"XOFF1",       UART_XOFF1,         NULL,                       0},
    {"SPR",         UART_SPR,           NULL,                       0},
    {"TLR",         UART_TLR,           uart_tlr_fields,            ARRAY_SIZE(uart_tlr_fields)},
    {"XOFF2",       UART_XOFF2,         NULL,                       0},
    {"MDR1",        UART_MDR1,          uart_mdr1_fields,           ARRAY_SIZE(uart_mdr1_fields)},
    {"MDR2",        UART_MDR2,          uart_mdr2_fields,           ARRAY_SIZE(uart_mdr2_fields)},
    {"SFLSR",       UART_SFLSR,         uart_sflsr_fields,          ARRAY_SIZE(uart_sflsr_fields)},
    {"TXFLL",       UART_TXFLL,         NULL,                       0},
    {"RESUME",      UART_RESUME,        NULL,                       0},
    {"TXFLH",       UART_TXFLH,         uart_txflh_fields,          ARRAY_SIZE(uart_txflh_fields)},
    {"RXFLL",       UART_RXFLL,         NULL,                       0},
    {"SFREGL",      UART_SFREGL,        NULL,                       0},
    {"RXFLH",       UART_RXFLH,         uart_rxflh_fields,          ARRAY_SIZE(uart_rxflh_fields)},
    {"SFREGH",      UART_SFREGH,        uart_sfregh_fields,         ARRAY_SIZE(uart_sfregh_fields)},
    {"BLR",         UART_BLR,           uart_blr_fields,            ARRAY_SIZE(uart_blr_fields)},
    {"UASR",        UART_UASR,          uart_uasr_fields,           ARRAY_SIZE(uart_uasr_fields)},
    {"ACREG",       UART_ACREG,         uart_acreg_fields,          ARRAY_SIZE(uart_acreg_fields)},
    {"DIV16",       UART_DIV16,         NULL,                       0},
    {"SCR",         UART_SCR,           uart_scr_fields,            ARRAY_SIZE(uart_scr_fields)},
    {"SSR",         UART_SSR,           uart_ssr_fields,            ARRAY_SIZE(uart_ssr_fields)},
    {"EBLR",        UART_EBLR,          NULL,                       0},
    {"OSC_12M_SEL", UART_OSC_12M_SEL,   uart_osc_12m_sel_fields,    ARRAY_SIZE(uart_osc_12m_sel_fields)},
    {"MVR",         UART_MVR,           uart_mvr_fields,            ARRAY_SIZE(uart_mvr_fields)},
};

const DebugRegs ti_uart_debug_regs = {
    .regs = uart_regs,
    .count = ARRAY_SIZE(uart_regs),
    .reg_size = 4,
    .addr_digits = 8,
};
