#include "qemu/osdep.h"
#include "regs.h"

static const DebugRegField uart_mr1_fields[] = {
    {"AUTO_RFR_LEVEL0", UART_MR1_AUTO_RFR_LEVEL0,   UART_MR1_AUTO_RFR_LEVEL0_SHIFT, NULL,   0},
    {"CTS_CTL",         UART_MR1_CTS_CTL,           UART_MR1_CTS_CTL_SHIFT,         NULL,   0},
    {"RX_RDY_CTL",      UART_MR1_RX_RDY_CTL,        UART_MR1_RX_RDY_CTL_SHIFT,      NULL,   0},
    {"AUTO_RFR_LEVEL1", UART_MR1_AUTO_RFR_LEVEL1,   UART_MR1_AUTO_RFR_LEVEL1_SHIFT, NULL,   0},
};

static const DebugRegValue uart_uart_mr2_parity_mode_values[] = {
    {"NONE",    UART_MR2_PARITY_MODE_NONE},
    {"ODD",     UART_MR2_PARITY_MODE_ODD},
    {"EVEN",    UART_MR2_PARITY_MODE_EVEN},
    {"SPACE",   UART_MR2_PARITY_MODE_SPACE},
};

static const DebugRegValue uart_uart_mr2_stop_bit_len_values[] = {
    {"STOP_0_563",  UART_MR2_STOP_BIT_LEN_STOP_0_563},
    {"STOP_1",      UART_MR2_STOP_BIT_LEN_STOP_1},
    {"STOP_1_563",  UART_MR2_STOP_BIT_LEN_STOP_1_563},
    {"STOP_2",      UART_MR2_STOP_BIT_LEN_STOP_2},
};

static const DebugRegValue uart_uart_mr2_bits_per_char_values[] = {
    {"BITS_5",  UART_MR2_BITS_PER_CHAR_BITS_5},
    {"BITS_6",  UART_MR2_BITS_PER_CHAR_BITS_6},
    {"BITS_7",  UART_MR2_BITS_PER_CHAR_BITS_7},
    {"BITS_8",  UART_MR2_BITS_PER_CHAR_BITS_8},
};

static const DebugRegField uart_mr2_fields[] = {
    {"PARITY_MODE",     UART_MR2_PARITY_MODE,   UART_MR2_PARITY_MODE_SHIFT,     uart_uart_mr2_parity_mode_values,   ARRAY_SIZE(uart_uart_mr2_parity_mode_values)},
    {"STOP_BIT_LEN",    UART_MR2_STOP_BIT_LEN,  UART_MR2_STOP_BIT_LEN_SHIFT,    uart_uart_mr2_stop_bit_len_values,  ARRAY_SIZE(uart_uart_mr2_stop_bit_len_values)},
    {"BITS_PER_CHAR",   UART_MR2_BITS_PER_CHAR, UART_MR2_BITS_PER_CHAR_SHIFT,   uart_uart_mr2_bits_per_char_values, ARRAY_SIZE(uart_uart_mr2_bits_per_char_values)},
    {"ERROR_MODE",      UART_MR2_ERROR_MODE,    UART_MR2_ERROR_MODE_SHIFT,      NULL,                               0},
};

static const DebugRegField uart_csr_fields[] = {
    {"TX_CLK_SEL",  UART_CSR_TX_CLK_SEL,    UART_CSR_TX_CLK_SEL_SHIFT,  NULL,   0},
    {"RX_CLK_SEL",  UART_CSR_RX_CLK_SEL,    UART_CSR_RX_CLK_SEL_SHIFT,  NULL,   0},
};

static const DebugRegField uart_sr_fields[] = {
    {"RXRDY",           UART_SR_RXRDY,          UART_SR_RXRDY_SHIFT,            NULL,   0},
    {"RXFULL",          UART_SR_RXFULL,         UART_SR_RXFULL_SHIFT,           NULL,   0},
    {"TXRDY",           UART_SR_TXRDY,          UART_SR_TXRDY_SHIFT,            NULL,   0},
    {"TXEMT",           UART_SR_TXEMT,          UART_SR_TXEMT_SHIFT,            NULL,   0},
    {"UART_OVERRUN",    UART_SR_UART_OVERRUN,   UART_SR_UART_OVERRUN_SHIFT,     NULL,   0},
    {"PAR_FRAME_ERR",   UART_SR_PAR_FRAME_ERR,  UART_SR_PAR_FRAME_ERR_SHIFT,    NULL,   0},
    {"RX_BREAK",        UART_SR_RX_BREAK,       UART_SR_RX_BREAK_SHIFT,         NULL,   0},
    {"HUNT_CHAR",       UART_SR_HUNT_CHAR,      UART_SR_HUNT_CHAR_SHIFT,        NULL,   0},
};

static const DebugRegValue uart_uart_cr_channel_command_values[] = {
    {"NULL",            UART_CR_CHANNEL_COMMAND_NULL},
    {"RESET_RX",        UART_CR_CHANNEL_COMMAND_RESET_RX},
    {"RESET_TX",        UART_CR_CHANNEL_COMMAND_RESET_TX},
    {"RESET_ERROR",     UART_CR_CHANNEL_COMMAND_RESET_ERROR},
    {"RESET_BREAK_INT", UART_CR_CHANNEL_COMMAND_RESET_BREAK_INT},
    {"START_BREAK",     UART_CR_CHANNEL_COMMAND_START_BREAK},
    {"STOP_BREAK",      UART_CR_CHANNEL_COMMAND_STOP_BREAK},
    {"RESET_CTS_N",     UART_CR_CHANNEL_COMMAND_RESET_CTS_N},
    {"RESET_TX_ERROR",  UART_CR_CHANNEL_COMMAND_RESET_TX_ERROR},
    {"PACKET_MODE",     UART_CR_CHANNEL_COMMAND_PACKET_MODE},
    {"RESET_MODE",      UART_CR_CHANNEL_COMMAND_RESET_MODE},
    {"SET_RFR_N",       UART_CR_CHANNEL_COMMAND_SET_RFR_N},
    {"RESET_RFR_N",     UART_CR_CHANNEL_COMMAND_RESET_RFR_N},
};

static const DebugRegField uart_cr_fields[] = {
    {"RX_EN",           UART_CR_RX_EN,              UART_CR_RX_EN_SHIFT,            NULL,                                   0},
    {"RX_DISABLE",      UART_CR_RX_DISABLE,         UART_CR_RX_DISABLE_SHIFT,       NULL,                                   0},
    {"TX_EN",           UART_CR_TX_EN,              UART_CR_TX_EN_SHIFT,            NULL,                                   0},
    {"TX_DISABLE",      UART_CR_TX_DISABLE,         UART_CR_TX_DISABLE_SHIFT,       NULL,                                   0},
    {"CHANNEL_COMMAND", UART_CR_CHANNEL_COMMAND,    UART_CR_CHANNEL_COMMAND_SHIFT,  uart_uart_cr_channel_command_values,    ARRAY_SIZE(uart_uart_cr_channel_command_values)},
};

static const DebugRegField uart_imr_fields[] = {
    {"TXLEV",       UART_IMR_TXLEV,         UART_IMR_TXLEV_SHIFT,       NULL,   0},
    {"RXHUNT",      UART_IMR_RXHUNT,        UART_IMR_RXHUNT_SHIFT,      NULL,   0},
    {"RXBREAK",     UART_IMR_RXBREAK,       UART_IMR_RXBREAK_SHIFT,     NULL,   0},
    {"RXSTALE",     UART_IMR_RXSTALE,       UART_IMR_RXSTALE_SHIFT,     NULL,   0},
    {"RXLEV",       UART_IMR_RXLEV,         UART_IMR_RXLEV_SHIFT,       NULL,   0},
    {"DELTA_CTS",   UART_IMR_DELTA_CTS,     UART_IMR_DELTA_CTS_SHIFT,   NULL,   0},
    {"CURRENT_CTS", UART_IMR_CURRENT_CTS,   UART_IMR_CURRENT_CTS_SHIFT, NULL,   0},
    {"TX_ERROR",    UART_IMR_TX_ERROR,      UART_IMR_TX_ERROR_SHIFT,    NULL,   0},
};

static const DebugRegField uart_isr_fields[] = {
    {"TXLEV",       UART_ISR_TXLEV,         UART_ISR_TXLEV_SHIFT,       NULL,   0},
    {"RXHUNT",      UART_ISR_RXHUNT,        UART_ISR_RXHUNT_SHIFT,      NULL,   0},
    {"RXBREAK",     UART_ISR_RXBREAK,       UART_ISR_RXBREAK_SHIFT,     NULL,   0},
    {"RXSTALE",     UART_ISR_RXSTALE,       UART_ISR_RXSTALE_SHIFT,     NULL,   0},
    {"RXLEV",       UART_ISR_RXLEV,         UART_ISR_RXLEV_SHIFT,       NULL,   0},
    {"DELTA_CTS",   UART_ISR_DELTA_CTS,     UART_ISR_DELTA_CTS_SHIFT,   NULL,   0},
    {"CURRENT_CTS", UART_ISR_CURRENT_CTS,   UART_ISR_CURRENT_CTS_SHIFT, NULL,   0},
    {"TX_ERROR",    UART_ISR_TX_ERROR,      UART_ISR_TX_ERROR_SHIFT,    NULL,   0},
};

static const DebugRegField uart_ipr_fields[] = {
    {"STALE_TIMEOUT_LSB",   UART_IPR_STALE_TIMEOUT_LSB, UART_IPR_STALE_TIMEOUT_LSB_SHIFT,   NULL,   0},
    {"RXSTALE_LAST",        UART_IPR_RXSTALE_LAST,      UART_IPR_RXSTALE_LAST_SHIFT,        NULL,   0},
    {"SAMPLE_DATA",         UART_IPR_SAMPLE_DATA,       UART_IPR_SAMPLE_DATA_SHIFT,         NULL,   0},
    {"STALE_TIMEOUT_MSB",   UART_IPR_STALE_TIMEOUT_MSB, UART_IPR_STALE_TIMEOUT_MSB_SHIFT,   NULL,   0},
};

static const DebugRegField uart_tfwr_fields[] = {
    {"TFW", UART_TFWR_TFW,  UART_TFWR_TFW_SHIFT,    NULL,   0},
};

static const DebugRegField uart_rfwr_fields[] = {
    {"RFW", UART_RFWR_RFW,  UART_RFWR_RFW_SHIFT,    NULL,   0},
};

static const DebugRegField uart_hcr_fields[] = {
    {"DATA",    UART_HCR_DATA,  UART_HCR_DATA_SHIFT,    NULL,   0},
};

static const DebugRegField uart_mreg_fields[] = {
    {"DATA",    UART_MREG_DATA, UART_MREG_DATA_SHIFT,   NULL,   0},
};

static const DebugRegField uart_nreg_fields[] = {
    {"DATA",    UART_NREG_DATA, UART_NREG_DATA_SHIFT,   NULL,   0},
};

static const DebugRegField uart_dreg_fields[] = {
    {"DATA",    UART_DREG_DATA, UART_DREG_DATA_SHIFT,   NULL,   0},
};

static const DebugRegField uart_irda_fields[] = {
    {"IRDA_EN",         UART_IRDA_IRDA_EN,          UART_IRDA_IRDA_EN_SHIFT,        NULL,   0},
    {"INVERT_IRDA_RX",  UART_IRDA_INVERT_IRDA_RX,   UART_IRDA_INVERT_IRDA_RX_SHIFT, NULL,   0},
    {"INVERT_IRDA_TX",  UART_IRDA_INVERT_IRDA_TX,   UART_IRDA_INVERT_IRDA_TX_SHIFT, NULL,   0},
    {"IRDA_LOOPBACK",   UART_IRDA_IRDA_LOOPBACK,    UART_IRDA_IRDA_LOOPBACK_SHIFT,  NULL,   0},
};

static const DebugRegField uart_sim_cfg_fields[] = {
    {"SIM_SEL",             UART_SIM_CFG_SIM_SEL,           UART_SIM_CFG_SIM_SEL_SHIFT,             NULL,   0},
    {"INV_D",               UART_SIM_CFG_INV_D,             UART_SIM_CFG_INV_D_SHIFT,               NULL,   0},
    {"SWAP_D",              UART_SIM_CFG_SWAP_D,            UART_SIM_CFG_SWAP_D_SHIFT,              NULL,   0},
    {"MASK_RX",             UART_SIM_CFG_MASK_RX,           UART_SIM_CFG_MASK_RX_SHIFT,             NULL,   0},
    {"SIM_CLK_SEL",         UART_SIM_CFG_SIM_CLK_SEL,       UART_SIM_CFG_SIM_CLK_SEL_SHIFT,         NULL,   0},
    {"SIM_CLK_STOP_HIGH",   UART_SIM_CFG_SIM_CLK_STOP_HIGH, UART_SIM_CFG_SIM_CLK_STOP_HIGH_SHIFT,   NULL,   0},
    {"SIM_CLK_TD8_SEL",     UART_SIM_CFG_SIM_CLK_TD8_SEL,   UART_SIM_CFG_SIM_CLK_TD8_SEL_SHIFT,     NULL,   0},
    {"SIM_CLK_ON",          UART_SIM_CFG_SIM_CLK_ON,        UART_SIM_CFG_SIM_CLK_ON_SHIFT,          NULL,   0},
    {"SIM_STOP_BIT_LEN",    UART_SIM_CFG_SIM_STOP_BIT_LEN,  UART_SIM_CFG_SIM_STOP_BIT_LEN_SHIFT,    NULL,   0},
    {"UIM_RX_MODE",         UART_SIM_CFG_UIM_RX_MODE,       UART_SIM_CFG_UIM_RX_MODE_SHIFT,         NULL,   0},
    {"UIM_TX_MODE",         UART_SIM_CFG_UIM_TX_MODE,       UART_SIM_CFG_UIM_TX_MODE_SHIFT,         NULL,   0},
};

static const DebugRegField uart_uart1_clk_en_fields[] = {
    {"EN",  UART_UART1_CLK_EN_EN,   UART_UART1_CLK_EN_EN_SHIFT, NULL,   0},
};

static const DebugRegField uart_clk_en_fields[] = {
    {"EN",  UART_CLK_EN_EN, UART_CLK_EN_EN_SHIFT,   NULL,   0},
};

static const DebugReg uart_regs[] = {
    {"MR1",             UART_MR1,           uart_mr1_fields,            ARRAY_SIZE(uart_mr1_fields)},
    {"MR2",             UART_MR2,           uart_mr2_fields,            ARRAY_SIZE(uart_mr2_fields)},
    {"CSR",             UART_CSR,           uart_csr_fields,            ARRAY_SIZE(uart_csr_fields)},
    {"SR",              UART_SR,            uart_sr_fields,             ARRAY_SIZE(uart_sr_fields)},
    {"TF",              UART_TF,            NULL,                       0},
    {"RF",              UART_RF,            NULL,                       0},
    {"CR",              UART_CR,            uart_cr_fields,             ARRAY_SIZE(uart_cr_fields)},
    {"IMR",             UART_IMR,           uart_imr_fields,            ARRAY_SIZE(uart_imr_fields)},
    {"ISR",             UART_ISR,           uart_isr_fields,            ARRAY_SIZE(uart_isr_fields)},
    {"MISR",            UART_MISR,          NULL,                       0},
    {"IPR",             UART_IPR,           uart_ipr_fields,            ARRAY_SIZE(uart_ipr_fields)},
    {"TFWR",            UART_TFWR,          uart_tfwr_fields,           ARRAY_SIZE(uart_tfwr_fields)},
    {"RFWR",            UART_RFWR,          uart_rfwr_fields,           ARRAY_SIZE(uart_rfwr_fields)},
    {"HCR",             UART_HCR,           uart_hcr_fields,            ARRAY_SIZE(uart_hcr_fields)},
    {"MREG",            UART_MREG,          uart_mreg_fields,           ARRAY_SIZE(uart_mreg_fields)},
    {"NREG",            UART_NREG,          uart_nreg_fields,           ARRAY_SIZE(uart_nreg_fields)},
    {"DREG",            UART_DREG,          uart_dreg_fields,           ARRAY_SIZE(uart_dreg_fields)},
    {"IRDA",            UART_IRDA,          uart_irda_fields,           ARRAY_SIZE(uart_irda_fields)},
    {"SIM_CFG",         UART_SIM_CFG,       uart_sim_cfg_fields,        ARRAY_SIZE(uart_sim_cfg_fields)},
    {"UART1_CLK_EN",    UART_UART1_CLK_EN,  uart_uart1_clk_en_fields,   ARRAY_SIZE(uart_uart1_clk_en_fields)},
    {"CLK_EN",          UART_CLK_EN,        uart_clk_en_fields,         ARRAY_SIZE(uart_clk_en_fields)},
};

const DebugRegs qcom_uart_debug_regs = {
    .regs = uart_regs,
    .count = ARRAY_SIZE(uart_regs),
    .reg_size = 4,
    .addr_digits = 8,
};
