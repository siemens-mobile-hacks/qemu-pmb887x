#include "qemu/osdep.h"
#include "regs.h"

static const DebugRegValue microwire_microwire_csr_index_values[] = {
    {"CS0", MICROWIRE_CSR_INDEX_CS0},
    {"CS3", MICROWIRE_CSR_INDEX_CS3},
};

static const DebugRegField microwire_csr_fields[] = {
    {"NB_BITS_RD",  MICROWIRE_CSR_NB_BITS_RD,   MICROWIRE_CSR_NB_BITS_RD_SHIFT, NULL,                                   0},
    {"NB_BITS_WR",  MICROWIRE_CSR_NB_BITS_WR,   MICROWIRE_CSR_NB_BITS_WR_SHIFT, NULL,                                   0},
    {"INDEX",       MICROWIRE_CSR_INDEX,        MICROWIRE_CSR_INDEX_SHIFT,      microwire_microwire_csr_index_values,   ARRAY_SIZE(microwire_microwire_csr_index_values)},
    {"CS_CMD",      MICROWIRE_CSR_CS_CMD,       MICROWIRE_CSR_CS_CMD_SHIFT,     NULL,                                   0},
    {"START",       MICROWIRE_CSR_START,        MICROWIRE_CSR_START_SHIFT,      NULL,                                   0},
    {"CSRB",        MICROWIRE_CSR_CSRB,         MICROWIRE_CSR_CSRB_SHIFT,       NULL,                                   0},
    {"RDRB",        MICROWIRE_CSR_RDRB,         MICROWIRE_CSR_RDRB_SHIFT,       NULL,                                   0},
};

static const DebugRegValue microwire_microwire_sr1_cs0_edge_rd_values[] = {
    {"FALLING", MICROWIRE_SR1_CS0_EDGE_RD_FALLING},
    {"RISING",  MICROWIRE_SR1_CS0_EDGE_RD_RISING},
};

static const DebugRegValue microwire_microwire_sr1_cs0_edge_wr_values[] = {
    {"FALLING", MICROWIRE_SR1_CS0_EDGE_WR_FALLING},
    {"RISING",  MICROWIRE_SR1_CS0_EDGE_WR_RISING},
};

static const DebugRegValue microwire_microwire_sr1_cs0_frq_values[] = {
    {"F_INT_DIV2",  MICROWIRE_SR1_CS0_FRQ_F_INT_DIV2},
    {"F_INT_DIV4",  MICROWIRE_SR1_CS0_FRQ_F_INT_DIV4},
    {"F_INT_DIV8",  MICROWIRE_SR1_CS0_FRQ_F_INT_DIV8},
};

static const DebugRegField microwire_sr1_fields[] = {
    {"CS0_EDGE_RD", MICROWIRE_SR1_CS0_EDGE_RD,  MICROWIRE_SR1_CS0_EDGE_RD_SHIFT,    microwire_microwire_sr1_cs0_edge_rd_values, ARRAY_SIZE(microwire_microwire_sr1_cs0_edge_rd_values)},
    {"CS0_EDGE_WR", MICROWIRE_SR1_CS0_EDGE_WR,  MICROWIRE_SR1_CS0_EDGE_WR_SHIFT,    microwire_microwire_sr1_cs0_edge_wr_values, ARRAY_SIZE(microwire_microwire_sr1_cs0_edge_wr_values)},
    {"CS0CS_LVL",   MICROWIRE_SR1_CS0CS_LVL,    MICROWIRE_SR1_CS0CS_LVL_SHIFT,      NULL,                                       0},
    {"CS0_FRQ",     MICROWIRE_SR1_CS0_FRQ,      MICROWIRE_SR1_CS0_FRQ_SHIFT,        microwire_microwire_sr1_cs0_frq_values,     ARRAY_SIZE(microwire_microwire_sr1_cs0_frq_values)},
    {"CS0_CHK",     MICROWIRE_SR1_CS0_CHK,      MICROWIRE_SR1_CS0_CHK_SHIFT,        NULL,                                       0},
};

static const DebugRegValue microwire_microwire_sr2_cs3_edge_rd_values[] = {
    {"FALLING", MICROWIRE_SR2_CS3_EDGE_RD_FALLING},
    {"RISING",  MICROWIRE_SR2_CS3_EDGE_RD_RISING},
};

static const DebugRegValue microwire_microwire_sr2_cs3_edge_wr_values[] = {
    {"FALLING", MICROWIRE_SR2_CS3_EDGE_WR_FALLING},
    {"RISING",  MICROWIRE_SR2_CS3_EDGE_WR_RISING},
};

static const DebugRegValue microwire_microwire_sr2_cs3_frq_values[] = {
    {"F_INT_DIV2",  MICROWIRE_SR2_CS3_FRQ_F_INT_DIV2},
    {"F_INT_DIV4",  MICROWIRE_SR2_CS3_FRQ_F_INT_DIV4},
    {"F_INT_DIV8",  MICROWIRE_SR2_CS3_FRQ_F_INT_DIV8},
};

static const DebugRegField microwire_sr2_fields[] = {
    {"CS3_EDGE_RD", MICROWIRE_SR2_CS3_EDGE_RD,  MICROWIRE_SR2_CS3_EDGE_RD_SHIFT,    microwire_microwire_sr2_cs3_edge_rd_values, ARRAY_SIZE(microwire_microwire_sr2_cs3_edge_rd_values)},
    {"CS3_EDGE_WR", MICROWIRE_SR2_CS3_EDGE_WR,  MICROWIRE_SR2_CS3_EDGE_WR_SHIFT,    microwire_microwire_sr2_cs3_edge_wr_values, ARRAY_SIZE(microwire_microwire_sr2_cs3_edge_wr_values)},
    {"CS3CS_LVL",   MICROWIRE_SR2_CS3CS_LVL,    MICROWIRE_SR2_CS3CS_LVL_SHIFT,      NULL,                                       0},
    {"CS3_FRQ",     MICROWIRE_SR2_CS3_FRQ,      MICROWIRE_SR2_CS3_FRQ_SHIFT,        microwire_microwire_sr2_cs3_frq_values,     ARRAY_SIZE(microwire_microwire_sr2_cs3_frq_values)},
    {"CS3_CHK",     MICROWIRE_SR2_CS3_CHK,      MICROWIRE_SR2_CS3_CHK_SHIFT,        NULL,                                       0},
};

static const DebugRegValue microwire_microwire_sr3_ck_freq_values[] = {
    {"DIV2",    MICROWIRE_SR3_CK_FREQ_DIV2},
    {"DIV4",    MICROWIRE_SR3_CK_FREQ_DIV4},
    {"DIV7",    MICROWIRE_SR3_CK_FREQ_DIV7},
    {"DIV10",   MICROWIRE_SR3_CK_FREQ_DIV10},
};

static const DebugRegField microwire_sr3_fields[] = {
    {"CLK_EN",  MICROWIRE_SR3_CLK_EN,   MICROWIRE_SR3_CLK_EN_SHIFT,     NULL,                                   0},
    {"CK_FREQ", MICROWIRE_SR3_CK_FREQ,  MICROWIRE_SR3_CK_FREQ_SHIFT,    microwire_microwire_sr3_ck_freq_values, ARRAY_SIZE(microwire_microwire_sr3_ck_freq_values)},
};

static const DebugRegField microwire_sr4_fields[] = {
    {"CLK_IN",  MICROWIRE_SR4_CLK_IN,   MICROWIRE_SR4_CLK_IN_SHIFT, NULL,   0},
};

static const DebugRegField microwire_sr5_fields[] = {
    {"DMA_TX_EN",       MICROWIRE_SR5_DMA_TX_EN,        MICROWIRE_SR5_DMA_TX_EN_SHIFT,          NULL,   0},
    {"IT_EN",           MICROWIRE_SR5_IT_EN,            MICROWIRE_SR5_IT_EN_SHIFT,              NULL,   0},
    {"AUTO_TX_EN",      MICROWIRE_SR5_AUTO_TX_EN,       MICROWIRE_SR5_AUTO_TX_EN_SHIFT,         NULL,   0},
    {"CS_TOGGLE_TX_EN", MICROWIRE_SR5_CS_TOGGLE_TX_EN,  MICROWIRE_SR5_CS_TOGGLE_TX_EN_SHIFT,    NULL,   0},
};

static const DebugReg microwire_regs[] = {
    {"RDR", MICROWIRE_RDR,  NULL,                   0},
    {"TDR", MICROWIRE_TDR,  NULL,                   0},
    {"CSR", MICROWIRE_CSR,  microwire_csr_fields,   ARRAY_SIZE(microwire_csr_fields)},
    {"SR1", MICROWIRE_SR1,  microwire_sr1_fields,   ARRAY_SIZE(microwire_sr1_fields)},
    {"SR2", MICROWIRE_SR2,  microwire_sr2_fields,   ARRAY_SIZE(microwire_sr2_fields)},
    {"SR3", MICROWIRE_SR3,  microwire_sr3_fields,   ARRAY_SIZE(microwire_sr3_fields)},
    {"SR4", MICROWIRE_SR4,  microwire_sr4_fields,   ARRAY_SIZE(microwire_sr4_fields)},
    {"SR5", MICROWIRE_SR5,  microwire_sr5_fields,   ARRAY_SIZE(microwire_sr5_fields)},
};

const DebugRegs ti_microwire_debug_regs = {
    .regs = microwire_regs,
    .count = ARRAY_SIZE(microwire_regs),
    .reg_size = 4,
    .addr_digits = 8,
};
