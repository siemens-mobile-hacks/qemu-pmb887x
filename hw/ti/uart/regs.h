#pragma once

#include "qemu/debug-regs.h"

// UART
// UART modem/autobaud (UART1, UART2) and UART/IrDA (UART3) (SPRU676 sections 3 and 7)
#define UART_IO_SIZE                                0x00000800
/* Divisor latch low */
#define UART_DLL                                    0x00

/* Receive holding */
#define UART_RHR                                    0x00

/* Transmit holding */
#define UART_THR                                    0x00

/* Divisor latch high */
#define UART_DLH                                    0x04

/* Interrupt enable */
#define UART_IER                                    0x04
#define UART_IER_RHR_IT                             (1 << 0)     // Enables the RHR interrupt and time-out interrupt
#define UART_IER_RHR_IT_SHIFT                       0
#define UART_IER_THR_IT                             (1 << 1)     // Enables the THR interrupt
#define UART_IER_THR_IT_SHIFT                       1
#define UART_IER_LAST_RX_BYTE_IT                    (1 << 2)     // SIR: enables the last byte of the frame in the RX FIFO interrupt
#define UART_IER_LAST_RX_BYTE_IT_SHIFT              2
#define UART_IER_LINE_STS_IT                        (1 << 2)     // Enables the receiver line status interrupt
#define UART_IER_LINE_STS_IT_SHIFT                  2
#define UART_IER_MODEM_STS_IT                       (1 << 3)     // Enables the modem status register interrupt
#define UART_IER_MODEM_STS_IT_SHIFT                 3
#define UART_IER_RX_OVERRUN_IT                      (1 << 3)     // SIR: enables the RX overrun interrupt
#define UART_IER_RX_OVERRUN_IT_SHIFT                3
#define UART_IER_SLEEP_MODE                         (1 << 4)     // Enables sleep mode (stops baud rate clock when the module is inactive)
#define UART_IER_SLEEP_MODE_SHIFT                   4
#define UART_IER_STS_FIFO_TRIG_IT                   (1 << 4)     // SIR: enables the status FIFO trigger level interrupt
#define UART_IER_STS_FIFO_TRIG_IT_SHIFT             4
#define UART_IER_TX_UNDERRUN_IT                     (1 << 5)     // SIR: enables the TX underrun interrupt
#define UART_IER_TX_UNDERRUN_IT_SHIFT               5
#define UART_IER_XOFF_IT                            (1 << 5)     // Enables the XOFF interrupt
#define UART_IER_XOFF_IT_SHIFT                      5
#define UART_IER_RTS_IT                             (1 << 6)     // Enables the RTS interrupt
#define UART_IER_RTS_IT_SHIFT                       6
#define UART_IER_CTS_IT                             (1 << 7)     // Enables the CTS interrupt
#define UART_IER_CTS_IT_SHIFT                       7
#define UART_IER_EOF_IT                             (1 << 7)     // SIR: enables the received EOF interrupt
#define UART_IER_EOF_IT_SHIFT                       7

/* Enhanced feature */
#define UART_EFR                                    0x08
#define UART_EFR_SW_FLOW_CONTROL                    (0xF << 0)   // Software flow control options (SPRU676 Table 26)
#define UART_EFR_SW_FLOW_CONTROL_SHIFT              0
#define UART_EFR_ENHANCED_EN                        (1 << 4)     // Enables writing to IER[7:4], FCR[5:4] and MCR[7:5]
#define UART_EFR_ENHANCED_EN_SHIFT                  4
#define UART_EFR_SPECIAL_CHAR_DETECT                (1 << 5)     // Special character detect enable
#define UART_EFR_SPECIAL_CHAR_DETECT_SHIFT          5
#define UART_EFR_AUTO_RTS_EN                        (1 << 6)     // Automatic RTS flow control enable
#define UART_EFR_AUTO_RTS_EN_SHIFT                  6
#define UART_EFR_AUTO_CTS_EN                        (1 << 7)     // Automatic CTS flow control enable
#define UART_EFR_AUTO_CTS_EN_SHIFT                  7

/* FIFO control */
#define UART_FCR                                    0x08
#define UART_FCR_FIFO_EN                            (1 << 0)     // Enables the transmit and receive FIFOs
#define UART_FCR_FIFO_EN_SHIFT                      0
#define UART_FCR_RX_FIFO_CLEAR                      (1 << 1)     // Clears the receive FIFO; returns to 0 after clearing
#define UART_FCR_RX_FIFO_CLEAR_SHIFT                1
#define UART_FCR_TX_FIFO_CLEAR                      (1 << 2)     // Clears the transmit FIFO; returns to 0 after clearing
#define UART_FCR_TX_FIFO_CLEAR_SHIFT                2
#define UART_FCR_DMA_MODE                           (1 << 3)     // DMA mode, used if SCR[0] = 0
#define UART_FCR_DMA_MODE_SHIFT                     3
#define UART_FCR_DMA_MODE_MODE_0                    0x0
#define UART_FCR_DMA_MODE_MODE_1                    0x8
#define UART_FCR_TX_FIFO_TRIG                       (0x3 << 4)   // TX FIFO trigger level if SCR[6] = 0 and TLR[3:0] = 0
#define UART_FCR_TX_FIFO_TRIG_SHIFT                 4
#define UART_FCR_TX_FIFO_TRIG_CHARS_8               0x0
#define UART_FCR_TX_FIFO_TRIG_CHARS_16              0x10
#define UART_FCR_TX_FIFO_TRIG_CHARS_56              0x20
#define UART_FCR_TX_FIFO_TRIG_CHARS_60              0x30
#define UART_FCR_RX_FIFO_TRIG                       (0x3 << 6)   // RX FIFO trigger level if SCR[7] = 0 and TLR[7:4] = 0
#define UART_FCR_RX_FIFO_TRIG_SHIFT                 6
#define UART_FCR_RX_FIFO_TRIG_CHARS_8               0x0
#define UART_FCR_RX_FIFO_TRIG_CHARS_16              0x40
#define UART_FCR_RX_FIFO_TRIG_CHARS_56              0x80
#define UART_FCR_RX_FIFO_TRIG_CHARS_60              0xC0

/* Interrupt identification */
#define UART_IIR                                    0x08
#define UART_IIR_IT_PENDING                         (1 << 0)     // Interrupt pending
#define UART_IIR_IT_PENDING_SHIFT                   0
#define UART_IIR_IT_PENDING_PENDING                 0x0
#define UART_IIR_IT_PENDING_NONE                    0x1
#define UART_IIR_RHR_IT                             (1 << 0)     // SIR: RHR interrupt is active
#define UART_IIR_RHR_IT_SHIFT                       0
#define UART_IIR_IT_TYPE                            (0x1F << 1)  // Interrupt source
#define UART_IIR_IT_TYPE_SHIFT                      1
#define UART_IIR_IT_TYPE_MODEM                      0x0
#define UART_IIR_IT_TYPE_THR                        0x2
#define UART_IIR_IT_TYPE_RHR                        0x4
#define UART_IIR_IT_TYPE_LINE_STS                   0x6
#define UART_IIR_IT_TYPE_RX_TIMEOUT                 0xC
#define UART_IIR_IT_TYPE_XOFF                       0x10
#define UART_IIR_IT_TYPE_CTS_RTS_DSR                0x20
#define UART_IIR_THR_IT                             (1 << 1)     // SIR: THR interrupt is active
#define UART_IIR_THR_IT_SHIFT                       1
#define UART_IIR_RX_FIFO_LAST_BYTE_IT               (1 << 2)     // SIR: last byte of the frame in the RX FIFO interrupt is active
#define UART_IIR_RX_FIFO_LAST_BYTE_IT_SHIFT         2
#define UART_IIR_RX_OE_IT                           (1 << 3)     // SIR: RX overrun interrupt is active
#define UART_IIR_RX_OE_IT_SHIFT                     3
#define UART_IIR_STS_FIFO_IT                        (1 << 4)     // SIR: status FIFO trigger level interrupt is active
#define UART_IIR_STS_FIFO_IT_SHIFT                  4
#define UART_IIR_TX_UE_IT                           (1 << 5)     // SIR: TX underrun interrupt is active
#define UART_IIR_TX_UE_IT_SHIFT                     5
#define UART_IIR_FCR_MIRROR                         (0x3 << 6)   // Mirror the contents of FCR[0] on both bits
#define UART_IIR_FCR_MIRROR_SHIFT                   6
#define UART_IIR_LINE_STS_IT                        (1 << 6)     // SIR: receiver line status interrupt is active
#define UART_IIR_LINE_STS_IT_SHIFT                  6
#define UART_IIR_EOF_IT                             (1 << 7)     // SIR: received EOF interrupt is active
#define UART_IIR_EOF_IT_SHIFT                       7

/* Line control */
#define UART_LCR                                    0x0C
#define UART_LCR_CHAR_LENGTH                        (0x3 << 0)   // Word length
#define UART_LCR_CHAR_LENGTH_SHIFT                  0
#define UART_LCR_CHAR_LENGTH_BITS_5                 0x0
#define UART_LCR_CHAR_LENGTH_BITS_6                 0x1
#define UART_LCR_CHAR_LENGTH_BITS_7                 0x2
#define UART_LCR_CHAR_LENGTH_BITS_8                 0x3
#define UART_LCR_NB_STOP                            (1 << 2)     // Number of stop bits
#define UART_LCR_NB_STOP_SHIFT                      2
#define UART_LCR_NB_STOP_STOP_1                     0x0
#define UART_LCR_NB_STOP_STOP_2                     0x4
#define UART_LCR_PARITY_EN                          (1 << 3)     // Parity enable
#define UART_LCR_PARITY_EN_SHIFT                    3
#define UART_LCR_PARITY_TYPE1                       (1 << 4)     // Parity type
#define UART_LCR_PARITY_TYPE1_SHIFT                 4
#define UART_LCR_PARITY_TYPE1_ODD                   0x0
#define UART_LCR_PARITY_TYPE1_EVEN                  0x10
#define UART_LCR_PARITY_TYPE2                       (1 << 5)     // Forced parity: LCR[5:4] = 10 forces 1, 11 forces 0
#define UART_LCR_PARITY_TYPE2_SHIFT                 5
#define UART_LCR_BREAK_EN                           (1 << 6)     // Forces the transmitter output low
#define UART_LCR_BREAK_EN_SHIFT                     6
#define UART_LCR_DIV_EN                             (1 << 7)     // Divisor latch enable: access to DLL, DLH and other registers
#define UART_LCR_DIV_EN_SHIFT                       7

/* Line control written as a whole to select a register map */
#define UART_LCR_MODE                               0x0C
#define UART_LCR_MODE_MODE                          (0xFF << 0)  // Register map
#define UART_LCR_MODE_MODE_SHIFT                    0
#define UART_LCR_MODE_MODE_CONFIG_B                 0xBF

/* Modem control */
#define UART_MCR                                    0x10
#define UART_MCR_DTR                                (1 << 0)     // Forces DTR output to active (low)
#define UART_MCR_DTR_SHIFT                          0
#define UART_MCR_RTS                                (1 << 1)     // Forces RTS output to active (low)
#define UART_MCR_RTS_SHIFT                          1
#define UART_MCR_LOOPBACK_EN                        (1 << 4)     // Enables the local loopback mode
#define UART_MCR_LOOPBACK_EN_SHIFT                  4
#define UART_MCR_XON_EN                             (1 << 5)     // Enables XON for any function
#define UART_MCR_XON_EN_SHIFT                       5
#define UART_MCR_TCR_TLR                            (1 << 6)     // Enables access to the TCR and TLR registers
#define UART_MCR_TCR_TLR_SHIFT                      6
#define UART_MCR_CLKSEL                             (1 << 7)     // Divides clock input by 4
#define UART_MCR_CLKSEL_SHIFT                       7

/* XON1 character; ADDR1 address 1 in UART3 SIR mode */
#define UART_XON1                                   0x10

/* Line status */
#define UART_LSR                                    0x14
#define UART_LSR_RX_FIFO_E                          (1 << 0)     // At least one data character is in the RX FIFO
#define UART_LSR_RX_FIFO_E_SHIFT                    0
#define UART_LSR_RX_OE                              (1 << 1)     // Overrun error
#define UART_LSR_RX_OE_SHIFT                        1
#define UART_LSR_RX_PE                              (1 << 2)     // Parity error in the data being read from the RX FIFO
#define UART_LSR_RX_PE_SHIFT                        2
#define UART_LSR_RX_FE                              (1 << 3)     // Framing error in the data being read from the RX FIFO
#define UART_LSR_RX_FE_SHIFT                        3
#define UART_LSR_RX_BI                              (1 << 4)     // Break detected
#define UART_LSR_RX_BI_SHIFT                        4
#define UART_LSR_TX_FIFO_E                          (1 << 5)     // Transmit hold register is empty
#define UART_LSR_TX_FIFO_E_SHIFT                    5
#define UART_LSR_TX_SR_E                            (1 << 6)     // Transmitter hold and shift registers are empty
#define UART_LSR_TX_SR_E_SHIFT                      6
#define UART_LSR_RX_FIFO_STS                        (1 << 7)     // At least one parity error, framing error or break indication in the RX FIFO
#define UART_LSR_RX_FIFO_STS_SHIFT                  7

/* Line status in SIR mode (UART3 only) */
#define UART_SIR_LSR                                0x14
#define UART_SIR_LSR_RX_FIFO_E                      (1 << 0)     // No data is in the RX FIFO
#define UART_SIR_LSR_RX_FIFO_E_SHIFT                0
#define UART_SIR_LSR_STS_FIFO_E                     (1 << 1)     // Status FIFO is empty
#define UART_SIR_LSR_STS_FIFO_E_SHIFT               1
#define UART_SIR_LSR_CRC                            (1 << 2)     // CRC error in the frame at the top of the status FIFO
#define UART_SIR_LSR_CRC_SHIFT                      2
#define UART_SIR_LSR_ABORT                          (1 << 3)     // Abort pattern received
#define UART_SIR_LSR_ABORT_SHIFT                    3
#define UART_SIR_LSR_FRAME_TOO_LONG                 (1 << 4)     // Frame-too-long error in the frame at the top of the status FIFO
#define UART_SIR_LSR_FRAME_TOO_LONG_SHIFT           4
#define UART_SIR_LSR_RX_LAST_BYTE                   (1 << 5)     // Last byte of a frame received from the FIFO
#define UART_SIR_LSR_RX_LAST_BYTE_SHIFT             5
#define UART_SIR_LSR_STS_FIFO_FULL                  (1 << 6)     // Status FIFO is full
#define UART_SIR_LSR_STS_FIFO_FULL_SHIFT            6
#define UART_SIR_LSR_THR_EMPTY                      (1 << 7)     // Transmit hold register is empty
#define UART_SIR_LSR_THR_EMPTY_SHIFT                7

/* XON2 character; ADDR2 address 2 in UART3 SIR mode */
#define UART_XON2                                   0x14

/* Modem status */
#define UART_MSR                                    0x18
#define UART_MSR_CTS_STS                            (1 << 0)     // CTS input (or MCR[1] in loopback) has changed state; cleared on read
#define UART_MSR_CTS_STS_SHIFT                      0
#define UART_MSR_DSR_STS                            (1 << 1)     // DSR input (or MCR[0] in loopback) has changed state; cleared on read
#define UART_MSR_DSR_STS_SHIFT                      1
#define UART_MSR_NCTS_STS                           (1 << 4)     // Complement of the CTS input
#define UART_MSR_NCTS_STS_SHIFT                     4
#define UART_MSR_NDSR_STS                           (1 << 5)     // Complement of the DSR input
#define UART_MSR_NDSR_STS_SHIFT                     5

/* Transmission control */
#define UART_TCR                                    0x18
#define UART_TCR_RX_FIFO_TRIG_HALT                  (0xF << 0)   // RX FIFO trigger level to halt transmission, in steps of 4
#define UART_TCR_RX_FIFO_TRIG_HALT_SHIFT            0
#define UART_TCR_RX_FIFO_TRIG_START                 (0xF << 4)   // RX FIFO trigger level to restore transmission, in steps of 4
#define UART_TCR_RX_FIFO_TRIG_START_SHIFT           4

/* XOFF1 character */
#define UART_XOFF1                                  0x18

/* Scratchpad */
#define UART_SPR                                    0x1C

/* Trigger level */
#define UART_TLR                                    0x1C
#define UART_TLR_TX_FIFO_TRIG_DMA                   (0xF << 0)   // Transmit FIFO trigger level
#define UART_TLR_TX_FIFO_TRIG_DMA_SHIFT             0
#define UART_TLR_RX_FIFO_TRIG_DMA                   (0xF << 4)   // Receive FIFO trigger level
#define UART_TLR_RX_FIFO_TRIG_DMA_SHIFT             4

/* XOFF2 character */
#define UART_XOFF2                                  0x1C

/* Mode definition 1 */
#define UART_MDR1                                   0x20
#define UART_MDR1_MODE_SELECT                       (0x7 << 0)   // Mode of operation
#define UART_MDR1_MODE_SELECT_SHIFT                 0
#define UART_MDR1_MODE_SELECT_UART                  0x0
#define UART_MDR1_MODE_SELECT_SIR                   0x1
#define UART_MDR1_MODE_SELECT_UART_AUTOBAUD         0x2
#define UART_MDR1_MODE_SELECT_DISABLE               0x7
#define UART_MDR1_IR_SLEEP                          (1 << 3)     // UART3: SIR sleep mode enable
#define UART_MDR1_IR_SLEEP_SHIFT                    3
#define UART_MDR1_SCT                               (1 << 5)     // UART3: store and control the SIR transmission
#define UART_MDR1_SCT_SHIFT                         5
#define UART_MDR1_SCT_THR_WRITE                     0x0
#define UART_MDR1_SCT_ACREG                         0x20
#define UART_MDR1_FRAME_END_MODE                    (1 << 7)     // UART3: frame closing method
#define UART_MDR1_FRAME_END_MODE_SHIFT              7
#define UART_MDR1_FRAME_END_MODE_FRAME_LENGTH       0x0
#define UART_MDR1_FRAME_END_MODE_SET_EOT            0x80

/* Mode definition 2 (UART3 only) */
#define UART_MDR2                                   0x24
#define UART_MDR2_STS_FIFO_TRIG                     (0x3 << 1)   // Frame status FIFO threshold
#define UART_MDR2_STS_FIFO_TRIG_SHIFT               1
#define UART_MDR2_STS_FIFO_TRIG_ENTRIES_1           0x0
#define UART_MDR2_STS_FIFO_TRIG_ENTRIES_4           0x2
#define UART_MDR2_STS_FIFO_TRIG_ENTRIES_7           0x4
#define UART_MDR2_STS_FIFO_TRIG_ENTRIES_8           0x6
#define UART_MDR2_DIV_1_6M                          (0x3 << 3)   // MSB part of DIV_1.6
#define UART_MDR2_DIV_1_6M_SHIFT                    3

/* Status FIFO line status (UART3 only) */
#define UART_SFLSR                                  0x28
#define UART_SFLSR_CRC_ERROR                        (1 << 1)     // CRC error in the frame at the top of the FIFO
#define UART_SFLSR_CRC_ERROR_SHIFT                  1
#define UART_SFLSR_ABORT_DETECT                     (1 << 2)     // Abort pattern detected in the frame at the top of the FIFO
#define UART_SFLSR_ABORT_DETECT_SHIFT               2
#define UART_SFLSR_FRAME_LENGTH_ERROR               (1 << 3)     // Frame-length error in the frame at the top of the FIFO
#define UART_SFLSR_FRAME_LENGTH_ERROR_SHIFT         3
#define UART_SFLSR_OE_ERROR                         (1 << 4)     // Overrun error in the RX FIFO when the frame at the top of the FIFO was received
#define UART_SFLSR_OE_ERROR_SHIFT                   4

/* Transmit frame length low (UART3 only) */
#define UART_TXFLL                                  0x28

/* Resume: dummy read restarts the halted TX or RX (UART3 only) */
#define UART_RESUME                                 0x2C

/* Transmit frame length high (UART3 only) */
#define UART_TXFLH                                  0x2C
#define UART_TXFLH_TXFLH                            (0x1F << 0)  // MSB part of the frame length
#define UART_TXFLH_TXFLH_SHIFT                      0

/* Received frame length low (UART3 only) */
#define UART_RXFLL                                  0x30

/* Status FIFO low: LSB part of the frame length (UART3 only) */
#define UART_SFREGL                                 0x30

/* Received frame length high (UART3 only) */
#define UART_RXFLH                                  0x34
#define UART_RXFLH_RXFLH                            (0xF << 0)   // MSB part of the maximum receive frame length
#define UART_RXFLH_RXFLH_SHIFT                      0

/* Status FIFO high (UART3 only) */
#define UART_SFREGH                                 0x34
#define UART_SFREGH_SFREGH                          (0xF << 0)   // MSB part of the frame length
#define UART_SFREGH_SFREGH_SHIFT                    0

/* BOF control (UART3 only) */
#define UART_BLR                                    0x38
#define UART_BLR_XBOF_TYPE                          (1 << 6)     // SIR XBOF select
#define UART_BLR_XBOF_TYPE_SHIFT                    6
#define UART_BLR_XBOF_TYPE_FF                       0x0
#define UART_BLR_XBOF_TYPE_C0                       0x40
#define UART_BLR_STS_FIFO_RESET                     (1 << 7)     // Status FIFO reset; self-clearing
#define UART_BLR_STS_FIFO_RESET_SHIFT               7

/* Autobauding status (UART1 and UART2 only) */
#define UART_UASR                                   0x38
#define UART_UASR_SPEED                             (0x1F << 0)  // Identified speed
#define UART_UASR_SPEED_SHIFT                       0
#define UART_UASR_SPEED_NONE                        0x0
#define UART_UASR_SPEED_BAUD_115200                 0x1
#define UART_UASR_SPEED_BAUD_57600                  0x2
#define UART_UASR_SPEED_BAUD_38400                  0x3
#define UART_UASR_SPEED_BAUD_28800                  0x4
#define UART_UASR_SPEED_BAUD_19200                  0x5
#define UART_UASR_SPEED_BAUD_14400                  0x6
#define UART_UASR_SPEED_BAUD_9600                   0x7
#define UART_UASR_SPEED_BAUD_4800                   0x8
#define UART_UASR_SPEED_BAUD_2400                   0x9
#define UART_UASR_SPEED_BAUD_1200                   0xA
#define UART_UASR_BIT_BY_CHAR                       (1 << 5)     // Identified character length
#define UART_UASR_BIT_BY_CHAR_SHIFT                 5
#define UART_UASR_BIT_BY_CHAR_BITS_7                0x0
#define UART_UASR_BIT_BY_CHAR_BITS_8                0x20
#define UART_UASR_PARITY_TYPE                       (0x3 << 6)   // Identified parity
#define UART_UASR_PARITY_TYPE_SHIFT                 6
#define UART_UASR_PARITY_TYPE_NONE                  0x0
#define UART_UASR_PARITY_TYPE_SPACE                 0x40
#define UART_UASR_PARITY_TYPE_EVEN                  0x80
#define UART_UASR_PARITY_TYPE_ODD                   0xC0

/* Auxiliary control (UART3 only) */
#define UART_ACREG                                  0x3C
#define UART_ACREG_EOT_EN                           (1 << 0)     // End of transmission: set before writing the last byte in the set-EOT frame closing method
#define UART_ACREG_EOT_EN_SHIFT                     0
#define UART_ACREG_ABORT_EN                         (1 << 1)     // Aborts the frame transmission
#define UART_ACREG_ABORT_EN_SHIFT                   1
#define UART_ACREG_SCTX_EN                          (1 << 2)     // Store and controlled TX start; self-clearing
#define UART_ACREG_SCTX_EN_SHIFT                    2
#define UART_ACREG_DIS_TX_UNDERRUN                  (1 << 4)     // Disables TX underrun; long stop bits can be transmitted
#define UART_ACREG_DIS_TX_UNDERRUN_SHIFT            4
#define UART_ACREG_DIS_IR_RX                        (1 << 5)     // Disables the RXIR input
#define UART_ACREG_DIS_IR_RX_SHIFT                  5
#define UART_ACREG_SD_MOD                           (1 << 6)     // SD_MODE pin level
#define UART_ACREG_SD_MOD_SHIFT                     6
#define UART_ACREG_SD_MOD_HIGH                      0x0
#define UART_ACREG_SD_MOD_LOW                       0x40
#define UART_ACREG_PULSE_TYPE                       (1 << 7)     // SIR pulse width
#define UART_ACREG_PULSE_TYPE_SHIFT                 7
#define UART_ACREG_PULSE_TYPE_BAUD_3_16             0x0
#define UART_ACREG_PULSE_TYPE_US_1_6                0x80

/* DIV1.6: LSB part of the 1.6-us pulse divisor (UART3 only) */
#define UART_DIV16                                  0x3C

/* Supplementary control */
#define UART_SCR                                    0x40
#define UART_SCR_DMA_MODE_CTL                       (1 << 0)     // DMA mode source
#define UART_SCR_DMA_MODE_CTL_SHIFT                 0
#define UART_SCR_DMA_MODE_CTL_FCR                   0x0
#define UART_SCR_DMA_MODE_CTL_SCR                   0x1
#define UART_SCR_DMA_MODE_2                         (0x3 << 1)   // DMA mode, used if SCR[0] = 1
#define UART_SCR_DMA_MODE_2_SHIFT                   1
#define UART_SCR_DMA_MODE_2_MODE_0                  0x0
#define UART_SCR_DMA_MODE_2_MODE_1                  0x2
#define UART_SCR_DMA_MODE_2_MODE_2                  0x4
#define UART_SCR_DMA_MODE_2_MODE_3                  0x6
#define UART_SCR_TX_EMPTY_CTL_IT                    (1 << 3)     // THR interrupt when the TX FIFO and TX shift register are empty
#define UART_SCR_TX_EMPTY_CTL_IT_SHIFT              3
#define UART_SCR_RX_CTS_DSR_WAKE_UP_ENABLE          (1 << 4)     // Wake-up interrupt on a falling edge of RX, CTS or DSR
#define UART_SCR_RX_CTS_DSR_WAKE_UP_ENABLE_SHIFT    4
#define UART_SCR_DSR_IT                             (1 << 5)     // Enables the DSR interrupt
#define UART_SCR_DSR_IT_SHIFT                       5
#define UART_SCR_TX_TRIG_GRANU1                     (1 << 6)     // Enables the granularity of 1 for the TX trigger level
#define UART_SCR_TX_TRIG_GRANU1_SHIFT               6
#define UART_SCR_RX_TRIG_GRANU1                     (1 << 7)     // Enables the granularity of 1 for the RX trigger level
#define UART_SCR_RX_TRIG_GRANU1_SHIFT               7

/* Supplementary status */
#define UART_SSR                                    0x44
#define UART_SSR_TX_FIFO_FULL                       (1 << 0)     // TX FIFO is full
#define UART_SSR_TX_FIFO_FULL_SHIFT                 0
#define UART_SSR_RX_CTS_DSR_WAKE_UP_STS             (1 << 1)     // A falling edge occurred on RX, CTS or DSR
#define UART_SSR_RX_CTS_DSR_WAKE_UP_STS_SHIFT       1

/* BOF length: number of BOF + XBOFs to transmit (UART3 only) */
#define UART_EBLR                                   0x48

/* 12-MHz oscillator select */
#define UART_OSC_12M_SEL                            0x4C
#define UART_OSC_12M_SEL_OSC_12M_SEL                (1 << 0)     // Selects the 6.5 division factor with a 12-MHz clock
#define UART_OSC_12M_SEL_OSC_12M_SEL_SHIFT          0

/* Module version */
#define UART_MVR                                    0x50
#define UART_MVR_MINOR_REV                          (0xF << 0)   // Minor revision number
#define UART_MVR_MINOR_REV_SHIFT                    0
#define UART_MVR_MAJOR_REV                          (0xF << 4)   // Major revision number
#define UART_MVR_MAJOR_REV_SHIFT                    4

extern const DebugRegs ti_uart_debug_regs;
