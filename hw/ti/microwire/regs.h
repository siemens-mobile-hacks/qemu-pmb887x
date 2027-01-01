#pragma once

#include "qemu/debug-regs.h"

// MICROWIRE
// MICROWIRE serial interface (SPRU686 section 1.1, Table 1)
#define MICROWIRE_IO_SIZE                   0x0000001C
/* Receive data, LSB aligned (read) */
#define MICROWIRE_RDR                       0x00

/* Transmit data, MSB aligned (write) */
#define MICROWIRE_TDR                       0x00

/* Control and status */
#define MICROWIRE_CSR                       0x04
#define MICROWIRE_CSR_NB_BITS_RD            (0x1F << 0)  // Number of bits to receive
#define MICROWIRE_CSR_NB_BITS_RD_SHIFT      0
#define MICROWIRE_CSR_NB_BITS_WR            (0x1F << 5)  // Number of bits to transmit
#define MICROWIRE_CSR_NB_BITS_WR_SHIFT      5
#define MICROWIRE_CSR_INDEX                 (0x3 << 10)  // Index of the external device
#define MICROWIRE_CSR_INDEX_SHIFT           10
#define MICROWIRE_CSR_INDEX_CS0             0x0
#define MICROWIRE_CSR_INDEX_CS3             0xC00
#define MICROWIRE_CSR_CS_CMD                (1 << 12)    // Set the chip-select of the selected device to its active level
#define MICROWIRE_CSR_CS_CMD_SHIFT          12
#define MICROWIRE_CSR_START                 (1 << 13)    // Start a write and/or read process
#define MICROWIRE_CSR_START_SHIFT           13
#define MICROWIRE_CSR_CSRB                  (1 << 14)    // CSR busy
#define MICROWIRE_CSR_CSRB_SHIFT            14
#define MICROWIRE_CSR_RDRB                  (1 << 15)    // RDR full
#define MICROWIRE_CSR_RDRB_SHIFT            15

/* Setup register 1 (CS0) */
#define MICROWIRE_SR1                       0x08
#define MICROWIRE_SR1_CS0_EDGE_RD           (1 << 0)     // SCLK edge to read DI
#define MICROWIRE_SR1_CS0_EDGE_RD_SHIFT     0
#define MICROWIRE_SR1_CS0_EDGE_RD_FALLING   0x0
#define MICROWIRE_SR1_CS0_EDGE_RD_RISING    0x1
#define MICROWIRE_SR1_CS0_EDGE_WR           (1 << 1)     // SCLK edge to write DO
#define MICROWIRE_SR1_CS0_EDGE_WR_SHIFT     1
#define MICROWIRE_SR1_CS0_EDGE_WR_FALLING   0x0
#define MICROWIRE_SR1_CS0_EDGE_WR_RISING    0x2
#define MICROWIRE_SR1_CS0CS_LVL             (1 << 2)     // Active level of CS0
#define MICROWIRE_SR1_CS0CS_LVL_SHIFT       2
#define MICROWIRE_SR1_CS0_FRQ               (0x3 << 3)   // SCLK frequency with CS0 selected
#define MICROWIRE_SR1_CS0_FRQ_SHIFT         3
#define MICROWIRE_SR1_CS0_FRQ_F_INT_DIV2    0x0
#define MICROWIRE_SR1_CS0_FRQ_F_INT_DIV4    0x8
#define MICROWIRE_SR1_CS0_FRQ_F_INT_DIV8    0x10
#define MICROWIRE_SR1_CS0_CHK               (1 << 5)     // Wait for DI high before a write
#define MICROWIRE_SR1_CS0_CHK_SHIFT         5

/* Setup register 2 (CS3) */
#define MICROWIRE_SR2                       0x0C
#define MICROWIRE_SR2_CS3_EDGE_RD           (1 << 6)     // SCLK edge to read DI
#define MICROWIRE_SR2_CS3_EDGE_RD_SHIFT     6
#define MICROWIRE_SR2_CS3_EDGE_RD_FALLING   0x0
#define MICROWIRE_SR2_CS3_EDGE_RD_RISING    0x40
#define MICROWIRE_SR2_CS3_EDGE_WR           (1 << 7)     // SCLK edge to write DO
#define MICROWIRE_SR2_CS3_EDGE_WR_SHIFT     7
#define MICROWIRE_SR2_CS3_EDGE_WR_FALLING   0x0
#define MICROWIRE_SR2_CS3_EDGE_WR_RISING    0x80
#define MICROWIRE_SR2_CS3CS_LVL             (1 << 8)     // Active level of CS3
#define MICROWIRE_SR2_CS3CS_LVL_SHIFT       8
#define MICROWIRE_SR2_CS3_FRQ               (0x3 << 9)   // SCLK frequency with CS3 selected
#define MICROWIRE_SR2_CS3_FRQ_SHIFT         9
#define MICROWIRE_SR2_CS3_FRQ_F_INT_DIV2    0x0
#define MICROWIRE_SR2_CS3_FRQ_F_INT_DIV4    0x200
#define MICROWIRE_SR2_CS3_FRQ_F_INT_DIV8    0x400
#define MICROWIRE_SR2_CS3_CHK               (1 << 11)    // Wait for DI high before a write
#define MICROWIRE_SR2_CS3_CHK_SHIFT         11

/* Setup register 3 (internal clock) */
#define MICROWIRE_SR3                       0x10
#define MICROWIRE_SR3_CLK_EN                (1 << 0)     // Internal clock enable
#define MICROWIRE_SR3_CLK_EN_SHIFT          0
#define MICROWIRE_SR3_CK_FREQ               (0x3 << 1)   // Internal clock F_INT
#define MICROWIRE_SR3_CK_FREQ_SHIFT         1
#define MICROWIRE_SR3_CK_FREQ_DIV2          0x0
#define MICROWIRE_SR3_CK_FREQ_DIV4          0x2
#define MICROWIRE_SR3_CK_FREQ_DIV7          0x4
#define MICROWIRE_SR3_CK_FREQ_DIV10         0x6

/* Setup register 4 (serial clock polarity) */
#define MICROWIRE_SR4                       0x14
#define MICROWIRE_SR4_CLK_IN                (1 << 0)     // Serial clock inverted
#define MICROWIRE_SR4_CLK_IN_SHIFT          0

/* Setup register 5 (modes) */
#define MICROWIRE_SR5                       0x18
#define MICROWIRE_SR5_DMA_TX_EN             (1 << 0)     // DMA transmit mode enable
#define MICROWIRE_SR5_DMA_TX_EN_SHIFT       0
#define MICROWIRE_SR5_IT_EN                 (1 << 1)     // Interrupt on each transferred word
#define MICROWIRE_SR5_IT_EN_SHIFT           1
#define MICROWIRE_SR5_AUTO_TX_EN            (1 << 2)     // Autotransmit mode enable
#define MICROWIRE_SR5_AUTO_TX_EN_SHIFT      2
#define MICROWIRE_SR5_CS_TOGGLE_TX_EN       (1 << 3)     // CS toggle transmit mode enable (autotransmit only)
#define MICROWIRE_SR5_CS_TOGGLE_TX_EN_SHIFT 3

extern const DebugRegs ti_microwire_debug_regs;
