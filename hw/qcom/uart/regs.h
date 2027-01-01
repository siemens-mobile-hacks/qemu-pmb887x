#pragma once

#include "qemu/debug-regs.h"

// UART
// UART with 512-byte FIFOs
#define UART_IO_SIZE                            0x00000054
/* Mode 1 */
#define UART_MR1                                0x00
#define UART_MR1_AUTO_RFR_LEVEL0                (0x3F << 0)      // RX FIFO level that deasserts RFR_N, bits 5:0
#define UART_MR1_AUTO_RFR_LEVEL0_SHIFT          0
#define UART_MR1_CTS_CTL                        (1 << 6)         // The transmitter checks CTS_N
#define UART_MR1_CTS_CTL_SHIFT                  6
#define UART_MR1_RX_RDY_CTL                     (1 << 7)         // Automatic RFR_N control
#define UART_MR1_RX_RDY_CTL_SHIFT               7
#define UART_MR1_AUTO_RFR_LEVEL1                (0x7 << 8)       // RX FIFO level that deasserts RFR_N, bits 8:6
#define UART_MR1_AUTO_RFR_LEVEL1_SHIFT          8

/* Mode 2 */
#define UART_MR2                                0x04
#define UART_MR2_PARITY_MODE                    (0x3 << 0)       // Parity
#define UART_MR2_PARITY_MODE_SHIFT              0
#define UART_MR2_PARITY_MODE_NONE               0x0
#define UART_MR2_PARITY_MODE_ODD                0x1
#define UART_MR2_PARITY_MODE_EVEN               0x2
#define UART_MR2_PARITY_MODE_SPACE              0x3
#define UART_MR2_STOP_BIT_LEN                   (0x3 << 2)       // Stop bit length
#define UART_MR2_STOP_BIT_LEN_SHIFT             2
#define UART_MR2_STOP_BIT_LEN_STOP_0_563        0x0
#define UART_MR2_STOP_BIT_LEN_STOP_1            0x4
#define UART_MR2_STOP_BIT_LEN_STOP_1_563        0x8
#define UART_MR2_STOP_BIT_LEN_STOP_2            0xC
#define UART_MR2_BITS_PER_CHAR                  (0x3 << 4)       // Character length
#define UART_MR2_BITS_PER_CHAR_SHIFT            4
#define UART_MR2_BITS_PER_CHAR_BITS_5           0x0
#define UART_MR2_BITS_PER_CHAR_BITS_6           0x10
#define UART_MR2_BITS_PER_CHAR_BITS_7           0x20
#define UART_MR2_BITS_PER_CHAR_BITS_8           0x30
#define UART_MR2_ERROR_MODE                     (1 << 6)         // Error status applies to the whole FIFO instead of one character
#define UART_MR2_ERROR_MODE_SHIFT               6

/* Clock selection */
#define UART_CSR                                0x08
#define UART_CSR_TX_CLK_SEL                     (0xF << 0)       // Transmitter baud rate
#define UART_CSR_TX_CLK_SEL_SHIFT               0
#define UART_CSR_RX_CLK_SEL                     (0xF << 4)       // Receiver baud rate
#define UART_CSR_RX_CLK_SEL_SHIFT               4

/* Status */
#define UART_SR                                 0x0C
#define UART_SR_RXRDY                           (1 << 0)         // The RX FIFO has data
#define UART_SR_RXRDY_SHIFT                     0
#define UART_SR_RXFULL                          (1 << 1)         // The RX FIFO is full
#define UART_SR_RXFULL_SHIFT                    1
#define UART_SR_TXRDY                           (1 << 2)         // The TX FIFO has space
#define UART_SR_TXRDY_SHIFT                     2
#define UART_SR_TXEMT                           (1 << 3)         // The transmitter is empty
#define UART_SR_TXEMT_SHIFT                     3
#define UART_SR_UART_OVERRUN                    (1 << 4)         // Received characters are lost
#define UART_SR_UART_OVERRUN_SHIFT              4
#define UART_SR_PAR_FRAME_ERR                   (1 << 5)         // Parity or framing error
#define UART_SR_PAR_FRAME_ERR_SHIFT             5
#define UART_SR_RX_BREAK                        (1 << 6)         // Break received
#define UART_SR_RX_BREAK_SHIFT                  6
#define UART_SR_HUNT_CHAR                       (1 << 7)         // Hunt character received
#define UART_SR_HUNT_CHAR_SHIFT                 7

/* TX FIFO */
#define UART_TF                                 0x10

/* RX FIFO */
#define UART_RF                                 0x14

/* Command */
#define UART_CR                                 0x18
#define UART_CR_RX_EN                           (1 << 0)         // Enables the receiver
#define UART_CR_RX_EN_SHIFT                     0
#define UART_CR_RX_DISABLE                      (1 << 1)         // Disables the receiver
#define UART_CR_RX_DISABLE_SHIFT                1
#define UART_CR_TX_EN                           (1 << 2)         // Enables the transmitter
#define UART_CR_TX_EN_SHIFT                     2
#define UART_CR_TX_DISABLE                      (1 << 3)         // Disables the transmitter
#define UART_CR_TX_DISABLE_SHIFT                3
#define UART_CR_CHANNEL_COMMAND                 (0xF << 4)       // Command
#define UART_CR_CHANNEL_COMMAND_SHIFT           4
#define UART_CR_CHANNEL_COMMAND_NULL            0x0
#define UART_CR_CHANNEL_COMMAND_RESET_RX        0x10
#define UART_CR_CHANNEL_COMMAND_RESET_TX        0x20
#define UART_CR_CHANNEL_COMMAND_RESET_ERROR     0x30
#define UART_CR_CHANNEL_COMMAND_RESET_BREAK_INT 0x40
#define UART_CR_CHANNEL_COMMAND_START_BREAK     0x50
#define UART_CR_CHANNEL_COMMAND_STOP_BREAK      0x60
#define UART_CR_CHANNEL_COMMAND_RESET_CTS_N     0x70
#define UART_CR_CHANNEL_COMMAND_RESET_TX_ERROR  0x80
#define UART_CR_CHANNEL_COMMAND_PACKET_MODE     0x90
#define UART_CR_CHANNEL_COMMAND_RESET_MODE      0xC0
#define UART_CR_CHANNEL_COMMAND_SET_RFR_N       0xD0
#define UART_CR_CHANNEL_COMMAND_RESET_RFR_N     0xE0

/* Interrupt mask, 1 enables the interrupt */
#define UART_IMR                                0x1C
#define UART_IMR_TXLEV                          (1 << 0)         // The TX FIFO is at or below TFWR
#define UART_IMR_TXLEV_SHIFT                    0
#define UART_IMR_RXHUNT                         (1 << 1)         // Hunt character received
#define UART_IMR_RXHUNT_SHIFT                   1
#define UART_IMR_RXBREAK                        (1 << 2)         // Start or end of a break
#define UART_IMR_RXBREAK_SHIFT                  2
#define UART_IMR_RXSTALE                        (1 << 3)         // Characters below the watermark waited too long
#define UART_IMR_RXSTALE_SHIFT                  3
#define UART_IMR_RXLEV                          (1 << 4)         // The RX FIFO is above RFWR
#define UART_IMR_RXLEV_SHIFT                    4
#define UART_IMR_DELTA_CTS                      (1 << 5)         // CTS_N changed
#define UART_IMR_DELTA_CTS_SHIFT                5
#define UART_IMR_CURRENT_CTS                    (1 << 6)         // Level of CTS_N
#define UART_IMR_CURRENT_CTS_SHIFT              6
#define UART_IMR_TX_ERROR                       (1 << 7)         // The smart card reported a parity error
#define UART_IMR_TX_ERROR_SHIFT                 7

/* Interrupt status before the mask */
#define UART_ISR                                0x20
#define UART_ISR_TXLEV                          (1 << 0)         // The TX FIFO is at or below TFWR
#define UART_ISR_TXLEV_SHIFT                    0
#define UART_ISR_RXHUNT                         (1 << 1)         // Hunt character received
#define UART_ISR_RXHUNT_SHIFT                   1
#define UART_ISR_RXBREAK                        (1 << 2)         // Start or end of a break
#define UART_ISR_RXBREAK_SHIFT                  2
#define UART_ISR_RXSTALE                        (1 << 3)         // Characters below the watermark waited too long
#define UART_ISR_RXSTALE_SHIFT                  3
#define UART_ISR_RXLEV                          (1 << 4)         // The RX FIFO is above RFWR
#define UART_ISR_RXLEV_SHIFT                    4
#define UART_ISR_DELTA_CTS                      (1 << 5)         // CTS_N changed
#define UART_ISR_DELTA_CTS_SHIFT                5
#define UART_ISR_CURRENT_CTS                    (1 << 6)         // Level of CTS_N
#define UART_ISR_CURRENT_CTS_SHIFT              6
#define UART_ISR_TX_ERROR                       (1 << 7)         // The smart card reported a parity error
#define UART_ISR_TX_ERROR_SHIFT                 7

/* Interrupt status after the mask (inferred) */
#define UART_MISR                               0x24

/* Stale character time-out */
#define UART_IPR                                0x28
#define UART_IPR_STALE_TIMEOUT_LSB              (0x1F << 0)      // Time-out in character times, bits 4:0
#define UART_IPR_STALE_TIMEOUT_LSB_SHIFT        0
#define UART_IPR_RXSTALE_LAST                   (1 << 5)         // Counts the time-out from the last received character
#define UART_IPR_RXSTALE_LAST_SHIFT             5
#define UART_IPR_SAMPLE_DATA                    (1 << 6)         // Sample data mode
#define UART_IPR_SAMPLE_DATA_SHIFT              6
#define UART_IPR_STALE_TIMEOUT_MSB              (0xF << 7)       // Time-out in character times, bits 8:5
#define UART_IPR_STALE_TIMEOUT_MSB_SHIFT        7

/* TX FIFO watermark */
#define UART_TFWR                               0x2C
#define UART_TFWR_TFW                           (0x1FF << 0)
#define UART_TFWR_TFW_SHIFT                     0

/* RX FIFO watermark */
#define UART_RFWR                               0x30
#define UART_RFWR_RFW                           (0x1FF << 0)
#define UART_RFWR_RFW_SHIFT                     0

/* Hunt character */
#define UART_HCR                                0x34
#define UART_HCR_DATA                           (0xFF << 0)
#define UART_HCR_DATA_SHIFT                     0

/* M value */
#define UART_MREG                               0x38
#define UART_MREG_DATA                          (0x1FF << 0)
#define UART_MREG_DATA_SHIFT                    0

/* Inverted N - M value */
#define UART_NREG                               0x3C
#define UART_NREG_DATA                          (0x7FF << 0)
#define UART_NREG_DATA_SHIFT                    0

/* D value, the duty cycle */
#define UART_DREG                               0x40
#define UART_DREG_DATA                          (0x3FF << 0)
#define UART_DREG_DATA_SHIFT                    0

/* IrDA transceiver */
#define UART_IRDA                               0x48
#define UART_IRDA_IRDA_EN                       (1 << 0)         // Enables the IrDA transceiver
#define UART_IRDA_IRDA_EN_SHIFT                 0
#define UART_IRDA_INVERT_IRDA_RX                (1 << 1)         // Inverts the receive line
#define UART_IRDA_INVERT_IRDA_RX_SHIFT          1
#define UART_IRDA_INVERT_IRDA_TX                (1 << 2)         // Inverts the transmit line
#define UART_IRDA_INVERT_IRDA_TX_SHIFT          2
#define UART_IRDA_IRDA_LOOPBACK                 (1 << 3)         // Loops the transmit line back
#define UART_IRDA_IRDA_LOOPBACK_SHIFT           3

/* Smart card interface, UART2 and UART3 only */
#define UART_SIM_CFG                            0x4C
#define UART_SIM_CFG_SIM_SEL                    (1 << 0)         // Selects the smart card interface
#define UART_SIM_CFG_SIM_SEL_SHIFT              0
#define UART_SIM_CFG_INV_D                      (1 << 1)         // Inverts the data bits
#define UART_SIM_CFG_INV_D_SHIFT                1
#define UART_SIM_CFG_SWAP_D                     (1 << 2)         // Swaps the order of the data bits
#define UART_SIM_CFG_SWAP_D_SHIFT               2
#define UART_SIM_CFG_MASK_RX                    (1 << 3)         // The receiver ignores the transmitted characters
#define UART_SIM_CFG_MASK_RX_SHIFT              3
#define UART_SIM_CFG_SIM_CLK_SEL                (1 << 4)         // Unused
#define UART_SIM_CFG_SIM_CLK_SEL_SHIFT          4
#define UART_SIM_CFG_SIM_CLK_STOP_HIGH          (1 << 5)         // Level of the stopped card clock
#define UART_SIM_CFG_SIM_CLK_STOP_HIGH_SHIFT    5
#define UART_SIM_CFG_SIM_CLK_TD8_SEL            (1 << 6)         // Card clock: 1 = TCXO / 8, 0 = TCXO / 5 (the MSM7200 has TCXO / 4)
#define UART_SIM_CFG_SIM_CLK_TD8_SEL_SHIFT      6
#define UART_SIM_CFG_SIM_CLK_ON                 (1 << 7)         // Card clock enable
#define UART_SIM_CFG_SIM_CLK_ON_SHIFT           7
#define UART_SIM_CFG_SIM_STOP_BIT_LEN           (0xFF << 8)      // Stop bits of a transmitted character
#define UART_SIM_CFG_SIM_STOP_BIT_LEN_SHIFT     8
#define UART_SIM_CFG_UIM_RX_MODE                (1 << 16)        // 1 = receives in block mode (T=1)
#define UART_SIM_CFG_UIM_RX_MODE_SHIFT          16
#define UART_SIM_CFG_UIM_TX_MODE                (1 << 17)        // 1 = transmits in block mode (T=1)
#define UART_SIM_CFG_UIM_TX_MODE_SHIFT          17

/* Clock enable, UART1 only */
#define UART_UART1_CLK_EN                       0x4C
#define UART_UART1_CLK_EN_EN                    (1 << 0)
#define UART_UART1_CLK_EN_EN_SHIFT              0

/* Clock enable, UART2 and UART3 only */
#define UART_CLK_EN                             0x50
#define UART_CLK_EN_EN                          (1 << 0)
#define UART_CLK_EN_EN_SHIFT                    0

extern const DebugRegs qcom_uart_debug_regs;
