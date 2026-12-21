#pragma once

#include "qemu/debug-regs.h"
#include "hw/ifx/mod-regs.h"

// I2Cv2 [MOD_NUM=F057, MOD_REV=12, MOD_32BIT=C0]
// New I2C interface (see I2C in TC27x datasheet)
#define I2Cv2_IO_SIZE                           0x00100000
/* Clock Control Register */
#define I2Cv2_CLC                               0x00

/* Module Identifier Register */
#define I2Cv2_ID                                0x08

/* RUN Control Register */
#define I2Cv2_RUNCTRL                           0x10
#define I2Cv2_RUNCTRL_RUN                       (1 << 0)         // Enable I2C-bus Interface
#define I2Cv2_RUNCTRL_RUN_SHIFT                 0

/* End Data Control Register */
#define I2Cv2_ENDDCTRL                          0x14
#define I2Cv2_ENDDCTRL_SETRSC                   (1 << 0)         // Set Restart Condition
#define I2Cv2_ENDDCTRL_SETRSC_SHIFT             0
#define I2Cv2_ENDDCTRL_SETEND                   (1 << 1)         // Set End of Transmission
#define I2Cv2_ENDDCTRL_SETEND_SHIFT             1

/* Fractional Divider Configuration Register */
#define I2Cv2_FDIVCFG                           0x18
#define I2Cv2_FDIVCFG_DEC                       (0x7FF << 0)     // Decrement Value of Fractional Divider
#define I2Cv2_FDIVCFG_DEC_SHIFT                 0
#define I2Cv2_FDIVCFG_INC                       (0xFF << 16)     // Increment Value of Fractional Divider
#define I2Cv2_FDIVCFG_INC_SHIFT                 16

/* Fractional Divider High-speed Mode Configuration Register */
#define I2Cv2_FDIVHIGHCFG                       0x1C
#define I2Cv2_FDIVHIGHCFG_DEC                   (0x7FF << 0)     // Decrement Value of Fractional Divider
#define I2Cv2_FDIVHIGHCFG_DEC_SHIFT             0
#define I2Cv2_FDIVHIGHCFG_INC                   (0xFF << 16)     // Increment Value of Fractional Divider
#define I2Cv2_FDIVHIGHCFG_INC_SHIFT             16

/* Address Configuration Register */
#define I2Cv2_ADDRCFG                           0x20
#define I2Cv2_ADDRCFG_ADR                       (0x3FF << 0)     // I2C-bus Device Address (slave)
#define I2Cv2_ADDRCFG_ADR_SHIFT                 0
#define I2Cv2_ADDRCFG_TBAM                      (1 << 16)        // Ten Bit Address Mode
#define I2Cv2_ADDRCFG_TBAM_SHIFT                16
#define I2Cv2_ADDRCFG_GCE                       (1 << 17)        // General Call Enable
#define I2Cv2_ADDRCFG_GCE_SHIFT                 17
#define I2Cv2_ADDRCFG_MCE                       (1 << 18)        // Master Code Enable
#define I2Cv2_ADDRCFG_MCE_SHIFT                 18
#define I2Cv2_ADDRCFG_MnS                       (1 << 19)        // Master / not Slave
#define I2Cv2_ADDRCFG_MnS_SHIFT                 19
#define I2Cv2_ADDRCFG_SONA                      (1 << 20)        // Stop on Not-acknowledge
#define I2Cv2_ADDRCFG_SONA_SHIFT                20
#define I2Cv2_ADDRCFG_SOPE                      (1 << 21)        // Stop on Packet End
#define I2Cv2_ADDRCFG_SOPE_SHIFT                21

/* Bus Status Register */
#define I2Cv2_BUSSTAT                           0x24
#define I2Cv2_BUSSTAT_BS                        (0x3 << 0)       // Bus Status
#define I2Cv2_BUSSTAT_BS_SHIFT                  0
#define I2Cv2_BUSSTAT_BS_FREE                   0x0
#define I2Cv2_BUSSTAT_BS_BUSY_OTHER_MASTER      0x1
#define I2Cv2_BUSSTAT_BS_BUSY_MASTER            0x2
#define I2Cv2_BUSSTAT_BS_BUSY_SLAVE             0x3
#define I2Cv2_BUSSTAT_RnW                       (1 << 2)         // Read/not Write
#define I2Cv2_BUSSTAT_RnW_SHIFT                 2

/* FIFO Configuration Register */
#define I2Cv2_FIFOCFG                           0x28
#define I2Cv2_FIFOCFG_RXBS                      (0x3 << 0)       // RX Burst Size
#define I2Cv2_FIFOCFG_RXBS_SHIFT                0
#define I2Cv2_FIFOCFG_RXBS_1_WORD               0x0
#define I2Cv2_FIFOCFG_RXBS_2_WORD               0x1
#define I2Cv2_FIFOCFG_RXBS_4_WORD               0x2
#define I2Cv2_FIFOCFG_TXBS                      (0x3 << 4)       // TX Burst Size
#define I2Cv2_FIFOCFG_TXBS_SHIFT                4
#define I2Cv2_FIFOCFG_TXBS_1_WORD               0x0
#define I2Cv2_FIFOCFG_TXBS_2_WORD               0x10
#define I2Cv2_FIFOCFG_TXBS_4_WORD               0x20
#define I2Cv2_FIFOCFG_RXFA                      (0x3 << 8)       // RX FIFO Alignment
#define I2Cv2_FIFOCFG_RXFA_SHIFT                8
#define I2Cv2_FIFOCFG_RXFA_1                    0x0
#define I2Cv2_FIFOCFG_RXFA_2                    0x100
#define I2Cv2_FIFOCFG_RXFA_4                    0x200
#define I2Cv2_FIFOCFG_TXFA                      (0x3 << 12)      // TX FIFO Alignment
#define I2Cv2_FIFOCFG_TXFA_SHIFT                12
#define I2Cv2_FIFOCFG_TXFA_1                    0x0
#define I2Cv2_FIFOCFG_TXFA_2                    0x1000
#define I2Cv2_FIFOCFG_TXFA_4                    0x2000
#define I2Cv2_FIFOCFG_RXFC                      (1 << 16)        // RX FIFO Flow Control
#define I2Cv2_FIFOCFG_RXFC_SHIFT                16
#define I2Cv2_FIFOCFG_TXFC                      (1 << 17)        // TX FIFO Flow Control
#define I2Cv2_FIFOCFG_TXFC_SHIFT                17

/* Maximum Received Packet Size Control Register */
#define I2Cv2_MRPSCTRL                          0x2C
#define I2Cv2_MRPSCTRL_MRPS                     (0x3FFF << 0)    // Maximum Received Packet Size
#define I2Cv2_MRPSCTRL_MRPS_SHIFT               0

/* Received Packet Size Status Register */
#define I2Cv2_RPSSTAT                           0x30
#define I2Cv2_RPSSTAT_RPS                       (0x3FFF << 0)    // Received Packet Size
#define I2Cv2_RPSSTAT_RPS_SHIFT                 0

/* Transmit Packet Size Control Register */
#define I2Cv2_TPSCTRL                           0x34
#define I2Cv2_TPSCTRL_TPS                       (0x3FFF << 0)    // Transmit Packet Size
#define I2Cv2_TPSCTRL_TPS_SHIFT                 0

/* Filled FIFO Stages Status Register */
#define I2Cv2_FFSSTAT                           0x38
#define I2Cv2_FFSSTAT_FFS                       (0x3F << 0)      // Filled FIFO Stages
#define I2Cv2_FFSSTAT_FFS_SHIFT                 0

/* Timing Configuration Register */
#define I2Cv2_TIMCFG                            0x40
#define I2Cv2_TIMCFG_SDA_DEL_HD_DAT             (0x3F << 0)      // SDA Delay Stages for Data Hold Time
#define I2Cv2_TIMCFG_SDA_DEL_HD_DAT_SHIFT       0
#define I2Cv2_TIMCFG_HS_SDA_DEL_HD_DAT          (0x7 << 6)       // SDA Delay Stages for Data Hold Time in Highspeed Mode
#define I2Cv2_TIMCFG_HS_SDA_DEL_HD_DAT_SHIFT    6
#define I2Cv2_TIMCFG_SCL_DEL_HD_STA             (0x7 << 9)       // SCL Delay Stages for Hold Time Start (Restart) Bit
#define I2Cv2_TIMCFG_SCL_DEL_HD_STA_SHIFT       9
#define I2Cv2_TIMCFG_EN_SCL_LOW_LEN             (1 << 14)        // Enable Direct Configuration of SCL Low Period Length in Fast Mode
#define I2Cv2_TIMCFG_EN_SCL_LOW_LEN_SHIFT       14
#define I2Cv2_TIMCFG_FS_SCL_LOW                 (1 << 15)        // Set Fast Mode SCL Low Period Timing
#define I2Cv2_TIMCFG_FS_SCL_LOW_SHIFT           15
#define I2Cv2_TIMCFG_HS_SDA_DEL                 (0x7 << 16)      // SDA Delay Stages for Start/Stop bit in Highspeed Mode
#define I2Cv2_TIMCFG_HS_SDA_DEL_SHIFT           16
#define I2Cv2_TIMCFG_SCL_LOW_LEN                (0xFFU << 24)    // SCL Low Length in Fast Mode
#define I2Cv2_TIMCFG_SCL_LOW_LEN_SHIFT          24

/* Error Interrupt Request Source Mask Register */
#define I2Cv2_ERRIRQSM                          0x60
#define I2Cv2_ERRIRQSM_RXF_UFL                  (1 << 0)         // RX FIFO Underflow
#define I2Cv2_ERRIRQSM_RXF_UFL_SHIFT            0
#define I2Cv2_ERRIRQSM_RXF_OFL                  (1 << 1)         // RX FIFO Overflow
#define I2Cv2_ERRIRQSM_RXF_OFL_SHIFT            1
#define I2Cv2_ERRIRQSM_TXF_UFL                  (1 << 2)         // TX FIFO Underflow
#define I2Cv2_ERRIRQSM_TXF_UFL_SHIFT            2
#define I2Cv2_ERRIRQSM_TXF_OFL                  (1 << 3)         // TX FIFO Overflow
#define I2Cv2_ERRIRQSM_TXF_OFL_SHIFT            3

/* Error Interrupt Request Source Status Register */
#define I2Cv2_ERRIRQSS                          0x64
#define I2Cv2_ERRIRQSS_RXF_UFL                  (1 << 0)         // RX FIFO Underflow
#define I2Cv2_ERRIRQSS_RXF_UFL_SHIFT            0
#define I2Cv2_ERRIRQSS_RXF_OFL                  (1 << 1)         // RX FIFO Overflow
#define I2Cv2_ERRIRQSS_RXF_OFL_SHIFT            1
#define I2Cv2_ERRIRQSS_TXF_UFL                  (1 << 2)         // TX FIFO Underflow
#define I2Cv2_ERRIRQSS_TXF_UFL_SHIFT            2
#define I2Cv2_ERRIRQSS_TXF_OFL                  (1 << 3)         // TX FIFO Overflow
#define I2Cv2_ERRIRQSS_TXF_OFL_SHIFT            3

/* Error Interrupt Request Source Clear Register */
#define I2Cv2_ERRIRQSC                          0x68
#define I2Cv2_ERRIRQSC_RXF_UFL                  (1 << 0)         // RX FIFO Underflow
#define I2Cv2_ERRIRQSC_RXF_UFL_SHIFT            0
#define I2Cv2_ERRIRQSC_RXF_OFL                  (1 << 1)         // RX FIFO Overflow
#define I2Cv2_ERRIRQSC_RXF_OFL_SHIFT            1
#define I2Cv2_ERRIRQSC_TXF_UFL                  (1 << 2)         // TX FIFO Underflow
#define I2Cv2_ERRIRQSC_TXF_UFL_SHIFT            2
#define I2Cv2_ERRIRQSC_TXF_OFL                  (1 << 3)         // TX FIFO Overflow
#define I2Cv2_ERRIRQSC_TXF_OFL_SHIFT            3

/* Protocol Interrupt Request Source Mask Register */
#define I2Cv2_PIRQSM                            0x70
#define I2Cv2_PIRQSM_AM                         (1 << 0)         // Address Match
#define I2Cv2_PIRQSM_AM_SHIFT                   0
#define I2Cv2_PIRQSM_GC                         (1 << 1)         // General Call
#define I2Cv2_PIRQSM_GC_SHIFT                   1
#define I2Cv2_PIRQSM_MC                         (1 << 2)         // Master Code
#define I2Cv2_PIRQSM_MC_SHIFT                   2
#define I2Cv2_PIRQSM_AL                         (1 << 3)         // Arbitration Lost
#define I2Cv2_PIRQSM_AL_SHIFT                   3
#define I2Cv2_PIRQSM_NACK                       (1 << 4)         // Not-acknowledge Received
#define I2Cv2_PIRQSM_NACK_SHIFT                 4
#define I2Cv2_PIRQSM_TX_END                     (1 << 5)         // Transmission End
#define I2Cv2_PIRQSM_TX_END_SHIFT               5
#define I2Cv2_PIRQSM_RX                         (1 << 6)         // Receive Mode
#define I2Cv2_PIRQSM_RX_SHIFT                   6

/* Protocol Interrupt Request Source Status Register */
#define I2Cv2_PIRQSS                            0x74
#define I2Cv2_PIRQSS_AM                         (1 << 0)         // Address Match
#define I2Cv2_PIRQSS_AM_SHIFT                   0
#define I2Cv2_PIRQSS_GC                         (1 << 1)         // General Call
#define I2Cv2_PIRQSS_GC_SHIFT                   1
#define I2Cv2_PIRQSS_MC                         (1 << 2)         // Master Code
#define I2Cv2_PIRQSS_MC_SHIFT                   2
#define I2Cv2_PIRQSS_AL                         (1 << 3)         // Arbitration Lost
#define I2Cv2_PIRQSS_AL_SHIFT                   3
#define I2Cv2_PIRQSS_NACK                       (1 << 4)         // Not-acknowledge Received
#define I2Cv2_PIRQSS_NACK_SHIFT                 4
#define I2Cv2_PIRQSS_TX_END                     (1 << 5)         // Transmission End
#define I2Cv2_PIRQSS_TX_END_SHIFT               5
#define I2Cv2_PIRQSS_RX                         (1 << 6)         // Receive Mode
#define I2Cv2_PIRQSS_RX_SHIFT                   6

/* Protocol Interrupt Request Source Clear Register */
#define I2Cv2_PIRQSC                            0x78
#define I2Cv2_PIRQSC_AM                         (1 << 0)         // Address Match
#define I2Cv2_PIRQSC_AM_SHIFT                   0
#define I2Cv2_PIRQSC_GC                         (1 << 1)         // General Call
#define I2Cv2_PIRQSC_GC_SHIFT                   1
#define I2Cv2_PIRQSC_MC                         (1 << 2)         // Master Code
#define I2Cv2_PIRQSC_MC_SHIFT                   2
#define I2Cv2_PIRQSC_AL                         (1 << 3)         // Arbitration Lost
#define I2Cv2_PIRQSC_AL_SHIFT                   3
#define I2Cv2_PIRQSC_NACK                       (1 << 4)         // Not-acknowledge Received
#define I2Cv2_PIRQSC_NACK_SHIFT                 4
#define I2Cv2_PIRQSC_TX_END                     (1 << 5)         // Transmission End
#define I2Cv2_PIRQSC_TX_END_SHIFT               5
#define I2Cv2_PIRQSC_RX                         (1 << 6)         // Receive Mode
#define I2Cv2_PIRQSC_RX_SHIFT                   6

/* Raw Interrupt Status Register */
#define I2Cv2_RIS                               0x80
#define I2Cv2_RIS_LSREQ_INT                     (1 << 0)         // Last Single Request Interrupt
#define I2Cv2_RIS_LSREQ_INT_SHIFT               0
#define I2Cv2_RIS_SREQ_INT                      (1 << 1)         // Single Request Interrupt
#define I2Cv2_RIS_SREQ_INT_SHIFT                1
#define I2Cv2_RIS_LBREQ_INT                     (1 << 2)         // Last Burst Request Interrupt
#define I2Cv2_RIS_LBREQ_INT_SHIFT               2
#define I2Cv2_RIS_BREQ_INT                      (1 << 3)         // Burst Request Interrupt
#define I2Cv2_RIS_BREQ_INT_SHIFT                3
#define I2Cv2_RIS_I2C_ERR_INT                   (1 << 4)         // I2C Error Interrupt
#define I2Cv2_RIS_I2C_ERR_INT_SHIFT             4
#define I2Cv2_RIS_I2C_P_INT                     (1 << 5)         // I2C Protocol Interrupt
#define I2Cv2_RIS_I2C_P_INT_SHIFT               5

/* Interrupt Mask Control Register */
#define I2Cv2_IMSC                              0x84
#define I2Cv2_IMSC_LSREQ_INT                    (1 << 0)         // Last Single Request Interrupt
#define I2Cv2_IMSC_LSREQ_INT_SHIFT              0
#define I2Cv2_IMSC_SREQ_INT                     (1 << 1)         // Single Request Interrupt
#define I2Cv2_IMSC_SREQ_INT_SHIFT               1
#define I2Cv2_IMSC_LBREQ_INT                    (1 << 2)         // Last Burst Request Interrupt
#define I2Cv2_IMSC_LBREQ_INT_SHIFT              2
#define I2Cv2_IMSC_BREQ_INT                     (1 << 3)         // Burst Request Interrupt
#define I2Cv2_IMSC_BREQ_INT_SHIFT               3
#define I2Cv2_IMSC_I2C_ERR_INT                  (1 << 4)         // I2C Error Interrupt
#define I2Cv2_IMSC_I2C_ERR_INT_SHIFT            4
#define I2Cv2_IMSC_I2C_P_INT                    (1 << 5)         // I2C Protocol Interrupt
#define I2Cv2_IMSC_I2C_P_INT_SHIFT              5

/* Masked Interrupt Status */
#define I2Cv2_MIS                               0x88
#define I2Cv2_MIS_LSREQ_INT                     (1 << 0)         // Last Single Request Interrupt
#define I2Cv2_MIS_LSREQ_INT_SHIFT               0
#define I2Cv2_MIS_SREQ_INT                      (1 << 1)         // Single Request Interrupt
#define I2Cv2_MIS_SREQ_INT_SHIFT                1
#define I2Cv2_MIS_LBREQ_INT                     (1 << 2)         // Last Burst Request Interrupt
#define I2Cv2_MIS_LBREQ_INT_SHIFT               2
#define I2Cv2_MIS_BREQ_INT                      (1 << 3)         // Burst Request Interrupt
#define I2Cv2_MIS_BREQ_INT_SHIFT                3
#define I2Cv2_MIS_I2C_ERR_INT                   (1 << 4)         // I2C Error Interrupt
#define I2Cv2_MIS_I2C_ERR_INT_SHIFT             4
#define I2Cv2_MIS_I2C_P_INT                     (1 << 5)         // I2C Protocol Interrupt
#define I2Cv2_MIS_I2C_P_INT_SHIFT               5

/* Interrupt Clear Register */
#define I2Cv2_ICR                               0x8C
#define I2Cv2_ICR_LSREQ_INT                     (1 << 0)         // Last Single Request Interrupt
#define I2Cv2_ICR_LSREQ_INT_SHIFT               0
#define I2Cv2_ICR_SREQ_INT                      (1 << 1)         // Single Request Interrupt
#define I2Cv2_ICR_SREQ_INT_SHIFT                1
#define I2Cv2_ICR_LBREQ_INT                     (1 << 2)         // Last Burst Request Interrupt
#define I2Cv2_ICR_LBREQ_INT_SHIFT               2
#define I2Cv2_ICR_BREQ_INT                      (1 << 3)         // Burst Request Interrupt
#define I2Cv2_ICR_BREQ_INT_SHIFT                3
#define I2Cv2_ICR_I2C_ERR_INT                   (1 << 4)         // I2C Error Interrupt
#define I2Cv2_ICR_I2C_ERR_INT_SHIFT             4
#define I2Cv2_ICR_I2C_P_INT                     (1 << 5)         // I2C Protocol Interrupt
#define I2Cv2_ICR_I2C_P_INT_SHIFT               5

/* Interrupt Set Register */
#define I2Cv2_ISR                               0x90
#define I2Cv2_ISR_LSREQ_INT                     (1 << 0)         // Last Single Request Interrupt
#define I2Cv2_ISR_LSREQ_INT_SHIFT               0
#define I2Cv2_ISR_SREQ_INT                      (1 << 1)         // Single Request Interrupt
#define I2Cv2_ISR_SREQ_INT_SHIFT                1
#define I2Cv2_ISR_LBREQ_INT                     (1 << 2)         // Last Burst Request Interrupt
#define I2Cv2_ISR_LBREQ_INT_SHIFT               2
#define I2Cv2_ISR_BREQ_INT                      (1 << 3)         // Burst Request Interrupt
#define I2Cv2_ISR_BREQ_INT_SHIFT                3
#define I2Cv2_ISR_I2C_ERR_INT                   (1 << 4)         // I2C Error Interrupt
#define I2Cv2_ISR_I2C_ERR_INT_SHIFT             4
#define I2Cv2_ISR_I2C_P_INT                     (1 << 5)         // I2C Protocol Interrupt
#define I2Cv2_ISR_I2C_P_INT_SHIFT               5

/* DMA Control */
#define I2Cv2_DMAE                              0x94
#define I2Cv2_DMAE_LSREQ_INT                    (1 << 0)         // Last Single Request Interrupt
#define I2Cv2_DMAE_LSREQ_INT_SHIFT              0
#define I2Cv2_DMAE_SREQ_INT                     (1 << 1)         // Single Request Interrupt
#define I2Cv2_DMAE_SREQ_INT_SHIFT               1
#define I2Cv2_DMAE_LBREQ_INT                    (1 << 2)         // Last Burst Request Interrupt
#define I2Cv2_DMAE_LBREQ_INT_SHIFT              2
#define I2Cv2_DMAE_BREQ_INT                     (1 << 3)         // Burst Request Interrupt
#define I2Cv2_DMAE_BREQ_INT_SHIFT               3

/* Transmission Data Register */
#define I2Cv2_TXD                               0x8000
#define I2Cv2_TXD_BYTE0                         (0xFF << 0)
#define I2Cv2_TXD_BYTE0_SHIFT                   0
#define I2Cv2_TXD_BYTE1                         (0xFF << 8)
#define I2Cv2_TXD_BYTE1_SHIFT                   8
#define I2Cv2_TXD_BYTE2                         (0xFF << 16)
#define I2Cv2_TXD_BYTE2_SHIFT                   16
#define I2Cv2_TXD_BYTE3                         (0xFFU << 24)
#define I2Cv2_TXD_BYTE3_SHIFT                   24

/* Reception Data Register */
#define I2Cv2_RXD                               0xC000
#define I2Cv2_RXD_BYTE0                         (0xFF << 0)
#define I2Cv2_RXD_BYTE0_SHIFT                   0
#define I2Cv2_RXD_BYTE1                         (0xFF << 8)
#define I2Cv2_RXD_BYTE1_SHIFT                   8
#define I2Cv2_RXD_BYTE2                         (0xFF << 16)
#define I2Cv2_RXD_BYTE2_SHIFT                   16
#define I2Cv2_RXD_BYTE3                         (0xFFU << 24)
#define I2Cv2_RXD_BYTE3_SHIFT                   24

extern const DebugRegs ifx_i2cv2_debug_regs;
