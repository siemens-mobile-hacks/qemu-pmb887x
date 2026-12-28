#pragma once

#include "qemu/debug-regs.h"
#include "hw/ifx/mod-regs.h"

// USART [MOD_NUM=0044, MOD_REV=F1, MOD_32BIT=00]
// USART [MOD_NUM=0044, MOD_REV=E2, MOD_32BIT=00]
// USART [MOD_NUM=0044, MOD_REV=E4, MOD_32BIT=00]
// USART [MOD_NUM=0044, MOD_REV=62, MOD_32BIT=00]
// USART [MOD_NUM=0044, MOD_REV=23, MOD_32BIT=00]
// USART interface (see ASCx in TC1766 datasheet)
#define USART_IO_SIZE                       0x00100000
/* Clock Control Register */
#define USART_CLC                           0x00

/* Port input selection */
#define USART_PISEL                         0x04
#define USART_PISEL_RIS                     (1 << 0)         // Receive input selection
#define USART_PISEL_RIS_SHIFT               0

/* Module Identifier Register */
#define USART_ID                            0x08
#define USART_ID_REV                        (0x1F << 0)      // Module revision
#define USART_ID_REV_SHIFT                  0
#define USART_ID_CFG                        (0x7 << 5)       // Module configuration
#define USART_ID_CFG_SHIFT                  5
#define USART_ID_NUMBER                     (0xFF << 8)      // Module number
#define USART_ID_NUMBER_SHIFT               8

/* Control */
#define USART_CON                           0x10
#define USART_CON_M                         (0x7 << 0)       // ASC Mode Control.
#define USART_CON_M_SHIFT                   0
#define USART_CON_M_SYNC_8BIT               0x0
#define USART_CON_M_ASYNC_8BIT              0x1
#define USART_CON_M_ASYNC_IRDA_8BIT         0x2
#define USART_CON_M_ASYNC_PARITY_7BIT       0x3
#define USART_CON_M_ASYNC_9BIT              0x4
#define USART_CON_M_ASYNC_WAKE_UP_8BIT      0x5
#define USART_CON_M_ASYNC_PARITY_8BIT       0x7
#define USART_CON_STP                       (1 << 3)         // Number of stop bits (0: 1 stop bit; 1: two stop bits)
#define USART_CON_STP_SHIFT                 3
#define USART_CON_STP_ONE                   0x0
#define USART_CON_STP_TWO                   0x8
#define USART_CON_REN                       (1 << 4)         // Receiver bit enable (0: disable; 1: enable)
#define USART_CON_REN_SHIFT                 4
#define USART_CON_PEN                       (1 << 5)         // Parity check enable (0: ignore; 1: check), inverts the received data in the IrDA mode
#define USART_CON_PEN_SHIFT                 5
#define USART_CON_FEN                       (1 << 6)         // Framing error check (0: ignore; 1: check)
#define USART_CON_FEN_SHIFT                 6
#define USART_CON_OEN                       (1 << 7)         // Overrun check enable (0: ignore; 1: check)
#define USART_CON_OEN_SHIFT                 7
#define USART_CON_PE                        (1 << 8)         // Parity error flag
#define USART_CON_PE_SHIFT                  8
#define USART_CON_FE                        (1 << 9)         // Framing error flag
#define USART_CON_FE_SHIFT                  9
#define USART_CON_OE                        (1 << 10)        // Overrun error flag
#define USART_CON_OE_SHIFT                  10
#define USART_CON_FDE                       (1 << 11)        // Fraction divider enable (0: disable; 1: enable)
#define USART_CON_FDE_SHIFT                 11
#define USART_CON_ODD                       (1 << 12)        // Parity selection (0: even; 1: odd)
#define USART_CON_ODD_SHIFT                 12
#define USART_CON_BRS                       (1 << 13)        // Baudrate selection (0: Pre-scaler /2; 1: Pre-scaler / 3)
#define USART_CON_BRS_SHIFT                 13
#define USART_CON_BRS_DIV2                  0x0
#define USART_CON_BRS_DIV3                  0x2000
#define USART_CON_LB                        (1 << 14)        // Loopback mode (0: disable; 1: enable)
#define USART_CON_LB_SHIFT                  14
#define USART_CON_CON_R                     (1 << 15)        // Baud rate generator run control (0: disable; 1: enable)
#define USART_CON_CON_R_SHIFT               15

/* Baud rate timer reload */
#define USART_BG                            0x14
#define USART_BG_BR_VALUE                   (0x1FFF << 0)    // Baud rate timer reload value
#define USART_BG_BR_VALUE_SHIFT             0

/* Fractional divider */
#define USART_FDV                           0x18
#define USART_FDV_FD_VALUE                  (0x1FF << 0)     // Fractional divider value
#define USART_FDV_FD_VALUE_SHIFT            0

/* IrDA pulse mode and width */
#define USART_PMW                           0x1C
#define USART_PMW_PW_VALUE                  (0xFF << 0)      // IrDA Pulse Width Value
#define USART_PMW_PW_VALUE_SHIFT            0
#define USART_PMW_IRPW                      (1 << 8)         // IrDA Pulse Width Selection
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
#define USART_ABCON_AUREN                   (1 << 1)         // Auto control of CON.REN (too complex for here)
#define USART_ABCON_AUREN_SHIFT             1
#define USART_ABCON_ABSTEN                  (1 << 2)         // Start of autobaud detect interrupt (0: dis; 1: en)
#define USART_ABCON_ABSTEN_SHIFT            2
#define USART_ABCON_ABDETEN                 (1 << 3)         // Autobaud detection interrupt enable (0: dis; 1: en)
#define USART_ABCON_ABDETEN_SHIFT           3
#define USART_ABCON_FCDETEN                 (1 << 4)         // Autobaud detected interrupt already after the first character
#define USART_ABCON_FCDETEN_SHIFT           4
#define USART_ABCON_ABEM_ECHO_DET           (1 << 8)         // Autobaud echo mode enabled during detection
#define USART_ABCON_ABEM_ECHO_DET_SHIFT     8
#define USART_ABCON_ABEM_ECHO_ALWAYS        (1 << 9)         // Autobaud echo mode always enabled
#define USART_ABCON_ABEM_ECHO_ALWAYS_SHIFT  9
#define USART_ABCON_TXINV                   (1 << 10)        // Transmit invert enable (0: disable; 1: enable)
#define USART_ABCON_TXINV_SHIFT             10
#define USART_ABCON_RXINV                   (1 << 11)        // Receive invert enable (0: disable; 1: enable)
#define USART_ABCON_RXINV_SHIFT             11

/* Autobaud status */
#define USART_ABSTAT                        0x34
#define USART_ABSTAT_FCSDET                 (1 << 0)         // First character with small letter detected
#define USART_ABSTAT_FCSDET_SHIFT           0
#define USART_ABSTAT_FCCDET                 (1 << 1)         // First character with capital letter detected
#define USART_ABSTAT_FCCDET_SHIFT           1
#define USART_ABSTAT_SCSDET                 (1 << 2)         // Second character with small letter detected
#define USART_ABSTAT_SCSDET_SHIFT           2
#define USART_ABSTAT_SCCDET                 (1 << 3)         // Second character with capital letter detected
#define USART_ABSTAT_SCCDET_SHIFT           3
#define USART_ABSTAT_DETWAIT                (1 << 4)         // Autobaud detect is waiting
#define USART_ABSTAT_DETWAIT_SHIFT          4

/* Receive FIFO control */
#define USART_RXFCON                        0x40
#define USART_RXFCON_RXFEN                  (1 << 0)         // Receive FIFO enable
#define USART_RXFCON_RXFEN_SHIFT            0
#define USART_RXFCON_RXFFLU                 (1 << 1)         // Receive FIFO flush
#define USART_RXFCON_RXFFLU_SHIFT           1
#define USART_RXFCON_RXTMEN                 (1 << 2)         // Receive FIFO transparent mode enable
#define USART_RXFCON_RXTMEN_SHIFT           2
#define USART_RXFCON_RXFITL                 (0x3F << 8)      // Receive FIFO interrupt trigger level
#define USART_RXFCON_RXFITL_SHIFT           8

/* Transmit FIFO control */
#define USART_TXFCON                        0x44
#define USART_TXFCON_TXFEN                  (1 << 0)         // Transmit FIFO enable
#define USART_TXFCON_TXFEN_SHIFT            0
#define USART_TXFCON_TXFFLU                 (1 << 1)         // Transmit FIFO flush
#define USART_TXFCON_TXFFLU_SHIFT           1
#define USART_TXFCON_TXTMEN                 (1 << 2)         // Transmit FIFO transparent mode enable
#define USART_TXFCON_TXTMEN_SHIFT           2
#define USART_TXFCON_TXFITL                 (0x3F << 8)      // Transmit FIFO interrupt trigger level
#define USART_TXFCON_TXFITL_SHIFT           8

/* FIFO status */
#define USART_FSTAT                         0x48
#define USART_FSTAT_RXFFL                   (0x3F << 0)      // Receive FIFO filling level mask
#define USART_FSTAT_RXFFL_SHIFT             0
#define USART_FSTAT_TXFFL                   (0x3F << 8)      // Transmit FIFO filling level mask
#define USART_FSTAT_TXFFL_SHIFT             8

#define USART_WHBCON                        0x50
#define USART_WHBCON_CLRREN                 (1 << 4)         // Clear receiver enable bit
#define USART_WHBCON_CLRREN_SHIFT           4
#define USART_WHBCON_SETREN                 (1 << 5)         // Set receiver enable bit
#define USART_WHBCON_SETREN_SHIFT           5
#define USART_WHBCON_CLRPE                  (1 << 8)         // Clear parity error flag
#define USART_WHBCON_CLRPE_SHIFT            8
#define USART_WHBCON_CLRFE                  (1 << 9)         // Clear framing error flag
#define USART_WHBCON_CLRFE_SHIFT            9
#define USART_WHBCON_CLROE                  (1 << 10)        // Clear overrun error flag
#define USART_WHBCON_CLROE_SHIFT            10
#define USART_WHBCON_SETPE                  (1 << 11)        // Set parity error flag
#define USART_WHBCON_SETPE_SHIFT            11
#define USART_WHBCON_SETFE                  (1 << 12)        // Set framing error flag
#define USART_WHBCON_SETFE_SHIFT            12
#define USART_WHBCON_SETOE                  (1 << 13)        // Set overrun error flag
#define USART_WHBCON_SETOE_SHIFT            13

#define USART_WHBABCON                      0x54
#define USART_WHBABCON_CLRABEN              (1 << 0)         // Clear autobaud detection enable
#define USART_WHBABCON_CLRABEN_SHIFT        0
#define USART_WHBABCON_SETABEN              (1 << 1)         // Set autobaud detection enable
#define USART_WHBABCON_SETABEN_SHIFT        1

#define USART_WHBABSTAT                     0x58
#define USART_WHBABSTAT_CLRFCSDET           (1 << 0)         // Clear first small character detected flag
#define USART_WHBABSTAT_CLRFCSDET_SHIFT     0
#define USART_WHBABSTAT_CLRFCCDET           (1 << 1)         // Clear first capital character detected flag
#define USART_WHBABSTAT_CLRFCCDET_SHIFT     1
#define USART_WHBABSTAT_CLRSCSDET           (1 << 2)         // Clear second small character detected flag
#define USART_WHBABSTAT_CLRSCSDET_SHIFT     2
#define USART_WHBABSTAT_CLRSCCDET           (1 << 3)         // Clear second capital character detected flag
#define USART_WHBABSTAT_CLRSCCDET_SHIFT     3
#define USART_WHBABSTAT_CLRDETWAIT          (1 << 4)         // Clear autobaud detection waiting flag
#define USART_WHBABSTAT_CLRDETWAIT_SHIFT    4
#define USART_WHBABSTAT_SETFCSDET           (1 << 5)         // Set first small character detected flag
#define USART_WHBABSTAT_SETFCSDET_SHIFT     5
#define USART_WHBABSTAT_SETFCCDET           (1 << 6)         // Set first capital character detected flag
#define USART_WHBABSTAT_SETFCCDET_SHIFT     6
#define USART_WHBABSTAT_SETSCSDET           (1 << 7)         // Set second small character detected flag
#define USART_WHBABSTAT_SETSCSDET_SHIFT     7
#define USART_WHBABSTAT_SETSCCDET           (1 << 8)         // Set second capital character detected flag
#define USART_WHBABSTAT_SETSCCDET_SHIFT     8
#define USART_WHBABSTAT_SETDETWAIT          (1 << 9)         // Set autobaud detection waiting flag
#define USART_WHBABSTAT_SETDETWAIT_SHIFT    9

/* Flow control */
#define USART_FCCON                         0x5C
#define USART_FCCON_RTSEN                   (1 << 0)         // RTS enable (0: disable; 1: enable)
#define USART_FCCON_RTSEN_SHIFT             0
#define USART_FCCON_CTSEN                   (1 << 1)         // CTS enable (0: disable; 1: enable)
#define USART_FCCON_CTSEN_SHIFT             1
#define USART_FCCON_RTS                     (1 << 4)         // RTS control bit
#define USART_FCCON_RTS_SHIFT               4
#define USART_FCCON_RTS_TRIGGER             (0x3F << 8)      // RTS receive FIFO trigger level
#define USART_FCCON_RTS_TRIGGER_SHIFT       8

/* Flow control status */
#define USART_FCSTAT                        0x60
#define USART_FCSTAT_CTS                    (1 << 0)         // CTS Status (0: inactive; 1: active)
#define USART_FCSTAT_CTS_SHIFT              0

#define USART_IMSC                          0x64
#define USART_IMSC_TX                       (1 << 0)         // Transmit interrupt mask
#define USART_IMSC_TX_SHIFT                 0
#define USART_IMSC_TB                       (1 << 1)         // Transmit buffer interrupt mask
#define USART_IMSC_TB_SHIFT                 1
#define USART_IMSC_RX                       (1 << 2)         // Receive interrupt mask
#define USART_IMSC_RX_SHIFT                 2
#define USART_IMSC_ERR                      (1 << 3)         // Error interrupt mask
#define USART_IMSC_ERR_SHIFT                3
#define USART_IMSC_ABSTART                  (1 << 4)         // Autobaud start interrupt mask
#define USART_IMSC_ABSTART_SHIFT            4
#define USART_IMSC_ABDET                    (1 << 5)         // Autobaud detected interrupt mask
#define USART_IMSC_ABDET_SHIFT              5
#define USART_IMSC_CTS                      (1 << 6)         // CTS change interrupt mask
#define USART_IMSC_CTS_SHIFT                6
#define USART_IMSC_TMO                      (1 << 7)         // RX timeout interrupt mask
#define USART_IMSC_TMO_SHIFT                7

#define USART_RIS                           0x68
#define USART_RIS_TX                        (1 << 0)         // Transmit interrupt mask
#define USART_RIS_TX_SHIFT                  0
#define USART_RIS_TB                        (1 << 1)         // Transmit buffer interrupt mask
#define USART_RIS_TB_SHIFT                  1
#define USART_RIS_RX                        (1 << 2)         // Receive interrupt mask
#define USART_RIS_RX_SHIFT                  2
#define USART_RIS_ERR                       (1 << 3)         // Error interrupt mask
#define USART_RIS_ERR_SHIFT                 3
#define USART_RIS_ABSTART                   (1 << 4)         // Autobaud start raw interrupt status
#define USART_RIS_ABSTART_SHIFT             4
#define USART_RIS_ABDET                     (1 << 5)         // Autobaud detected raw interrupt status
#define USART_RIS_ABDET_SHIFT               5
#define USART_RIS_CTS                       (1 << 6)         // CTS change raw interrupt status
#define USART_RIS_CTS_SHIFT                 6
#define USART_RIS_TMO                       (1 << 7)         // RX timeout interrupt mask
#define USART_RIS_TMO_SHIFT                 7

#define USART_MIS                           0x6C
#define USART_MIS_TX                        (1 << 0)         // Transmit interrupt mask
#define USART_MIS_TX_SHIFT                  0
#define USART_MIS_TB                        (1 << 1)         // Transmit buffer interrupt mask
#define USART_MIS_TB_SHIFT                  1
#define USART_MIS_RX                        (1 << 2)         // Receive interrupt mask
#define USART_MIS_RX_SHIFT                  2
#define USART_MIS_ERR                       (1 << 3)         // Error interrupt mask
#define USART_MIS_ERR_SHIFT                 3
#define USART_MIS_ABSTART                   (1 << 4)         // Autobaud start masked interrupt status
#define USART_MIS_ABSTART_SHIFT             4
#define USART_MIS_ABDET                     (1 << 5)         // Autobaud detected masked interrupt status
#define USART_MIS_ABDET_SHIFT               5
#define USART_MIS_CTS                       (1 << 6)         // CTS change masked interrupt status
#define USART_MIS_CTS_SHIFT                 6
#define USART_MIS_TMO                       (1 << 7)         // RX timeout interrupt mask
#define USART_MIS_TMO_SHIFT                 7

#define USART_ICR                           0x70
#define USART_ICR_TX                        (1 << 0)         // Transmit interrupt mask
#define USART_ICR_TX_SHIFT                  0
#define USART_ICR_TB                        (1 << 1)         // Transmit buffer interrupt mask
#define USART_ICR_TB_SHIFT                  1
#define USART_ICR_RX                        (1 << 2)         // Receive interrupt mask
#define USART_ICR_RX_SHIFT                  2
#define USART_ICR_ERR                       (1 << 3)         // Error interrupt mask
#define USART_ICR_ERR_SHIFT                 3
#define USART_ICR_ABSTART                   (1 << 4)         // Autobaud start interrupt clear
#define USART_ICR_ABSTART_SHIFT             4
#define USART_ICR_ABDET                     (1 << 5)         // Autobaud detected interrupt clear
#define USART_ICR_ABDET_SHIFT               5
#define USART_ICR_CTS                       (1 << 6)         // CTS change interrupt clear
#define USART_ICR_CTS_SHIFT                 6
#define USART_ICR_TMO                       (1 << 7)         // RX timeout interrupt mask
#define USART_ICR_TMO_SHIFT                 7

#define USART_ISR                           0x74
#define USART_ISR_TX                        (1 << 0)         // Transmit interrupt mask
#define USART_ISR_TX_SHIFT                  0
#define USART_ISR_TB                        (1 << 1)         // Transmit buffer interrupt mask
#define USART_ISR_TB_SHIFT                  1
#define USART_ISR_RX                        (1 << 2)         // Receive interrupt mask
#define USART_ISR_RX_SHIFT                  2
#define USART_ISR_ERR                       (1 << 3)         // Error interrupt mask
#define USART_ISR_ERR_SHIFT                 3
#define USART_ISR_ABSTART                   (1 << 4)         // Autobaud start interrupt set
#define USART_ISR_ABSTART_SHIFT             4
#define USART_ISR_ABDET                     (1 << 5)         // Autobaud detected interrupt set
#define USART_ISR_ABDET_SHIFT               5
#define USART_ISR_CTS                       (1 << 6)         // CTS change interrupt set
#define USART_ISR_CTS_SHIFT                 6
#define USART_ISR_TMO                       (1 << 7)         // RX timeout interrupt mask
#define USART_ISR_TMO_SHIFT                 7

#define USART_DMAE                          0x78
#define USART_DMAE_TX                       (1 << 0)         // Transmit DMA Enable. If this bit is set to 1, DMA for the transmit FIFO is enabled
#define USART_DMAE_TX_SHIFT                 0
#define USART_DMAE_RX                       (1 << 1)         // Receive DMA Enable. If this bit is set to 1, DMA for the receive FIFO is enabled.
#define USART_DMAE_RX_SHIFT                 1

/* Receive time-out */
#define USART_TMO                           0x7C
#define USART_TMO_TMO                       (0xFFFF << 0)    // Receive time-out value
#define USART_TMO_TMO_SHIFT                 0

extern const DebugRegs ifx_usart_debug_regs;
