#pragma once

#include "qemu/debug-regs.h"

// USART [MOD_NUM=0044, MOD_REV=E2, MOD_32BIT=00]
// USART [MOD_NUM=0044, MOD_REV=E4, MOD_32BIT=00]
// USART [MOD_NUM=0044, MOD_REV=62, MOD_32BIT=00]
// USART [MOD_NUM=0044, MOD_REV=23, MOD_32BIT=00]
// Asynchronous/synchronous serial interface ASC with FIFOs, autobaud detection and flow control (see ip/ifx/USART)
#define USART_IO_SIZE                       0x00000080
/* Port input selection */
#define USART_PISEL                         0x04
#define USART_PISEL_RIS                     (1 << 0)         // Receive input selection
#define USART_PISEL_RIS_SHIFT               0

/* Module identification */
#define USART_ID                            0x08
#define USART_ID_REV                        (0x1F << 0)      // Module revision
#define USART_ID_REV_SHIFT                  0
#define USART_ID_CFG                        (0x7 << 5)       // Module configuration
#define USART_ID_CFG_SHIFT                  5
#define USART_ID_NUMBER                     (0xFF << 8)      // Module number
#define USART_ID_NUMBER_SHIFT               8

/* Control */
#define USART_CON                           0x10
#define USART_CON_M                         (0x7 << 0)       // Mode
#define USART_CON_M_SHIFT                   0
#define USART_CON_M_SYNC_8BIT               0x0
#define USART_CON_M_ASYNC_8BIT              0x1
#define USART_CON_M_ASYNC_IRDA_8BIT         0x2
#define USART_CON_M_ASYNC_PARITY_7BIT       0x3
#define USART_CON_M_ASYNC_9BIT              0x4
#define USART_CON_M_ASYNC_WAKE_UP_8BIT      0x5
#define USART_CON_M_ASYNC_PARITY_8BIT       0x7
#define USART_CON_STP                       (1 << 3)         // Number of stop bits
#define USART_CON_STP_SHIFT                 3
#define USART_CON_STP_ONE                   0x0
#define USART_CON_STP_TWO                   0x8
#define USART_CON_REN                       (1 << 4)         // Receiver enable
#define USART_CON_REN_SHIFT                 4
#define USART_CON_PEN                       (1 << 5)         // Parity check enable, inverts the received data in the IrDA mode
#define USART_CON_PEN_SHIFT                 5
#define USART_CON_FEN                       (1 << 6)         // Framing check enable
#define USART_CON_FEN_SHIFT                 6
#define USART_CON_OEN                       (1 << 7)         // Overrun check enable
#define USART_CON_OEN_SHIFT                 7
#define USART_CON_PE                        (1 << 8)         // Parity error flag
#define USART_CON_PE_SHIFT                  8
#define USART_CON_FE                        (1 << 9)         // Framing error flag
#define USART_CON_FE_SHIFT                  9
#define USART_CON_OE                        (1 << 10)        // Overrun error flag
#define USART_CON_OE_SHIFT                  10
#define USART_CON_FDE                       (1 << 11)        // Fractional divider enable
#define USART_CON_FDE_SHIFT                 11
#define USART_CON_ODD                       (1 << 12)        // Odd parity
#define USART_CON_ODD_SHIFT                 12
#define USART_CON_BRS                       (1 << 13)        // Prescaler selection
#define USART_CON_BRS_SHIFT                 13
#define USART_CON_BRS_DIV2                  0x0
#define USART_CON_BRS_DIV3                  0x2000
#define USART_CON_LB                        (1 << 14)        // Loop-back mode
#define USART_CON_LB_SHIFT                  14
#define USART_CON_CON_R                     (1 << 15)        // Baud rate generator run
#define USART_CON_CON_R_SHIFT               15

/* Baud rate timer reload */
#define USART_BG                            0x14
#define USART_BG_BR_VALUE                   (0x1FFF << 0)    // Reload value
#define USART_BG_BR_VALUE_SHIFT             0

/* Fractional divider */
#define USART_FDV                           0x18
#define USART_FDV_FD_VALUE                  (0x1FF << 0)     // Divider value
#define USART_FDV_FD_VALUE_SHIFT            0

/* IrDA pulse mode and width */
#define USART_PMW                           0x1C
#define USART_PMW_PW_VALUE                  (0xFF << 0)      // Pulse width
#define USART_PMW_PW_VALUE_SHIFT            0
#define USART_PMW_IRPW                      (1 << 8)         // Pulse width selection
#define USART_PMW_IRPW_SHIFT                8
#define USART_PMW_IRPW_BIT_TIME_3_16        0x0
#define USART_PMW_IRPW_PW_VALUE             0x100

/* Transmit buffer */
#define USART_TXB                           0x20
#define USART_TXB_TD_VALUE                  (0x1FF << 0)     // Transmit data
#define USART_TXB_TD_VALUE_SHIFT            0

/* Receive buffer */
#define USART_RXB                           0x24
#define USART_RXB_RD_VALUE                  (0x1FF << 0)     // Receive data
#define USART_RXB_RD_VALUE_SHIFT            0

/* Autobaud control */
#define USART_ABCON                         0x30
#define USART_ABCON_ABEN                    (1 << 0)         // Autobaud detection enable
#define USART_ABCON_ABEN_SHIFT              0
#define USART_ABCON_AUREN                   (1 << 1)         // Automatic control of the receiver enable
#define USART_ABCON_AUREN_SHIFT             1
#define USART_ABCON_ABSTEN                  (1 << 2)         // Start of autobaud detection interrupt enable
#define USART_ABCON_ABSTEN_SHIFT            2
#define USART_ABCON_ABDETEN                 (1 << 3)         // Autobaud detected interrupt enable
#define USART_ABCON_ABDETEN_SHIFT           3
#define USART_ABCON_FCDETEN                 (1 << 4)         // Autobaud detected interrupt already after the first character
#define USART_ABCON_FCDETEN_SHIFT           4
#define USART_ABCON_ABEM_ECHO_DET           (1 << 8)         // Autobaud echo mode enabled during detection
#define USART_ABCON_ABEM_ECHO_DET_SHIFT     8
#define USART_ABCON_ABEM_ECHO_ALWAYS        (1 << 9)         // Autobaud echo mode always enabled
#define USART_ABCON_ABEM_ECHO_ALWAYS_SHIFT  9
#define USART_ABCON_TXINV                   (1 << 10)        // Transmitter inversion
#define USART_ABCON_TXINV_SHIFT             10
#define USART_ABCON_RXINV                   (1 << 11)        // Receiver inversion
#define USART_ABCON_RXINV_SHIFT             11

/* Autobaud status */
#define USART_ABSTAT                        0x34
#define USART_ABSTAT_FCSDET                 (1 << 0)         // First character is a small letter
#define USART_ABSTAT_FCSDET_SHIFT           0
#define USART_ABSTAT_FCCDET                 (1 << 1)         // First character is a capital letter
#define USART_ABSTAT_FCCDET_SHIFT           1
#define USART_ABSTAT_SCSDET                 (1 << 2)         // Second character is a small letter
#define USART_ABSTAT_SCSDET_SHIFT           2
#define USART_ABSTAT_SCCDET                 (1 << 3)         // Second character is a capital letter
#define USART_ABSTAT_SCCDET_SHIFT           3
#define USART_ABSTAT_DETWAIT                (1 << 4)         // Autobaud detection waits for the first character
#define USART_ABSTAT_DETWAIT_SHIFT          4

/* Receive FIFO control */
#define USART_RXFCON                        0x40
#define USART_RXFCON_RXFEN                  (1 << 0)         // FIFO enable
#define USART_RXFCON_RXFEN_SHIFT            0
#define USART_RXFCON_RXFFLU                 (1 << 1)         // FIFO flush
#define USART_RXFCON_RXFFLU_SHIFT           1
#define USART_RXFCON_RXTMEN                 (1 << 2)         // Transparent mode enable
#define USART_RXFCON_RXTMEN_SHIFT           2
#define USART_RXFCON_RXFITL                 (0x3F << 8)      // Interrupt trigger level
#define USART_RXFCON_RXFITL_SHIFT           8

/* Transmit FIFO control */
#define USART_TXFCON                        0x44
#define USART_TXFCON_TXFEN                  (1 << 0)         // FIFO enable
#define USART_TXFCON_TXFEN_SHIFT            0
#define USART_TXFCON_TXFFLU                 (1 << 1)         // FIFO flush
#define USART_TXFCON_TXFFLU_SHIFT           1
#define USART_TXFCON_TXTMEN                 (1 << 2)         // Transparent mode enable
#define USART_TXFCON_TXTMEN_SHIFT           2
#define USART_TXFCON_TXFITL                 (0x3F << 8)      // Interrupt trigger level
#define USART_TXFCON_TXFITL_SHIFT           8

/* FIFO status */
#define USART_FSTAT                         0x48
#define USART_FSTAT_RXFFL                   (0x3F << 0)      // Receive FIFO filling level
#define USART_FSTAT_RXFFL_SHIFT             0
#define USART_FSTAT_TXFFL                   (0x3F << 8)      // Transmit FIFO filling level
#define USART_FSTAT_TXFFL_SHIFT             8

/* Flow control */
#define USART_FCCON                         0x5C
#define USART_FCCON_RTSEN                   (1 << 0)         // Automatic RTS enable
#define USART_FCCON_RTSEN_SHIFT             0
#define USART_FCCON_CTSEN                   (1 << 1)         // Automatic CTS enable
#define USART_FCCON_CTSEN_SHIFT             1
#define USART_FCCON_RTS                     (1 << 4)         // RTS output state
#define USART_FCCON_RTS_SHIFT               4
#define USART_FCCON_RTS_TRIGGER             (0x3F << 8)      // Receive FIFO level that deactivates RTS
#define USART_FCCON_RTS_TRIGGER_SHIFT       8

/* Flow control status */
#define USART_FCSTAT                        0x60
#define USART_FCSTAT_CTS                    (1 << 0)         // CTS input state
#define USART_FCSTAT_CTS_SHIFT              0

/* Receive time-out */
#define USART_TMO                           0x7C
#define USART_TMO_TMO                       (0xFFFF << 0)    // Time-out value
#define USART_TMO_TMO_SHIFT                 0

extern const DebugRegs c166_usart_debug_regs;
