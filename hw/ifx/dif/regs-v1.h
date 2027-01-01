#pragma once

#include "qemu/debug-regs.h"
#include "hw/ifx/mod-regs.h"

// DIFv1 [MOD_NUM=F043, MOD_REV=00, MOD_32BIT=C0]
// Display Interface (see SSC module)
#define DIFv1_IO_SIZE                   0x00100000
/* Clock Control Register */
#define DIFv1_CLC                       0x00

/* Port Input Select Register */
#define DIFv1_PISEL                     0x04
#define DIFv1_PISEL_MRIS                (1 << 0)         // Master Mode Receive Input Select
#define DIFv1_PISEL_MRIS_SHIFT          0
#define DIFv1_PISEL_SRIS                (1 << 1)         // Slave Mode Receive Input Select
#define DIFv1_PISEL_SRIS_SHIFT          1
#define DIFv1_PISEL_SCIS                (1 << 2)         // Slave Mode Clock Input Select
#define DIFv1_PISEL_SCIS_SHIFT          2
#define DIFv1_PISEL_SLSIS               (0x7 << 3)       // Slave Mode Slave Select Input Selection
#define DIFv1_PISEL_SLSIS_SHIFT         3
#define DIFv1_PISEL_STIP                (1 << 8)         // Slave Transmit Idle State Polarity
#define DIFv1_PISEL_STIP_SHIFT          8

/* Module Identifier Register */
#define DIFv1_ID                        0x08

/* Control Register */
#define DIFv1_CON                       0x10
#define DIFv1_CON_HB                    (1 << 4)         // Heading Bit Control
#define DIFv1_CON_HB_SHIFT              4
#define DIFv1_CON_HB_LSB                0x0
#define DIFv1_CON_HB_MSB                0x10
#define DIFv1_CON_PH                    (1 << 5)         // Clock Phase Control (CPHA)
#define DIFv1_CON_PH_SHIFT              5
#define DIFv1_CON_PH_0                  0x0
#define DIFv1_CON_PH_1                  0x20
#define DIFv1_CON_PO                    (1 << 6)         // Clock Polarity Control (CPOL)
#define DIFv1_CON_PO_SHIFT              6
#define DIFv1_CON_PO_0                  0x0
#define DIFv1_CON_PO_1                  0x40
#define DIFv1_CON_LB                    (1 << 7)         // Loop-Back Control
#define DIFv1_CON_LB_SHIFT              7
#define DIFv1_CON_TE                    (1 << 8)         // Transmit Error Flag
#define DIFv1_CON_TE_SHIFT              8
#define DIFv1_CON_TEN                   (1 << 8)         // Transmit Error Enable
#define DIFv1_CON_TEN_SHIFT             8
#define DIFv1_CON_RE                    (1 << 9)         // Receive Error Flag
#define DIFv1_CON_RE_SHIFT              9
#define DIFv1_CON_REN                   (1 << 9)         // Receive Error Enable
#define DIFv1_CON_REN_SHIFT             9
#define DIFv1_CON_PE                    (1 << 10)        // Phase Error Flag
#define DIFv1_CON_PE_SHIFT              10
#define DIFv1_CON_PEN                   (1 << 10)        // Phase Error Enable
#define DIFv1_CON_PEN_SHIFT             10
#define DIFv1_CON_BE                    (1 << 11)        // Baud Rate Error Flag
#define DIFv1_CON_BE_SHIFT              11
#define DIFv1_CON_BEN                   (1 << 11)        // Baud Rate Error Enable
#define DIFv1_CON_BEN_SHIFT             11
#define DIFv1_CON_AREN                  (1 << 12)        // Automatic Reset Enable
#define DIFv1_CON_AREN_SHIFT            12
#define DIFv1_CON_BSY                   (1 << 12)        // Busy Flag
#define DIFv1_CON_BSY_SHIFT             12
#define DIFv1_CON_LOCK                  (1 << 13)        // Lock bit for the 8 MSB bits of the Transmist data register
#define DIFv1_CON_LOCK_SHIFT            13
#define DIFv1_CON_MS                    (1 << 14)        // Master Select
#define DIFv1_CON_MS_SHIFT              14
#define DIFv1_CON_MS_SLAVE              0x0
#define DIFv1_CON_MS_MASTER             0x4000
#define DIFv1_CON_EN                    (1 << 15)        // Enable Bit
#define DIFv1_CON_EN_SHIFT              15
#define DIFv1_CON_BC                    (0xF << 16)      // Bit Count Status
#define DIFv1_CON_BC_SHIFT              16
#define DIFv1_CON_BM                    (0xF << 16)      // Data Width Selection
#define DIFv1_CON_BM_SHIFT              16
#define DIFv1_CON_BM_1                  0x0
#define DIFv1_CON_BM_2                  0x10000
#define DIFv1_CON_BM_3                  0x20000
#define DIFv1_CON_BM_4                  0x30000
#define DIFv1_CON_BM_5                  0x40000
#define DIFv1_CON_BM_6                  0x50000
#define DIFv1_CON_BM_7                  0x60000
#define DIFv1_CON_BM_8                  0x70000
#define DIFv1_CON_BM_9                  0x80000
#define DIFv1_CON_BM_10                 0x90000
#define DIFv1_CON_BM_11                 0xA0000
#define DIFv1_CON_BM_12                 0xB0000
#define DIFv1_CON_BM_13                 0xC0000
#define DIFv1_CON_BM_14                 0xD0000
#define DIFv1_CON_BM_15                 0xE0000
#define DIFv1_CON_BM_16                 0xF0000

/* Baud Rate Timer Reload Register */
#define DIFv1_BR                        0x14
#define DIFv1_BR_BR_VALUE               (0xFFFF << 0)    // Baud Rate Timer/Reload Register Value
#define DIFv1_BR_BR_VALUE_SHIFT         0

/* Transmit Buffer Register */
#define DIFv1_TB                        0x20
#define DIFv1_TB_TB_VALUE               (0xFFFF << 0)    // Transmit Data Register Value
#define DIFv1_TB_TB_VALUE_SHIFT         0

/* Receive Buffer Register */
#define DIFv1_RB                        0x24
#define DIFv1_RB_RB_VALUE               (0xFFFF << 0)    // Receive Data Register Value
#define DIFv1_RB_RB_VALUE_SHIFT         0

/* Receive FIFO Control Register */
#define DIFv1_RXFCON                    0x30
#define DIFv1_RXFCON_RXFEN              (1 << 0)         // Receive FIFO Enable
#define DIFv1_RXFCON_RXFEN_SHIFT        0
#define DIFv1_RXFCON_RXFLU              (1 << 1)         // Receive FIFO Flush
#define DIFv1_RXFCON_RXFLU_SHIFT        1
#define DIFv1_RXFCON_RXTMEN             (1 << 2)         // Receive FIFO Transparent Mode Enable
#define DIFv1_RXFCON_RXTMEN_SHIFT       2
#define DIFv1_RXFCON_RXFITL             (0x3F << 8)      // Receive FIFO Interrupt Trigger Level
#define DIFv1_RXFCON_RXFITL_SHIFT       8

/* Transmit FIFO Control Register */
#define DIFv1_TXFCON                    0x34
#define DIFv1_TXFCON_TXFEN              (1 << 0)         // Transmit FIFO Enable
#define DIFv1_TXFCON_TXFEN_SHIFT        0
#define DIFv1_TXFCON_TXFLU              (1 << 1)         // Transmit FIFO Flush
#define DIFv1_TXFCON_TXFLU_SHIFT        1
#define DIFv1_TXFCON_TXTMEN             (1 << 2)         // Transmit FIFO Transparent Mode Enable
#define DIFv1_TXFCON_TXTMEN_SHIFT       2
#define DIFv1_TXFCON_TXFITL             (0x3F << 8)      // Transmit FIFO Interrupt Trigger Level
#define DIFv1_TXFCON_TXFITL_SHIFT       8

#define DIFv1_FSTAT                     0x38
#define DIFv1_FSTAT_RXFFL               (0x3F << 0)      // Receive FIFO Filling Level
#define DIFv1_FSTAT_RXFFL_SHIFT         0
#define DIFv1_FSTAT_TXFFL               (0x3F << 8)      // Transmit FIFO Filling Level
#define DIFv1_FSTAT_TXFFL_SHIFT         8

/* Write Hardware-Modified Control Register */
#define DIFv1_WHBCON                    0x40
#define DIFv1_WHBCON_CLRTE              (1 << 8)         // Clear Transmit Error Flag
#define DIFv1_WHBCON_CLRTE_SHIFT        8
#define DIFv1_WHBCON_CLRRE              (1 << 9)         // Clear Receive Error Flag
#define DIFv1_WHBCON_CLRRE_SHIFT        9
#define DIFv1_WHBCON_CLRPE              (1 << 10)        // Clear Phase Error Flag
#define DIFv1_WHBCON_CLRPE_SHIFT        10
#define DIFv1_WHBCON_CLRBE              (1 << 11)        // Clear Baud Rate Error Flag
#define DIFv1_WHBCON_CLRBE_SHIFT        11
#define DIFv1_WHBCON_SETTE              (1 << 12)        // Set Transmit Error Flag
#define DIFv1_WHBCON_SETTE_SHIFT        12
#define DIFv1_WHBCON_SETRE              (1 << 13)        // Set Receive Error Flag
#define DIFv1_WHBCON_SETRE_SHIFT        13
#define DIFv1_WHBCON_SETPE              (1 << 14)        // Set Phase Error Flag
#define DIFv1_WHBCON_SETPE_SHIFT        14
#define DIFv1_WHBCON_SETBE              (1 << 15)        // Set Baud Rate Error Flag
#define DIFv1_WHBCON_SETBE_SHIFT        15

#define DIFv1_UNK1                      0x44

#define DIFv1_IMSC                      0x48
#define DIFv1_IMSC_TX                   (1 << 0)         // Transmit interrupt mask
#define DIFv1_IMSC_TX_SHIFT             0
#define DIFv1_IMSC_RX                   (1 << 1)         // Receive interrupt mask
#define DIFv1_IMSC_RX_SHIFT             1
#define DIFv1_IMSC_ERR                  (1 << 2)         // Error interrupt mask
#define DIFv1_IMSC_ERR_SHIFT            2

#define DIFv1_RIS                       0x4C
#define DIFv1_RIS_TX                    (1 << 0)         // Transmit interrupt raw status
#define DIFv1_RIS_TX_SHIFT              0
#define DIFv1_RIS_RX                    (1 << 1)         // Receive interrupt raw status
#define DIFv1_RIS_RX_SHIFT              1
#define DIFv1_RIS_ERR                   (1 << 2)         // Error interrupt raw status
#define DIFv1_RIS_ERR_SHIFT             2

#define DIFv1_MIS                       0x50
#define DIFv1_MIS_TX                    (1 << 0)         // Transmit interrupt status
#define DIFv1_MIS_TX_SHIFT              0
#define DIFv1_MIS_RX                    (1 << 1)         // Receive interrupt status
#define DIFv1_MIS_RX_SHIFT              1
#define DIFv1_MIS_ERR                   (1 << 2)         // Error interrupt status
#define DIFv1_MIS_ERR_SHIFT             2

#define DIFv1_ICR                       0x54
#define DIFv1_ICR_TX                    (1 << 0)         // Transmit interrupt mask
#define DIFv1_ICR_TX_SHIFT              0
#define DIFv1_ICR_RX                    (1 << 1)         // Receive interrupt mask
#define DIFv1_ICR_RX_SHIFT              1
#define DIFv1_ICR_ERR                   (1 << 2)         // Error interrupt mask
#define DIFv1_ICR_ERR_SHIFT             2

#define DIFv1_ISR                       0x58
#define DIFv1_ISR_TX                    (1 << 0)         // Transmit interrupt set
#define DIFv1_ISR_TX_SHIFT              0
#define DIFv1_ISR_RX                    (1 << 1)         // Receive interrupt set
#define DIFv1_ISR_RX_SHIFT              1
#define DIFv1_ISR_ERR                   (1 << 2)         // Error interrupt set
#define DIFv1_ISR_ERR_SHIFT             2

#define DIFv1_DMAE                      0x5C
#define DIFv1_DMAE_TX                   (1 << 0)         // Transmit interrupt mask
#define DIFv1_DMAE_TX_SHIFT             0
#define DIFv1_DMAE_RX                   (1 << 1)         // Receive interrupt mask
#define DIFv1_DMAE_RX_SHIFT             1

#define DIFv1_UNK2                      0x60

/* Unknown LCD Register (0x64) */
#define DIFv1_LCD_UNK64                 0x64
#define DIFv1_LCD_UNK64_VALUE0          (0x1F << 0)
#define DIFv1_LCD_UNK64_VALUE0_SHIFT    0
#define DIFv1_LCD_UNK64_VALUE1          (0x1F << 8)
#define DIFv1_LCD_UNK64_VALUE1_SHIFT    8
#define DIFv1_LCD_UNK64_VALUE2          (0x1F << 16)
#define DIFv1_LCD_UNK64_VALUE2_SHIFT    16

/* Unknown LCD Register (0x68) */
#define DIFv1_LCD_UNK68                 0x68
#define DIFv1_LCD_UNK68_VALUE0          (0x1F << 0)
#define DIFv1_LCD_UNK68_VALUE0_SHIFT    0
#define DIFv1_LCD_UNK68_VALUE1          (0x1F << 8)
#define DIFv1_LCD_UNK68_VALUE1_SHIFT    8
#define DIFv1_LCD_UNK68_VALUE2          (0x1F << 16)
#define DIFv1_LCD_UNK68_VALUE2_SHIFT    16
#define DIFv1_LCD_UNK68_VALUE3          (0x1F << 24)
#define DIFv1_LCD_UNK68_VALUE3_SHIFT    24

/* Pixel-Bit Conversion Register */
#define DIFv1_PBCCON                    0x70
#define DIFv1_PBCCON_PBBCONV_MODE       (1 << 0)
#define DIFv1_PBCCON_PBBCONV_MODE_SHIFT 0
#define DIFv1_PBCCON_UNK8               (1 << 8)         // Enabled by firmware when UNK9 contains a mode from 0 to 3
#define DIFv1_PBCCON_UNK8_SHIFT         8
#define DIFv1_PBCCON_UNK9               (0x3 << 9)       // Firmware mode field; mode 4 is represented by clearing UNK8 and UNK9
#define DIFv1_PBCCON_UNK9_SHIFT         9

/* Bit Multiplex Configuration Register 0 */
#define DIFv1_BMREG0                    0x74
#define DIFv1_BMREG0_MUX0               (0x1F << 0)
#define DIFv1_BMREG0_MUX0_SHIFT         0
#define DIFv1_BMREG0_MUX1               (0x1F << 5)
#define DIFv1_BMREG0_MUX1_SHIFT         5
#define DIFv1_BMREG0_MUX2               (0x1F << 10)
#define DIFv1_BMREG0_MUX2_SHIFT         10
#define DIFv1_BMREG0_MUX3               (0x1F << 16)
#define DIFv1_BMREG0_MUX3_SHIFT         16
#define DIFv1_BMREG0_MUX4               (0x1F << 21)
#define DIFv1_BMREG0_MUX4_SHIFT         21
#define DIFv1_BMREG0_MUX5               (0x1F << 26)
#define DIFv1_BMREG0_MUX5_SHIFT         26

/* Bit Multiplex Configuration Register 1 */
#define DIFv1_BMREG1                    0x78
#define DIFv1_BMREG1_MUX6               (0x1F << 0)
#define DIFv1_BMREG1_MUX6_SHIFT         0
#define DIFv1_BMREG1_MUX7               (0x1F << 5)
#define DIFv1_BMREG1_MUX7_SHIFT         5
#define DIFv1_BMREG1_MUX8               (0x1F << 10)
#define DIFv1_BMREG1_MUX8_SHIFT         10
#define DIFv1_BMREG1_MUX9               (0x1F << 16)
#define DIFv1_BMREG1_MUX9_SHIFT         16
#define DIFv1_BMREG1_MUX10              (0x1F << 21)
#define DIFv1_BMREG1_MUX10_SHIFT        21
#define DIFv1_BMREG1_MUX11              (0x1F << 26)
#define DIFv1_BMREG1_MUX11_SHIFT        26

/* Bit Multiplex Configuration Register 2 */
#define DIFv1_BMREG2                    0x7C
#define DIFv1_BMREG2_MUX12              (0x1F << 0)
#define DIFv1_BMREG2_MUX12_SHIFT        0
#define DIFv1_BMREG2_MUX13              (0x1F << 5)
#define DIFv1_BMREG2_MUX13_SHIFT        5
#define DIFv1_BMREG2_MUX14              (0x1F << 10)
#define DIFv1_BMREG2_MUX14_SHIFT        10
#define DIFv1_BMREG2_MUX15              (0x1F << 16)
#define DIFv1_BMREG2_MUX15_SHIFT        16
#define DIFv1_BMREG2_MUX16              (0x1F << 21)
#define DIFv1_BMREG2_MUX16_SHIFT        21
#define DIFv1_BMREG2_MUX17              (0x1F << 26)
#define DIFv1_BMREG2_MUX17_SHIFT        26

/* Bit Multiplex Configuration Register 3 */
#define DIFv1_BMREG3                    0x80
#define DIFv1_BMREG3_MUX18              (0x1F << 0)
#define DIFv1_BMREG3_MUX18_SHIFT        0
#define DIFv1_BMREG3_MUX19              (0x1F << 5)
#define DIFv1_BMREG3_MUX19_SHIFT        5
#define DIFv1_BMREG3_MUX20              (0x1F << 10)
#define DIFv1_BMREG3_MUX20_SHIFT        10
#define DIFv1_BMREG3_MUX21              (0x1F << 16)
#define DIFv1_BMREG3_MUX21_SHIFT        16
#define DIFv1_BMREG3_MUX22              (0x1F << 21)
#define DIFv1_BMREG3_MUX22_SHIFT        21
#define DIFv1_BMREG3_MUX23              (0x1F << 26)
#define DIFv1_BMREG3_MUX23_SHIFT        26

/* Bit Multiplex Configuration Register 4 */
#define DIFv1_BMREG4                    0x84
#define DIFv1_BMREG4_MUX24              (0x1F << 0)
#define DIFv1_BMREG4_MUX24_SHIFT        0
#define DIFv1_BMREG4_MUX25              (0x1F << 5)
#define DIFv1_BMREG4_MUX25_SHIFT        5
#define DIFv1_BMREG4_MUX26              (0x1F << 10)
#define DIFv1_BMREG4_MUX26_SHIFT        10
#define DIFv1_BMREG4_MUX27              (0x1F << 16)
#define DIFv1_BMREG4_MUX27_SHIFT        16
#define DIFv1_BMREG4_MUX28              (0x1F << 21)
#define DIFv1_BMREG4_MUX28_SHIFT        21
#define DIFv1_BMREG4_MUX29              (0x1F << 26)
#define DIFv1_BMREG4_MUX29_SHIFT        26

/* Bit Multiplex Configuration Register 5 */
#define DIFv1_BMREG5                    0x88
#define DIFv1_BMREG5_MUX30              (0x1F << 0)
#define DIFv1_BMREG5_MUX30_SHIFT        0
#define DIFv1_BMREG5_MUX31              (0x1F << 5)
#define DIFv1_BMREG5_MUX31_SHIFT        5

/* Bit Clamp Value Register */
#define DIFv1_BCREG                     0x8C
#define DIFv1_BCREG_B0                  (1 << 0)
#define DIFv1_BCREG_B0_SHIFT            0
#define DIFv1_BCREG_B1                  (1 << 1)
#define DIFv1_BCREG_B1_SHIFT            1
#define DIFv1_BCREG_B2                  (1 << 2)
#define DIFv1_BCREG_B2_SHIFT            2
#define DIFv1_BCREG_B3                  (1 << 3)
#define DIFv1_BCREG_B3_SHIFT            3
#define DIFv1_BCREG_B4                  (1 << 4)
#define DIFv1_BCREG_B4_SHIFT            4
#define DIFv1_BCREG_B5                  (1 << 5)
#define DIFv1_BCREG_B5_SHIFT            5
#define DIFv1_BCREG_B6                  (1 << 6)
#define DIFv1_BCREG_B6_SHIFT            6
#define DIFv1_BCREG_B7                  (1 << 7)
#define DIFv1_BCREG_B7_SHIFT            7
#define DIFv1_BCREG_B8                  (1 << 8)
#define DIFv1_BCREG_B8_SHIFT            8
#define DIFv1_BCREG_B9                  (1 << 9)
#define DIFv1_BCREG_B9_SHIFT            9
#define DIFv1_BCREG_B10                 (1 << 10)
#define DIFv1_BCREG_B10_SHIFT           10
#define DIFv1_BCREG_B11                 (1 << 11)
#define DIFv1_BCREG_B11_SHIFT           11
#define DIFv1_BCREG_B12                 (1 << 12)
#define DIFv1_BCREG_B12_SHIFT           12
#define DIFv1_BCREG_B13                 (1 << 13)
#define DIFv1_BCREG_B13_SHIFT           13
#define DIFv1_BCREG_B14                 (1 << 14)
#define DIFv1_BCREG_B14_SHIFT           14
#define DIFv1_BCREG_B15                 (1 << 15)
#define DIFv1_BCREG_B15_SHIFT           15
#define DIFv1_BCREG_B16                 (1 << 16)
#define DIFv1_BCREG_B16_SHIFT           16
#define DIFv1_BCREG_B17                 (1 << 17)
#define DIFv1_BCREG_B17_SHIFT           17
#define DIFv1_BCREG_B18                 (1 << 18)
#define DIFv1_BCREG_B18_SHIFT           18
#define DIFv1_BCREG_B19                 (1 << 19)
#define DIFv1_BCREG_B19_SHIFT           19
#define DIFv1_BCREG_B20                 (1 << 20)
#define DIFv1_BCREG_B20_SHIFT           20
#define DIFv1_BCREG_B21                 (1 << 21)
#define DIFv1_BCREG_B21_SHIFT           21
#define DIFv1_BCREG_B22                 (1 << 22)
#define DIFv1_BCREG_B22_SHIFT           22
#define DIFv1_BCREG_B23                 (1 << 23)
#define DIFv1_BCREG_B23_SHIFT           23
#define DIFv1_BCREG_B24                 (1 << 24)
#define DIFv1_BCREG_B24_SHIFT           24
#define DIFv1_BCREG_B25                 (1 << 25)
#define DIFv1_BCREG_B25_SHIFT           25
#define DIFv1_BCREG_B26                 (1 << 26)
#define DIFv1_BCREG_B26_SHIFT           26
#define DIFv1_BCREG_B27                 (1 << 27)
#define DIFv1_BCREG_B27_SHIFT           27
#define DIFv1_BCREG_B28                 (1 << 28)
#define DIFv1_BCREG_B28_SHIFT           28
#define DIFv1_BCREG_B29                 (1 << 29)
#define DIFv1_BCREG_B29_SHIFT           29
#define DIFv1_BCREG_B30                 (1 << 30)
#define DIFv1_BCREG_B30_SHIFT           30
#define DIFv1_BCREG_B31                 (1U << 31)
#define DIFv1_BCREG_B31_SHIFT           31

/* Bit Control Register 0 */
#define DIFv1_BCSEL0                    0x90
#define DIFv1_BCSEL0_B0                 (0x3 << 0)
#define DIFv1_BCSEL0_B0_SHIFT           0
#define DIFv1_BCSEL0_B1                 (0x3 << 2)
#define DIFv1_BCSEL0_B1_SHIFT           2
#define DIFv1_BCSEL0_B2                 (0x3 << 4)
#define DIFv1_BCSEL0_B2_SHIFT           4
#define DIFv1_BCSEL0_B3                 (0x3 << 6)
#define DIFv1_BCSEL0_B3_SHIFT           6
#define DIFv1_BCSEL0_B4                 (0x3 << 8)
#define DIFv1_BCSEL0_B4_SHIFT           8
#define DIFv1_BCSEL0_B5                 (0x3 << 10)
#define DIFv1_BCSEL0_B5_SHIFT           10
#define DIFv1_BCSEL0_B6                 (0x3 << 12)
#define DIFv1_BCSEL0_B6_SHIFT           12
#define DIFv1_BCSEL0_B7                 (0x3 << 14)
#define DIFv1_BCSEL0_B7_SHIFT           14
#define DIFv1_BCSEL0_B8                 (0x3 << 16)
#define DIFv1_BCSEL0_B8_SHIFT           16
#define DIFv1_BCSEL0_B9                 (0x3 << 18)
#define DIFv1_BCSEL0_B9_SHIFT           18
#define DIFv1_BCSEL0_B10                (0x3 << 20)
#define DIFv1_BCSEL0_B10_SHIFT          20
#define DIFv1_BCSEL0_B11                (0x3 << 22)
#define DIFv1_BCSEL0_B11_SHIFT          22
#define DIFv1_BCSEL0_B12                (0x3 << 24)
#define DIFv1_BCSEL0_B12_SHIFT          24
#define DIFv1_BCSEL0_B13                (0x3 << 26)
#define DIFv1_BCSEL0_B13_SHIFT          26
#define DIFv1_BCSEL0_B14                (0x3 << 28)
#define DIFv1_BCSEL0_B14_SHIFT          28
#define DIFv1_BCSEL0_B15                (0x3U << 30)
#define DIFv1_BCSEL0_B15_SHIFT          30

/* Bit Control Register 1 */
#define DIFv1_BCSEL1                    0x94
#define DIFv1_BCSEL1_B16                (0x3 << 0)
#define DIFv1_BCSEL1_B16_SHIFT          0
#define DIFv1_BCSEL1_B17                (0x3 << 2)
#define DIFv1_BCSEL1_B17_SHIFT          2
#define DIFv1_BCSEL1_B18                (0x3 << 4)
#define DIFv1_BCSEL1_B18_SHIFT          4
#define DIFv1_BCSEL1_B19                (0x3 << 6)
#define DIFv1_BCSEL1_B19_SHIFT          6
#define DIFv1_BCSEL1_B20                (0x3 << 8)
#define DIFv1_BCSEL1_B20_SHIFT          8
#define DIFv1_BCSEL1_B21                (0x3 << 10)
#define DIFv1_BCSEL1_B21_SHIFT          10
#define DIFv1_BCSEL1_B22                (0x3 << 12)
#define DIFv1_BCSEL1_B22_SHIFT          12
#define DIFv1_BCSEL1_B23                (0x3 << 14)
#define DIFv1_BCSEL1_B23_SHIFT          14
#define DIFv1_BCSEL1_B24                (0x3 << 16)
#define DIFv1_BCSEL1_B24_SHIFT          16
#define DIFv1_BCSEL1_B25                (0x3 << 18)
#define DIFv1_BCSEL1_B25_SHIFT          18
#define DIFv1_BCSEL1_B26                (0x3 << 20)
#define DIFv1_BCSEL1_B26_SHIFT          20
#define DIFv1_BCSEL1_B27                (0x3 << 22)
#define DIFv1_BCSEL1_B27_SHIFT          22
#define DIFv1_BCSEL1_B28                (0x3 << 24)
#define DIFv1_BCSEL1_B28_SHIFT          24
#define DIFv1_BCSEL1_B29                (0x3 << 26)
#define DIFv1_BCSEL1_B29_SHIFT          26
#define DIFv1_BCSEL1_B30                (0x3 << 28)
#define DIFv1_BCSEL1_B30_SHIFT          28
#define DIFv1_BCSEL1_B31                (0x3U << 30)
#define DIFv1_BCSEL1_B31_SHIFT          30

/* Transfer Synchronization Configuration Register */
#define DIFv1_SYNC_CONFIG               0x98
#define DIFv1_SYNC_CONFIG_SYNCEN        (1 << 0)
#define DIFv1_SYNC_CONFIG_SYNCEN_SHIFT  0
#define DIFv1_SYNC_CONFIG_HDPOL         (1 << 1)
#define DIFv1_SYNC_CONFIG_HDPOL_SHIFT   1
#define DIFv1_SYNC_CONFIG_VDPOL         (1 << 2)
#define DIFv1_SYNC_CONFIG_VDPOL_SHIFT   2
#define DIFv1_SYNC_CONFIG_SYNCCD        (1 << 3)
#define DIFv1_SYNC_CONFIG_SYNCCD_SHIFT  3
#define DIFv1_SYNC_CONFIG_SYNCCS1       (1 << 4)
#define DIFv1_SYNC_CONFIG_SYNCCS1_SHIFT 4
#define DIFv1_SYNC_CONFIG_SYNCCS2       (1 << 5)
#define DIFv1_SYNC_CONFIG_SYNCCS2_SHIFT 5
#define DIFv1_SYNC_CONFIG_SYNCCS3       (1 << 6)
#define DIFv1_SYNC_CONFIG_SYNCCS3_SHIFT 6

/* Unknown LCD Control Register (0x9C) */
#define DIFv1_LCD_UNK9C                 0x9C
#define DIFv1_LCD_UNK9C_BIT0            (1 << 0)
#define DIFv1_LCD_UNK9C_BIT0_SHIFT      0
#define DIFv1_LCD_UNK9C_BIT1            (1 << 1)
#define DIFv1_LCD_UNK9C_BIT1_SHIFT      1
#define DIFv1_LCD_UNK9C_BIT2            (1 << 2)
#define DIFv1_LCD_UNK9C_BIT2_SHIFT      2

/* Transfer Synchronization Count Register */
#define DIFv1_SYNC_COUNT                0xA0
#define DIFv1_SYNC_COUNT_HDSTART        (0x3FF << 0)
#define DIFv1_SYNC_COUNT_HDSTART_SHIFT  0
#define DIFv1_SYNC_COUNT_NUMBYTES       (0xFFF << 10)
#define DIFv1_SYNC_COUNT_NUMBYTES_SHIFT 10
#define DIFv1_SYNC_COUNT_NUMROWS        (0x3FFU << 22)
#define DIFv1_SYNC_COUNT_NUMROWS_SHIFT  22

extern const DebugRegs ifx_difv1_debug_regs;
