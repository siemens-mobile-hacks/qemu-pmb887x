#pragma once

#include "qemu/debug-regs.h"
#include "hw/ifx/mod-regs.h"

// SSC [MOD_NUM=0045, MOD_REV=25, MOD_32BIT=00]
// SSC [MOD_NUM=0045, MOD_REV=31, MOD_32BIT=00]
// SSC, an SPI controller (see SSC0 in lantiq)
#define SSC_IO_SIZE             0x00100000
/* Clock Control Register */
#define SSC_CLC                 0x00

/* Port Input Select Register */
#define SSC_PISEL               0x04
#define SSC_PISEL_MRIS          (1 << 0)         // Master Mode Receive Input Select
#define SSC_PISEL_MRIS_SHIFT    0
#define SSC_PISEL_SRIS          (1 << 1)         // Slave Mode Receive Input Select
#define SSC_PISEL_SRIS_SHIFT    1
#define SSC_PISEL_SCIS          (1 << 2)         // Slave Mode Clock Input Select
#define SSC_PISEL_SCIS_SHIFT    2
#define SSC_PISEL_SLSIS         (0x7 << 3)       // Slave Mode Slave Select Input Selection
#define SSC_PISEL_SLSIS_SHIFT   3
#define SSC_PISEL_STIP          (1 << 8)         // Slave Transmit Idle State Polarity
#define SSC_PISEL_STIP_SHIFT    8

/* Module Identifier Register */
#define SSC_ID                  0x08

/* Control Register */
#define SSC_CON                 0x10
#define SSC_CON_BC              (0xF << 0)       // Bit Count Status
#define SSC_CON_BC_SHIFT        0
#define SSC_CON_BM              (0xF << 0)       // Data Width Selection
#define SSC_CON_BM_SHIFT        0
#define SSC_CON_BM_1            0x0
#define SSC_CON_BM_2            0x1
#define SSC_CON_BM_3            0x2
#define SSC_CON_BM_4            0x3
#define SSC_CON_BM_5            0x4
#define SSC_CON_BM_6            0x5
#define SSC_CON_BM_7            0x6
#define SSC_CON_BM_8            0x7
#define SSC_CON_BM_9            0x8
#define SSC_CON_BM_10           0x9
#define SSC_CON_BM_11           0xA
#define SSC_CON_BM_12           0xB
#define SSC_CON_BM_13           0xC
#define SSC_CON_BM_14           0xD
#define SSC_CON_BM_15           0xE
#define SSC_CON_BM_16           0xF
#define SSC_CON_HB              (1 << 4)         // Heading Bit Control
#define SSC_CON_HB_SHIFT        4
#define SSC_CON_HB_LSB          0x0
#define SSC_CON_HB_MSB          0x10
#define SSC_CON_PH              (1 << 5)         // Clock Phase Control (CPHA)
#define SSC_CON_PH_SHIFT        5
#define SSC_CON_PH_0            0x0
#define SSC_CON_PH_1            0x20
#define SSC_CON_PO              (1 << 6)         // Clock Polarity Control (CPOL)
#define SSC_CON_PO_SHIFT        6
#define SSC_CON_PO_0            0x0
#define SSC_CON_PO_1            0x40
#define SSC_CON_LB              (1 << 7)         // Loop-Back Control
#define SSC_CON_LB_SHIFT        7
#define SSC_CON_TE              (1 << 8)         // Transmit Error Flag
#define SSC_CON_TE_SHIFT        8
#define SSC_CON_TEN             (1 << 8)         // Transmit Error Enable
#define SSC_CON_TEN_SHIFT       8
#define SSC_CON_RE              (1 << 9)         // Receive Error Flag
#define SSC_CON_RE_SHIFT        9
#define SSC_CON_REN             (1 << 9)         // Receive Error Enable
#define SSC_CON_REN_SHIFT       9
#define SSC_CON_PE              (1 << 10)        // Phase Error Flag
#define SSC_CON_PE_SHIFT        10
#define SSC_CON_PEN             (1 << 10)        // Phase Error Enable
#define SSC_CON_PEN_SHIFT       10
#define SSC_CON_BE              (1 << 11)        // Baud Rate Error Flag
#define SSC_CON_BE_SHIFT        11
#define SSC_CON_BEN             (1 << 11)        // Baud Rate Error Enable
#define SSC_CON_BEN_SHIFT       11
#define SSC_CON_AREN            (1 << 12)        // Automatic Reset Enable
#define SSC_CON_AREN_SHIFT      12
#define SSC_CON_BSY             (1 << 12)        // Busy Flag
#define SSC_CON_BSY_SHIFT       12
#define SSC_CON_LOCK            (1 << 13)        // Lock bit for the 8 MSB bits of the Transmist data register
#define SSC_CON_LOCK_SHIFT      13
#define SSC_CON_MS              (1 << 14)        // Master Select
#define SSC_CON_MS_SHIFT        14
#define SSC_CON_MS_SLAVE        0x0
#define SSC_CON_MS_MASTER       0x4000
#define SSC_CON_EN              (1 << 15)        // Enable Bit
#define SSC_CON_EN_SHIFT        15

/* Baud Rate Timer Reload Register */
#define SSC_BR                  0x14
#define SSC_BR_BR_VALUE         (0xFFFF << 0)    // Baud Rate Timer/Reload Register Value
#define SSC_BR_BR_VALUE_SHIFT   0

/* Transmit Buffer Register */
#define SSC_TB                  0x20
#define SSC_TB_TB_VALUE         (0xFFFF << 0)    // Transmit Data Register Value
#define SSC_TB_TB_VALUE_SHIFT   0

/* Receive Buffer Register */
#define SSC_RB                  0x24
#define SSC_RB_RB_VALUE         (0xFFFF << 0)    // Receive Data Register Value
#define SSC_RB_RB_VALUE_SHIFT   0

/* Receive FIFO Control Register */
#define SSC_RXFCON              0x30
#define SSC_RXFCON_RXFEN        (1 << 0)         // Receive FIFO Enable
#define SSC_RXFCON_RXFEN_SHIFT  0
#define SSC_RXFCON_RXFLU        (1 << 1)         // Receive FIFO Flush
#define SSC_RXFCON_RXFLU_SHIFT  1
#define SSC_RXFCON_RXTMEN       (1 << 2)         // Receive FIFO Transparent Mode Enable
#define SSC_RXFCON_RXTMEN_SHIFT 2
#define SSC_RXFCON_RXFITL       (0x3F << 8)      // Receive FIFO Interrupt Trigger Level
#define SSC_RXFCON_RXFITL_SHIFT 8

#define SSC_TXFCON              0x34
#define SSC_TXFCON_TXFEN        (1 << 0)         // Receive FIFO Enable
#define SSC_TXFCON_TXFEN_SHIFT  0
#define SSC_TXFCON_TXFLU        (1 << 1)         // Receive FIFO Flush
#define SSC_TXFCON_TXFLU_SHIFT  1
#define SSC_TXFCON_TXTMEN       (1 << 2)         // Receive FIFO Transparent Mode Enable
#define SSC_TXFCON_TXTMEN_SHIFT 2
#define SSC_TXFCON_TXFITL       (0x3F << 8)      // Receive FIFO Interrupt Trigger Level
#define SSC_TXFCON_TXFITL_SHIFT 8

#define SSC_FSTAT               0x38
#define SSC_FSTAT_RXFFL         (0x3F << 0)      // Receive FIFO Filling Level
#define SSC_FSTAT_RXFFL_SHIFT   0
#define SSC_FSTAT_TXFFL         (0x3F << 8)      // Transmit FIFO Filling Level
#define SSC_FSTAT_TXFFL_SHIFT   8

/* Write Hardware-Modified Control Register */
#define SSC_WHBCON              0x40
#define SSC_WHBCON_CLRTE        (1 << 8)         // Clear Transmit Error Flag
#define SSC_WHBCON_CLRTE_SHIFT  8
#define SSC_WHBCON_CLRRE        (1 << 9)         // Clear Receive Error Flag
#define SSC_WHBCON_CLRRE_SHIFT  9
#define SSC_WHBCON_CLRPE        (1 << 10)        // Clear Phase Error Flag
#define SSC_WHBCON_CLRPE_SHIFT  10
#define SSC_WHBCON_CLRBE        (1 << 11)        // Clear Baud Rate Error Flag
#define SSC_WHBCON_CLRBE_SHIFT  11
#define SSC_WHBCON_SETTE        (1 << 12)        // Set Transmit Error Flag
#define SSC_WHBCON_SETTE_SHIFT  12
#define SSC_WHBCON_SETRE        (1 << 13)        // Set Receive Error Flag
#define SSC_WHBCON_SETRE_SHIFT  13
#define SSC_WHBCON_SETPE        (1 << 14)        // Set Phase Error Flag
#define SSC_WHBCON_SETPE_SHIFT  14
#define SSC_WHBCON_SETBE        (1 << 15)        // Set Baud Rate Error Flag
#define SSC_WHBCON_SETBE_SHIFT  15

#define SSC_UNK1                0x44

#define SSC_IMSC                0x48
#define SSC_IMSC_TX             (1 << 0)         // Transmit interrupt mask
#define SSC_IMSC_TX_SHIFT       0
#define SSC_IMSC_RX             (1 << 1)         // Receive interrupt mask
#define SSC_IMSC_RX_SHIFT       1
#define SSC_IMSC_ERR            (1 << 2)         // Error interrupt mask
#define SSC_IMSC_ERR_SHIFT      2

#define SSC_RIS                 0x4C
#define SSC_RIS_TX              (1 << 0)         // Transmit interrupt raw status
#define SSC_RIS_TX_SHIFT        0
#define SSC_RIS_RX              (1 << 1)         // Receive interrupt raw status
#define SSC_RIS_RX_SHIFT        1
#define SSC_RIS_ERR             (1 << 2)         // Error interrupt raw status
#define SSC_RIS_ERR_SHIFT       2

#define SSC_MIS                 0x50
#define SSC_MIS_TX              (1 << 0)         // Transmit interrupt status
#define SSC_MIS_TX_SHIFT        0
#define SSC_MIS_RX              (1 << 1)         // Receive interrupt status
#define SSC_MIS_RX_SHIFT        1
#define SSC_MIS_ERR             (1 << 2)         // Error interrupt status
#define SSC_MIS_ERR_SHIFT       2

#define SSC_ICR                 0x54
#define SSC_ICR_TX              (1 << 0)         // Transmit interrupt mask
#define SSC_ICR_TX_SHIFT        0
#define SSC_ICR_RX              (1 << 1)         // Receive interrupt mask
#define SSC_ICR_RX_SHIFT        1
#define SSC_ICR_ERR             (1 << 2)         // Error interrupt mask
#define SSC_ICR_ERR_SHIFT       2

#define SSC_ISR                 0x58
#define SSC_ISR_TX              (1 << 0)         // Transmit interrupt set
#define SSC_ISR_TX_SHIFT        0
#define SSC_ISR_RX              (1 << 1)         // Receive interrupt set
#define SSC_ISR_RX_SHIFT        1
#define SSC_ISR_ERR             (1 << 2)         // Error interrupt set
#define SSC_ISR_ERR_SHIFT       2

#define SSC_DMAE                0x5C
#define SSC_DMAE_TX             (1 << 0)         // Transmit interrupt mask
#define SSC_DMAE_TX_SHIFT       0
#define SSC_DMAE_RX             (1 << 1)         // Receive interrupt mask
#define SSC_DMAE_RX_SHIFT       1

#define SSC_UNK2                0x60

extern const DebugRegs ifx_ssc_debug_regs;
