#pragma once

#include "qemu/debug-regs.h"
#include "hw/ifx/mod-regs.h"

// USIF [MOD_NUM=F051, MOD_REV=12, MOD_32BIT=C0]
// Universal Serial Interface
#define USIF_IO_SIZE                    0x00100000
/* Clock Control Register */
#define USIF_CLC                        0x00

/* Identification Register */
#define USIF_ID                         0x08

/* Run Control Register */
#define USIF_RUNCTRL                    0x10
#define USIF_RUNCTRL_RUN                (1 << 0)         // Run the interface; clearing flushes both FIFOs
#define USIF_RUNCTRL_RUN_SHIFT          0

/* Modem Status Set Register */
#define USIF_MSS_SET                    0x14
#define USIF_MSS_SET_FCO                (1 << 0)         // Assert the flow-control (RTS) output
#define USIF_MSS_SET_FCO_SHIFT          0
#define USIF_MSS_SET_DSR                (1 << 3)         // Assert the DSR output
#define USIF_MSS_SET_DSR_SHIFT          3
#define USIF_MSS_SET_DCD                (1 << 4)         // Assert the DCD output
#define USIF_MSS_SET_DCD_SHIFT          4
#define USIF_MSS_SET_RI                 (1 << 5)         // Assert the RI output
#define USIF_MSS_SET_RI_SHIFT           5

/* Modem Status Clear Register */
#define USIF_MSS_CLR                    0x18
#define USIF_MSS_CLR_FCO                (1 << 0)         // Deassert the flow-control (RTS) output
#define USIF_MSS_CLR_FCO_SHIFT          0
#define USIF_MSS_CLR_DSR                (1 << 3)         // Deassert the DSR output
#define USIF_MSS_CLR_DSR_SHIFT          3
#define USIF_MSS_CLR_DCD                (1 << 4)         // Deassert the DCD output
#define USIF_MSS_CLR_DCD_SHIFT          4
#define USIF_MSS_CLR_RI                 (1 << 5)         // Deassert the RI output
#define USIF_MSS_CLR_RI_SHIFT           5

/* Mode Configuration Register (writable only while stopped) */
#define USIF_MODE_CFG                   0x1C
#define USIF_MODE_CFG_SYNC              (1 << 0)         // Synchronous (SPI) mode
#define USIF_MODE_CFG_SYNC_SHIFT        0
#define USIF_MODE_CFG_MA                (1 << 1)         // Master mode
#define USIF_MODE_CFG_MA_SHIFT          1
#define USIF_MODE_CFG_RXEN              (1 << 2)         // Enable the receiver
#define USIF_MODE_CFG_RXEN_SHIFT        2
#define USIF_MODE_CFG_LB                (1 << 4)         // Loop the transmitter back to the receiver
#define USIF_MODE_CFG_LB_SHIFT          4
#define USIF_MODE_CFG_ECH               (1 << 5)         // Echo received data to the transmitter
#define USIF_MODE_CFG_ECH_SHIFT         5
#define USIF_MODE_CFG_TXINV             (1 << 6)         // Invert the TX line
#define USIF_MODE_CFG_TXINV_SHIFT       6
#define USIF_MODE_CFG_RXINV             (1 << 7)         // Invert the RX line
#define USIF_MODE_CFG_RXINV_SHIFT       7
#define USIF_MODE_CFG_SCFRC             (1 << 8)         // Force the shift clock
#define USIF_MODE_CFG_SCFRC_SHIFT       8
#define USIF_MODE_CFG_SCPOL             (1 << 9)         // Shift clock polarity
#define USIF_MODE_CFG_SCPOL_SHIFT       9
#define USIF_MODE_CFG_SCPH              (1 << 10)        // Shift clock phase
#define USIF_MODE_CFG_SCPH_SHIFT        10
#define USIF_MODE_CFG_TXIDLE            (1 << 11)        // TX line level while idle
#define USIF_MODE_CFG_TXIDLE_SHIFT      11
#define USIF_MODE_CFG_ABEN              (1 << 12)        // Enable autobaud detection
#define USIF_MODE_CFG_ABEN_SHIFT        12
#define USIF_MODE_CFG_EQU               (1 << 14)        // Equalize received bits
#define USIF_MODE_CFG_EQU_SHIFT         14

/* Protocol Configuration Register (writable only while stopped) */
#define USIF_PRTC_CFG                   0x20
#define USIF_PRTC_CFG_CLEN              (0x1F << 0)      // Character length in bits
#define USIF_PRTC_CFG_CLEN_SHIFT        0
#define USIF_PRTC_CFG_HD                (1 << 7)         // Half-duplex mode
#define USIF_PRTC_CFG_HD_SHIFT          7
#define USIF_PRTC_CFG_PAR               (1 << 8)         // Enable parity
#define USIF_PRTC_CFG_PAR_SHIFT         8
#define USIF_PRTC_CFG_ODD               (1 << 9)         // Odd parity
#define USIF_PRTC_CFG_ODD_SHIFT         9
#define USIF_PRTC_CFG_ERRFE             (1 << 10)        // Report framing errors
#define USIF_PRTC_CFG_ERRFE_SHIFT       10
#define USIF_PRTC_CFG_STP2              (1 << 12)        // Two stop bits
#define USIF_PRTC_CFG_STP2_SHIFT        12
#define USIF_PRTC_CFG_RESWKUP           (1 << 13)        // Restart reception on wake-up
#define USIF_PRTC_CFG_RESWKUP_SHIFT     13
#define USIF_PRTC_CFG_FCIEN             (1 << 16)        // Hold transmission while the CTS input is inactive
#define USIF_PRTC_CFG_FCIEN_SHIFT       16
#define USIF_PRTC_CFG_FCOEN             (1 << 17)        // Drive RTS from the RX FIFO level
#define USIF_PRTC_CFG_FCOEN_SHIFT       17
#define USIF_PRTC_CFG_FCIINV            (1 << 18)        // Invert the CTS input
#define USIF_PRTC_CFG_FCIINV_SHIFT      18
#define USIF_PRTC_CFG_FCOTL             (0x3F << 20)     // RX FIFO level that deasserts RTS
#define USIF_PRTC_CFG_FCOTL_SHIFT       20
#define USIF_PRTC_CFG_SLIPEN            (1 << 28)        // Enable SLIP framing
#define USIF_PRTC_CFG_SLIPEN_SHIFT      28

/* Baud Rate Counter Register (writable only while stopped) */
#define USIF_BC_CFG                     0x28
#define USIF_BC_CFG_BCRV                (0x1FFF << 0)    // Bit time = 16 * (BCRV + 1) fractional-divider clocks
#define USIF_BC_CFG_BCRV_SHIFT          0

/* Fractional Divider Register (writable only while stopped) */
#define USIF_FDIV_CFG                   0x2C
#define USIF_FDIV_CFG_INC               (0x1FF << 0)     // Increment of the fractional divider
#define USIF_FDIV_CFG_INC_SHIFT         0
#define USIF_FDIV_CFG_DEC               (0xFFFFU << 16)  // Decrement of the fractional divider
#define USIF_FDIV_CFG_DEC_SHIFT         16

/* RX Inter-Character Timeout Register (writable only while stopped) */
#define USIF_ICTMO_CFG                  0x30
#define USIF_ICTMO_CFG_TMO              (0xFFFF << 0)    // Idle time that ends a received packet
#define USIF_ICTMO_CFG_TMO_SHIFT        0

/* Modem Status Register */
#define USIF_MSS_STAT                   0x34
#define USIF_MSS_STAT_FCO               (1 << 0)         // Flow-control (RTS) output state
#define USIF_MSS_STAT_FCO_SHIFT         0
#define USIF_MSS_STAT_FCI               (1 << 1)         // Flow-control (CTS) input state after FCIINV
#define USIF_MSS_STAT_FCI_SHIFT         1

/* TX FIFO Configuration Register (writable only while stopped) */
#define USIF_TXFIFO_CFG                 0x38
#define USIF_TXFIFO_CFG_TXBS            (0x3 << 0)       // TX burst size
#define USIF_TXFIFO_CFG_TXBS_SHIFT      0
#define USIF_TXFIFO_CFG_TXBS_1_WORD     0x0
#define USIF_TXFIFO_CFG_TXBS_2_WORD     0x1
#define USIF_TXFIFO_CFG_TXBS_4_WORD     0x2
#define USIF_TXFIFO_CFG_TXFA            (0x3 << 8)       // Characters per TX FIFO word
#define USIF_TXFIFO_CFG_TXFA_SHIFT      8
#define USIF_TXFIFO_CFG_TXFA_1          0x0
#define USIF_TXFIFO_CFG_TXFA_2          0x100
#define USIF_TXFIFO_CFG_TXFA_4          0x200
#define USIF_TXFIFO_CFG_TXFC            (1 << 16)        // TX FIFO controls the transfer flow
#define USIF_TXFIFO_CFG_TXFC_SHIFT      16

/* Transmit Packet Size Register */
#define USIF_TPS_CTRL                   0x3C
#define USIF_TPS_CTRL_TPS               (0x3FFF << 0)    // Characters in the next TX packet
#define USIF_TPS_CTRL_TPS_SHIFT         0

/* TX FIFO Status Register */
#define USIF_TXFIFO_STAT                0x40
#define USIF_TXFIFO_STAT_TXFFS          (0x1F << 0)      // Filled TX FIFO stages
#define USIF_TXFIFO_STAT_TXFFS_SHIFT    0
#define USIF_TXFIFO_STAT_TXBUSY         (1 << 8)         // Transmitter is shifting a character
#define USIF_TXFIFO_STAT_TXBUSY_SHIFT   8

/* RX FIFO Configuration Register (writable only while stopped) */
#define USIF_RXFIFO_CFG                 0x44
#define USIF_RXFIFO_CFG_RXBS            (0x3 << 0)       // RX burst size
#define USIF_RXFIFO_CFG_RXBS_SHIFT      0
#define USIF_RXFIFO_CFG_RXBS_1_WORD     0x0
#define USIF_RXFIFO_CFG_RXBS_2_WORD     0x1
#define USIF_RXFIFO_CFG_RXBS_4_WORD     0x2
#define USIF_RXFIFO_CFG_RXFA            (0x3 << 8)       // Characters per RX FIFO word
#define USIF_RXFIFO_CFG_RXFA_SHIFT      8
#define USIF_RXFIFO_CFG_RXFA_1          0x0
#define USIF_RXFIFO_CFG_RXFA_2          0x100
#define USIF_RXFIFO_CFG_RXFA_4          0x200
#define USIF_RXFIFO_CFG_RXFC            (1 << 16)        // RX FIFO controls the transfer flow
#define USIF_RXFIFO_CFG_RXFC_SHIFT      16

/* Maximum Receive Packet Size Register */
#define USIF_MRPS_CTRL                  0x48
#define USIF_MRPS_CTRL_MRPS             (0x3FFF << 0)    // Characters that end the RX packet
#define USIF_MRPS_CTRL_MRPS_SHIFT       0

/* Received Packet Size Register */
#define USIF_RPS_STAT                   0x4C
#define USIF_RPS_STAT_RPS               (0x3FFF << 0)    // Characters in the last RX packet
#define USIF_RPS_STAT_RPS_SHIFT         0

/* RX FIFO Status Register */
#define USIF_RXFIFO_STAT                0x50
#define USIF_RXFIFO_STAT_RXFFS          (0x1F << 0)      // Filled RX FIFO stages
#define USIF_RXFIFO_STAT_RXFFS_SHIFT    0

/* Error Interrupt Mask Register */
#define USIF_ERRIRQSM                   0x60
#define USIF_ERRIRQSM_RXFUFL            (1 << 0)         // RX FIFO underflow
#define USIF_ERRIRQSM_RXFUFL_SHIFT      0
#define USIF_ERRIRQSM_RXFOFL            (1 << 1)         // RX FIFO overflow
#define USIF_ERRIRQSM_RXFOFL_SHIFT      1

/* Error Interrupt Raw Status Register */
#define USIF_ERRIRQSS                   0x64
#define USIF_ERRIRQSS_RXFUFL            (1 << 0)         // RX FIFO underflow
#define USIF_ERRIRQSS_RXFUFL_SHIFT      0
#define USIF_ERRIRQSS_RXFOFL            (1 << 1)         // RX FIFO overflow
#define USIF_ERRIRQSS_RXFOFL_SHIFT      1

/* Error Interrupt Clear Register */
#define USIF_ERRIRQSC                   0x68
#define USIF_ERRIRQSC_RXFUFL            (1 << 0)         // RX FIFO underflow
#define USIF_ERRIRQSC_RXFUFL_SHIFT      0
#define USIF_ERRIRQSC_RXFOFL            (1 << 1)         // RX FIFO overflow
#define USIF_ERRIRQSC_RXFOFL_SHIFT      1

/* Protocol Interrupt Mask Register */
#define USIF_PIRQSM                     0x70
#define USIF_PIRQSM_FCI                 (1 << 1)         // Flow-control (CTS) input changed
#define USIF_PIRQSM_FCI_SHIFT           1
#define USIF_PIRQSM_TXEND               (1 << 6)         // Transmit packet completed
#define USIF_PIRQSM_TXEND_SHIFT         6
#define USIF_PIRQSM_RXEND               (1 << 7)         // Receive packet completed
#define USIF_PIRQSM_RXEND_SHIFT         7

/* Protocol Interrupt Raw Status Register */
#define USIF_PIRQSS                     0x74
#define USIF_PIRQSS_FCI                 (1 << 1)         // Flow-control (CTS) input changed
#define USIF_PIRQSS_FCI_SHIFT           1
#define USIF_PIRQSS_TXEND               (1 << 6)         // Transmit packet completed
#define USIF_PIRQSS_TXEND_SHIFT         6
#define USIF_PIRQSS_RXEND               (1 << 7)         // Receive packet completed
#define USIF_PIRQSS_RXEND_SHIFT         7

/* Protocol Interrupt Clear Register */
#define USIF_PIRQSC                     0x78
#define USIF_PIRQSC_FCI                 (1 << 1)         // Flow-control (CTS) input changed
#define USIF_PIRQSC_FCI_SHIFT           1
#define USIF_PIRQSC_TXEND               (1 << 6)         // Transmit packet completed
#define USIF_PIRQSC_TXEND_SHIFT         6
#define USIF_PIRQSC_RXEND               (1 << 7)         // Receive packet completed
#define USIF_PIRQSC_RXEND_SHIFT         7

/* Raw Interrupt Status Register */
#define USIF_RIS                        0x80
#define USIF_RIS_RXLSREQ                (1 << 0)         // RX last single request
#define USIF_RIS_RXLSREQ_SHIFT          0
#define USIF_RIS_RXSREQ                 (1 << 1)         // RX single request
#define USIF_RIS_RXSREQ_SHIFT           1
#define USIF_RIS_RXLBREQ                (1 << 2)         // RX last burst request
#define USIF_RIS_RXLBREQ_SHIFT          2
#define USIF_RIS_RXBREQ                 (1 << 3)         // RX burst request
#define USIF_RIS_RXBREQ_SHIFT           3
#define USIF_RIS_TXLSREQ                (1 << 4)         // TX last single request
#define USIF_RIS_TXLSREQ_SHIFT          4
#define USIF_RIS_TXSREQ                 (1 << 5)         // TX single request
#define USIF_RIS_TXSREQ_SHIFT           5
#define USIF_RIS_TXLBREQ                (1 << 6)         // TX last burst request
#define USIF_RIS_TXLBREQ_SHIFT          6
#define USIF_RIS_TXBREQ                 (1 << 7)         // TX burst request
#define USIF_RIS_TXBREQ_SHIFT           7
#define USIF_RIS_AB                     (1 << 8)         // Autobaud detection
#define USIF_RIS_AB_SHIFT               8
#define USIF_RIS_ERR                    (1 << 9)         // Error group (ERRIRQSS & ERRIRQSM)
#define USIF_RIS_ERR_SHIFT              9
#define USIF_RIS_PIRQ                   (1 << 10)        // Protocol group (PIRQSS & PIRQSM)
#define USIF_RIS_PIRQ_SHIFT             10

/* Interrupt Mask Control Register */
#define USIF_IMSC                       0x84
#define USIF_IMSC_RXLSREQ               (1 << 0)         // RX last single request
#define USIF_IMSC_RXLSREQ_SHIFT         0
#define USIF_IMSC_RXSREQ                (1 << 1)         // RX single request
#define USIF_IMSC_RXSREQ_SHIFT          1
#define USIF_IMSC_RXLBREQ               (1 << 2)         // RX last burst request
#define USIF_IMSC_RXLBREQ_SHIFT         2
#define USIF_IMSC_RXBREQ                (1 << 3)         // RX burst request
#define USIF_IMSC_RXBREQ_SHIFT          3
#define USIF_IMSC_TXLSREQ               (1 << 4)         // TX last single request
#define USIF_IMSC_TXLSREQ_SHIFT         4
#define USIF_IMSC_TXSREQ                (1 << 5)         // TX single request
#define USIF_IMSC_TXSREQ_SHIFT          5
#define USIF_IMSC_TXLBREQ               (1 << 6)         // TX last burst request
#define USIF_IMSC_TXLBREQ_SHIFT         6
#define USIF_IMSC_TXBREQ                (1 << 7)         // TX burst request
#define USIF_IMSC_TXBREQ_SHIFT          7
#define USIF_IMSC_AB                    (1 << 8)         // Autobaud detection
#define USIF_IMSC_AB_SHIFT              8
#define USIF_IMSC_ERR                   (1 << 9)         // Error group (ERRIRQSS & ERRIRQSM)
#define USIF_IMSC_ERR_SHIFT             9
#define USIF_IMSC_PIRQ                  (1 << 10)        // Protocol group (PIRQSS & PIRQSM)
#define USIF_IMSC_PIRQ_SHIFT            10

/* Masked Interrupt Status Register */
#define USIF_MIS                        0x88
#define USIF_MIS_RXLSREQ                (1 << 0)         // RX last single request
#define USIF_MIS_RXLSREQ_SHIFT          0
#define USIF_MIS_RXSREQ                 (1 << 1)         // RX single request
#define USIF_MIS_RXSREQ_SHIFT           1
#define USIF_MIS_RXLBREQ                (1 << 2)         // RX last burst request
#define USIF_MIS_RXLBREQ_SHIFT          2
#define USIF_MIS_RXBREQ                 (1 << 3)         // RX burst request
#define USIF_MIS_RXBREQ_SHIFT           3
#define USIF_MIS_TXLSREQ                (1 << 4)         // TX last single request
#define USIF_MIS_TXLSREQ_SHIFT          4
#define USIF_MIS_TXSREQ                 (1 << 5)         // TX single request
#define USIF_MIS_TXSREQ_SHIFT           5
#define USIF_MIS_TXLBREQ                (1 << 6)         // TX last burst request
#define USIF_MIS_TXLBREQ_SHIFT          6
#define USIF_MIS_TXBREQ                 (1 << 7)         // TX burst request
#define USIF_MIS_TXBREQ_SHIFT           7
#define USIF_MIS_AB                     (1 << 8)         // Autobaud detection
#define USIF_MIS_AB_SHIFT               8
#define USIF_MIS_ERR                    (1 << 9)         // Error group (ERRIRQSS & ERRIRQSM)
#define USIF_MIS_ERR_SHIFT              9
#define USIF_MIS_PIRQ                   (1 << 10)        // Protocol group (PIRQSS & PIRQSM)
#define USIF_MIS_PIRQ_SHIFT             10

/* Interrupt Clear Register (ERR and PIRQ clear through their groups) */
#define USIF_ICR                        0x8C
#define USIF_ICR_RXLSREQ                (1 << 0)         // RX last single request
#define USIF_ICR_RXLSREQ_SHIFT          0
#define USIF_ICR_RXSREQ                 (1 << 1)         // RX single request
#define USIF_ICR_RXSREQ_SHIFT           1
#define USIF_ICR_RXLBREQ                (1 << 2)         // RX last burst request
#define USIF_ICR_RXLBREQ_SHIFT          2
#define USIF_ICR_RXBREQ                 (1 << 3)         // RX burst request
#define USIF_ICR_RXBREQ_SHIFT           3
#define USIF_ICR_TXLSREQ                (1 << 4)         // TX last single request
#define USIF_ICR_TXLSREQ_SHIFT          4
#define USIF_ICR_TXSREQ                 (1 << 5)         // TX single request
#define USIF_ICR_TXSREQ_SHIFT           5
#define USIF_ICR_TXLBREQ                (1 << 6)         // TX last burst request
#define USIF_ICR_TXLBREQ_SHIFT          6
#define USIF_ICR_TXBREQ                 (1 << 7)         // TX burst request
#define USIF_ICR_TXBREQ_SHIFT           7
#define USIF_ICR_AB                     (1 << 8)         // Autobaud detection
#define USIF_ICR_AB_SHIFT               8
#define USIF_ICR_ERR                    (1 << 9)         // Error group (ERRIRQSS & ERRIRQSM)
#define USIF_ICR_ERR_SHIFT              9
#define USIF_ICR_PIRQ                   (1 << 10)        // Protocol group (PIRQSS & PIRQSM)
#define USIF_ICR_PIRQ_SHIFT             10

/* Interrupt Set Register */
#define USIF_ISR                        0x90
#define USIF_ISR_RXLSREQ                (1 << 0)         // RX last single request
#define USIF_ISR_RXLSREQ_SHIFT          0
#define USIF_ISR_RXSREQ                 (1 << 1)         // RX single request
#define USIF_ISR_RXSREQ_SHIFT           1
#define USIF_ISR_RXLBREQ                (1 << 2)         // RX last burst request
#define USIF_ISR_RXLBREQ_SHIFT          2
#define USIF_ISR_RXBREQ                 (1 << 3)         // RX burst request
#define USIF_ISR_RXBREQ_SHIFT           3
#define USIF_ISR_TXLSREQ                (1 << 4)         // TX last single request
#define USIF_ISR_TXLSREQ_SHIFT          4
#define USIF_ISR_TXSREQ                 (1 << 5)         // TX single request
#define USIF_ISR_TXSREQ_SHIFT           5
#define USIF_ISR_TXLBREQ                (1 << 6)         // TX last burst request
#define USIF_ISR_TXLBREQ_SHIFT          6
#define USIF_ISR_TXBREQ                 (1 << 7)         // TX burst request
#define USIF_ISR_TXBREQ_SHIFT           7
#define USIF_ISR_AB                     (1 << 8)         // Autobaud detection
#define USIF_ISR_AB_SHIFT               8
#define USIF_ISR_ERR                    (1 << 9)         // Error group (ERRIRQSS & ERRIRQSM)
#define USIF_ISR_ERR_SHIFT              9
#define USIF_ISR_PIRQ                   (1 << 10)        // Protocol group (PIRQSS & PIRQSM)
#define USIF_ISR_PIRQ_SHIFT             10

/* DMA Request Enable Register */
#define USIF_DMAE                       0x94
#define USIF_DMAE_RXLSREQ               (1 << 0)         // RX last single request
#define USIF_DMAE_RXLSREQ_SHIFT         0
#define USIF_DMAE_RXSREQ                (1 << 1)         // RX single request
#define USIF_DMAE_RXSREQ_SHIFT          1
#define USIF_DMAE_RXLBREQ               (1 << 2)         // RX last burst request
#define USIF_DMAE_RXLBREQ_SHIFT         2
#define USIF_DMAE_RXBREQ                (1 << 3)         // RX burst request
#define USIF_DMAE_RXBREQ_SHIFT          3
#define USIF_DMAE_TXLSREQ               (1 << 4)         // TX last single request
#define USIF_DMAE_TXLSREQ_SHIFT         4
#define USIF_DMAE_TXSREQ                (1 << 5)         // TX single request
#define USIF_DMAE_TXSREQ_SHIFT          5
#define USIF_DMAE_TXLBREQ               (1 << 6)         // TX last burst request
#define USIF_DMAE_TXLBREQ_SHIFT         6
#define USIF_DMAE_TXBREQ                (1 << 7)         // TX burst request
#define USIF_DMAE_TXBREQ_SHIFT          7

/* Transmission Data Register */
#define USIF_TXD                        0x4000

/* Reception Data Register */
#define USIF_RXD                        0x8000

extern const DebugRegs ifx_usif_debug_regs;
