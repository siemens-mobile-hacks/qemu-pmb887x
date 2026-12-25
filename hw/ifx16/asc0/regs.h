#pragma once

#include "qemu/debug-regs.h"

// ASC0
// Asynchronous/synchronous serial interface 0 with FIFOs, autobaud detection and flow control
#define ASC0_IO_SIZE                    0x00010000
/* Module identification */
#define ASC0_ID                         0xF036
#define ASC0_ID_REV                     (0x1F << 0)      // Module revision
#define ASC0_ID_REV_SHIFT               0
#define ASC0_ID_CFG                     (0x7 << 5)       // Module configuration
#define ASC0_ID_CFG_SHIFT               5
#define ASC0_ID_NUMBER                  (0xFF << 8)      // Module number
#define ASC0_ID_NUMBER_SHIFT            8

/* Baud rate timer reload */
#define ASC0_BG                         0xF038
#define ASC0_BG_BR_VALUE                (0x1FFF << 0)    // Reload value
#define ASC0_BG_BR_VALUE_SHIFT          0

/* Fractional divider */
#define ASC0_FDV                        0xF03A
#define ASC0_FDV_FD_VALUE               (0x1FF << 0)     // Divider value
#define ASC0_FDV_FD_VALUE_SHIFT         0

/* IrDA pulse mode and width */
#define ASC0_PWM                        0xF03C
#define ASC0_PWM_PW_VALUE               (0xFF << 0)      // Pulse width
#define ASC0_PWM_PW_VALUE_SHIFT         0
#define ASC0_PWM_IRPW                   (1 << 8)         // Pulse width selection
#define ASC0_PWM_IRPW_SHIFT             8
#define ASC0_PWM_IRPW_BIT_TIME_3_16     0x0
#define ASC0_PWM_IRPW_PW_VALUE          0x100

/* Transmit buffer */
#define ASC0_TBUF                       0xF03E
#define ASC0_TBUF_TD_VALUE              (0x1FF << 0)     // Transmit data
#define ASC0_TBUF_TD_VALUE_SHIFT        0

/* Receive buffer */
#define ASC0_RBUF                       0xF040
#define ASC0_RBUF_RD_VALUE              (0x1FF << 0)     // Receive data
#define ASC0_RBUF_RD_VALUE_SHIFT        0

/* Autobaud status */
#define ASC0_ABSTAT                     0xF042
#define ASC0_ABSTAT_FCSDET              (1 << 0)         // First character is a small letter
#define ASC0_ABSTAT_FCSDET_SHIFT        0
#define ASC0_ABSTAT_FCCDET              (1 << 1)         // First character is a capital letter
#define ASC0_ABSTAT_FCCDET_SHIFT        1
#define ASC0_ABSTAT_SCSDET              (1 << 2)         // Second character is a small letter
#define ASC0_ABSTAT_SCSDET_SHIFT        2
#define ASC0_ABSTAT_SCCDET              (1 << 3)         // Second character is a capital letter
#define ASC0_ABSTAT_SCCDET_SHIFT        3
#define ASC0_ABSTAT_DETWAIT             (1 << 4)         // Autobaud detection waits for the first character
#define ASC0_ABSTAT_DETWAIT_SHIFT       4

/* Receive FIFO control */
#define ASC0_RXFCON                     0xF044
#define ASC0_RXFCON_RXFEN               (1 << 0)         // FIFO enable
#define ASC0_RXFCON_RXFEN_SHIFT         0
#define ASC0_RXFCON_RXFFLU              (1 << 1)         // FIFO flush
#define ASC0_RXFCON_RXFFLU_SHIFT        1
#define ASC0_RXFCON_RXTMEN              (1 << 2)         // Transparent mode enable
#define ASC0_RXFCON_RXTMEN_SHIFT        2
#define ASC0_RXFCON_RXFITL              (0x3F << 8)      // Interrupt trigger level
#define ASC0_RXFCON_RXFITL_SHIFT        8

/* Transmit FIFO control */
#define ASC0_TXFCON                     0xF046
#define ASC0_TXFCON_TXFEN               (1 << 0)         // FIFO enable
#define ASC0_TXFCON_TXFEN_SHIFT         0
#define ASC0_TXFCON_TXFFLU              (1 << 1)         // FIFO flush
#define ASC0_TXFCON_TXFFLU_SHIFT        1
#define ASC0_TXFCON_TXTMEN              (1 << 2)         // Transparent mode enable
#define ASC0_TXFCON_TXTMEN_SHIFT        2
#define ASC0_TXFCON_TXFITL              (0x3F << 8)      // Interrupt trigger level
#define ASC0_TXFCON_TXFITL_SHIFT        8

/* FIFO status */
#define ASC0_FSTAT                      0xF048
#define ASC0_FSTAT_RXFFL                (0x3F << 0)      // Receive FIFO filling level
#define ASC0_FSTAT_RXFFL_SHIFT          0
#define ASC0_FSTAT_TXFFL                (0x3F << 8)      // Transmit FIFO filling level
#define ASC0_FSTAT_TXFFL_SHIFT          8

/* Receive time-out */
#define ASC0_TMO                        0xF04A
#define ASC0_TMO_TMO                    (0xFFFF << 0)    // Time-out value
#define ASC0_TMO_TMO_SHIFT              0

/* Port input selection */
#define ASC0_PISEL                      0xFF52
#define ASC0_PISEL_RIS                  (1 << 0)         // Receive input selection
#define ASC0_PISEL_RIS_SHIFT            0

/* Control */
#define ASC0_CON                        0xFF54
#define ASC0_CON_M                      (0x7 << 0)       // Mode
#define ASC0_CON_M_SHIFT                0
#define ASC0_CON_M_SYNC_8BIT            0x0
#define ASC0_CON_M_ASYNC_8BIT           0x1
#define ASC0_CON_M_ASYNC_IRDA_8BIT      0x2
#define ASC0_CON_M_ASYNC_PARITY_7BIT    0x3
#define ASC0_CON_M_ASYNC_9BIT           0x4
#define ASC0_CON_M_ASYNC_WAKE_UP_8BIT   0x5
#define ASC0_CON_M_ASYNC_PARITY_8BIT    0x7
#define ASC0_CON_STP                    (1 << 3)         // Number of stop bits
#define ASC0_CON_STP_SHIFT              3
#define ASC0_CON_STP_ONE                0x0
#define ASC0_CON_STP_TWO                0x8
#define ASC0_CON_REN                    (1 << 4)         // Receiver enable
#define ASC0_CON_REN_SHIFT              4
#define ASC0_CON_PEN                    (1 << 5)         // Parity check enable, inverts the received data in the IrDA mode
#define ASC0_CON_PEN_SHIFT              5
#define ASC0_CON_FEN                    (1 << 6)         // Framing check enable
#define ASC0_CON_FEN_SHIFT              6
#define ASC0_CON_OEN                    (1 << 7)         // Overrun check enable
#define ASC0_CON_OEN_SHIFT              7
#define ASC0_CON_PE                     (1 << 8)         // Parity error flag
#define ASC0_CON_PE_SHIFT               8
#define ASC0_CON_FE                     (1 << 9)         // Framing error flag
#define ASC0_CON_FE_SHIFT               9
#define ASC0_CON_OE                     (1 << 10)        // Overrun error flag
#define ASC0_CON_OE_SHIFT               10
#define ASC0_CON_FDE                    (1 << 11)        // Fractional divider enable
#define ASC0_CON_FDE_SHIFT              11
#define ASC0_CON_ODD                    (1 << 12)        // Odd parity
#define ASC0_CON_ODD_SHIFT              12
#define ASC0_CON_BRS                    (1 << 13)        // Prescaler selection
#define ASC0_CON_BRS_SHIFT              13
#define ASC0_CON_BRS_DIV2               0x0
#define ASC0_CON_BRS_DIV3               0x2000
#define ASC0_CON_LB                     (1 << 14)        // Loop-back mode
#define ASC0_CON_LB_SHIFT               14
#define ASC0_CON_CON_R                  (1 << 15)        // Baud rate generator run
#define ASC0_CON_CON_R_SHIFT            15

/* Autobaud control */
#define ASC0_ABCON                      0xFF56
#define ASC0_ABCON_ABEN                 (1 << 0)         // Autobaud detection enable
#define ASC0_ABCON_ABEN_SHIFT           0
#define ASC0_ABCON_AUREN                (1 << 1)         // Automatic control of the receiver enable
#define ASC0_ABCON_AUREN_SHIFT          1
#define ASC0_ABCON_ABSTEN               (1 << 2)         // Start of autobaud detection interrupt enable
#define ASC0_ABCON_ABSTEN_SHIFT         2
#define ASC0_ABCON_ABDETEN              (1 << 3)         // Autobaud detected interrupt enable
#define ASC0_ABCON_ABDETEN_SHIFT        3
#define ASC0_ABCON_FCDETEN              (1 << 4)         // Autobaud detected interrupt already after the first character
#define ASC0_ABCON_FCDETEN_SHIFT        4
#define ASC0_ABCON_ABEM                 (0x3 << 8)       // Echo mode
#define ASC0_ABCON_ABEM_SHIFT           8
#define ASC0_ABCON_ABEM_OFF             0x0
#define ASC0_ABCON_ABEM_DETECTION       0x100
#define ASC0_ABCON_ABEM_ALWAYS          0x200
#define ASC0_ABCON_TXINV                (1 << 10)        // Transmitter inversion
#define ASC0_ABCON_TXINV_SHIFT          10
#define ASC0_ABCON_RXINV                (1 << 11)        // Receiver inversion
#define ASC0_ABCON_RXINV_SHIFT          11

/* Flow control */
#define ASC0_FCCON                      0xFF58
#define ASC0_FCCON_RTSEN                (1 << 0)         // Automatic RTS enable
#define ASC0_FCCON_RTSEN_SHIFT          0
#define ASC0_FCCON_CTSEN                (1 << 1)         // Automatic CTS enable
#define ASC0_FCCON_CTSEN_SHIFT          1
#define ASC0_FCCON_RTS                  (1 << 4)         // RTS output state
#define ASC0_FCCON_RTS_SHIFT            4
#define ASC0_FCCON_RTS_TRIGGER          (0x3F << 8)      // Receive FIFO level that deactivates RTS
#define ASC0_FCCON_RTS_TRIGGER_SHIFT    8

/* Flow control status */
#define ASC0_FCSTAT                     0xFF5A
#define ASC0_FCSTAT_CTS                 (1 << 0)         // CTS input state
#define ASC0_FCSTAT_CTS_SHIFT           0

extern const DebugRegs c166_asc0_debug_regs;
