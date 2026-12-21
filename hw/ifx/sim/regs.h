#pragma once

#include "qemu/debug-regs.h"
#include "hw/ifx/mod-regs.h"

// SIM [MOD_NUM=F000, MOD_REV=32, MOD_32BIT=C0]
// SIM Card Interface
#define SIM_IO_SIZE                 0x00100000
/* Clock Control Register */
#define SIM_CLC                     0x00

/* Module Identifier Register */
#define SIM_ID                      0x08

/* SIM Control Register */
#define SIM_CON                     0x20
#define SIM_CON_INCON               (1 << 0)         // Character convention (0: direct; 1: inverse)
#define SIM_CON_INCON_SHIFT         0
#define SIM_CON_SIMT0               (1 << 1)         // Protocol mode (0: character; 1: hardware T=0)
#define SIM_CON_SIMT0_SHIFT         1
#define SIM_CON_SIMIOL              (1 << 2)         // SIM I/O line enable
#define SIM_CON_SIMIOL_SHIFT        2
#define SIM_CON_SIMEN               (1 << 3)         // SIM interface enable
#define SIM_CON_SIMEN_SHIFT         3
#define SIM_CON_SIMVCC              (1 << 4)         // SIM supply voltage enable
#define SIM_CON_SIMVCC_SHIFT        4
#define SIM_CON_SIMRST              (1 << 5)         // SIM reset output level
#define SIM_CON_SIMRST_SHIFT        5
#define SIM_CON_ERROFF              (1 << 6)         // Disable error signalling
#define SIM_CON_ERROFF_SHIFT        6
#define SIM_CON_RPTOFF              (1 << 7)         // Disable character retransmission
#define SIM_CON_RPTOFF_SHIFT        7
#define SIM_CON_APDWN               (1 << 8)         // Automatic power-down enable
#define SIM_CON_APDWN_SHIFT         8
#define SIM_CON_SIMPDWN             (1 << 9)         // Force automatic power-down
#define SIM_CON_SIMPDWN_SHIFT       9
#define SIM_CON_SIMON               (1 << 10)        // SIM clock enable
#define SIM_CON_SIMON_SHIFT         10
#define SIM_CON_CLKSEL              (1 << 11)        // SIM clock selection
#define SIM_CON_CLKSEL_SHIFT        11
#define SIM_CON_CLKHIGH             (1 << 12)        // Clock-stop level selection
#define SIM_CON_CLKHIGH_SHIFT       12
#define SIM_CON_UARTON              (1 << 13)        // UART and protocol clock enable
#define SIM_CON_UARTON_SHIFT        13
#define SIM_CON_SMCSWACT            (1 << 14)        // Smart-card interface data switch
#define SIM_CON_SMCSWACT_SHIFT      14
#define SIM_CON_SIMT1               (1 << 15)        // Hardware T=1 / DMA transfer mode enable
#define SIM_CON_SIMT1_SHIFT         15

/* SIM Baud Rate Factor Register */
#define SIM_BRF                     0x24
#define SIM_BRF_BRF                 (0x7F << 0)      // Baud-rate factor F / (4D)
#define SIM_BRF_BRF_SHIFT           0

/* Status Register */
#define SIM_STAT                    0x28
#define SIM_STAT_UARTOK             (1 << 0)         // A byte was received or transmitted successfully
#define SIM_STAT_UARTOK_SHIFT       0
#define SIM_STAT_PARINT             (1 << 1)         // Parity error
#define SIM_STAT_PARINT_SHIFT       1
#define SIM_STAT_OVRRUN             (1 << 2)         // Transmit or receive overrun
#define SIM_STAT_OVRRUN_SHIFT       2
#define SIM_STAT_T0END              (1 << 3)         // Hardware T=0 instruction completed
#define SIM_STAT_T0END_SHIFT        3
#define SIM_STAT_SIMDET             (1 << 4)         // SIM presence input state
#define SIM_STAT_SIMDET_SHIFT       4
#define SIM_STAT_CHTIMEOUT          (1 << 5)         // Character timer expired
#define SIM_STAT_CHTIMEOUT_SHIFT    5
#define SIM_STAT_UNK6               (1 << 6)
#define SIM_STAT_UNK6_SHIFT         6
#define SIM_STAT_UNK7               (1 << 7)
#define SIM_STAT_UNK7_SHIFT         7
#define SIM_STAT_UNK8               (1 << 8)
#define SIM_STAT_UNK8_SHIFT         8

/* SIM Event Enable Register */
#define SIM_IRQEN                   0x2C
#define SIM_IRQEN_ENOKINT           (1 << 0)         // UARTOK event enable
#define SIM_IRQEN_ENOKINT_SHIFT     0
#define SIM_IRQEN_ENPAR             (1 << 1)         // PARINT event enable
#define SIM_IRQEN_ENPAR_SHIFT       1
#define SIM_IRQEN_ENOVR             (1 << 2)         // OVRRUN event enable
#define SIM_IRQEN_ENOVR_SHIFT       2
#define SIM_IRQEN_ENT0END           (1 << 3)         // T0END event enable
#define SIM_IRQEN_ENT0END_SHIFT     3
#define SIM_IRQEN_ENCHTIMER         (1 << 4)         // Character timer event enable
#define SIM_IRQEN_ENCHTIMER_SHIFT   4
#define SIM_IRQEN_ENBWTTIMER        (1 << 5)         // Block waiting timer event enable
#define SIM_IRQEN_ENBWTTIMER_SHIFT  5
#define SIM_IRQEN_UNK6              (1 << 6)
#define SIM_IRQEN_UNK6_SHIFT        6

/* Receive Spacing Register */
#define SIM_RXSPC                   0x30
#define SIM_RXSPC_RXSPC             (0xFF << 0)      // RX-to-TX spacing in 1/16 ETU
#define SIM_RXSPC_RXSPC_SHIFT       0

/* Transmit Spacing Register */
#define SIM_TXSPC                   0x34
#define SIM_TXSPC_TXSPC             (0xFF << 0)      // Extra TX-to-TX spacing in ETU
#define SIM_TXSPC_TXSPC_SHIFT       0

/* Character Timer Register */
#define SIM_CHTIMER                 0x38
#define SIM_CHTIMER_CHTIMER         (0xFFFFFF << 0)  // Character wait timeout in ETU
#define SIM_CHTIMER_CHTIMER_SHIFT   0

#define SIM_UNK3C                   0x3C
#define SIM_UNK3C_VALUE             (0x1F << 0)
#define SIM_UNK3C_VALUE_SHIFT       0

#define SIM_UNK40                   0x40
#define SIM_UNK40_VALUE             (0x7FF << 0)
#define SIM_UNK40_VALUE_SHIFT       0

/* Block Waiting Timer Register */
#define SIM_BWT                     0x44
#define SIM_BWT_BWT                 (0xFFFFFF << 0)  // Block wait timeout in ETU
#define SIM_BWT_BWT_SHIFT           0

/* Transmit Buffer Register */
#define SIM_TXB                     0x50
#define SIM_TXB_VALUE               (0xFF << 0)
#define SIM_TXB_VALUE_SHIFT         0

/* Receive Buffer Register */
#define SIM_RXB                     0x54
#define SIM_RXB_VALUE               (0xFF << 0)
#define SIM_RXB_VALUE_SHIFT         0

/* T=0 Instruction Class Register */
#define SIM_INS                     0x58
#define SIM_INS_INS                 (0xFF << 0)      // Instruction byte
#define SIM_INS_INS_SHIFT           0
#define SIM_INS_INSDIR              (1 << 8)         // Instruction direction (0: transmit; 1: receive)
#define SIM_INS_INSDIR_SHIFT        8

/* T=0 Parameter 3 Register */
#define SIM_P3                      0x5C
#define SIM_P3_P3                   (0xFF << 0)      // Number of bytes to transmit or receive
#define SIM_P3_P3_SHIFT             0

/* T=0 Status Word 1 Register */
#define SIM_SW1                     0x60
#define SIM_SW1_SW1                 (0xFF << 0)
#define SIM_SW1_SW1_SHIFT           0

/* T=0 Status Word 2 Register */
#define SIM_SW2                     0x64
#define SIM_SW2_SW2                 (0xFF << 0)
#define SIM_SW2_SW2_SHIFT           0

/* Interrupt Mask Control Register */
#define SIM_IMSC                    0x70
#define SIM_IMSC_ERR                (1 << 0)         // Status/error interrupt
#define SIM_IMSC_ERR_SHIFT          0
#define SIM_IMSC_IN                 (1 << 1)         // SIM presence interrupt
#define SIM_IMSC_IN_SHIFT           1
#define SIM_IMSC_OK                 (1 << 2)         // Successful character interrupt
#define SIM_IMSC_OK_SHIFT           2

/* Raw Interrupt Status Register */
#define SIM_RIS                     0x74
#define SIM_RIS_ERR                 (1 << 0)         // Status/error interrupt
#define SIM_RIS_ERR_SHIFT           0
#define SIM_RIS_IN                  (1 << 1)         // SIM presence interrupt
#define SIM_RIS_IN_SHIFT            1
#define SIM_RIS_OK                  (1 << 2)         // Successful character interrupt
#define SIM_RIS_OK_SHIFT            2

/* Masked Interrupt Status Register */
#define SIM_MIS                     0x78
#define SIM_MIS_ERR                 (1 << 0)         // Status/error interrupt
#define SIM_MIS_ERR_SHIFT           0
#define SIM_MIS_IN                  (1 << 1)         // SIM presence interrupt
#define SIM_MIS_IN_SHIFT            1
#define SIM_MIS_OK                  (1 << 2)         // Successful character interrupt
#define SIM_MIS_OK_SHIFT            2

/* Interrupt Clear Register */
#define SIM_ICR                     0x7C
#define SIM_ICR_ERR                 (1 << 0)         // Status/error interrupt
#define SIM_ICR_ERR_SHIFT           0
#define SIM_ICR_IN                  (1 << 1)         // SIM presence interrupt
#define SIM_ICR_IN_SHIFT            1
#define SIM_ICR_OK                  (1 << 2)         // Successful character interrupt
#define SIM_ICR_OK_SHIFT            2

/* Interrupt Set Register */
#define SIM_ISR                     0x80
#define SIM_ISR_ERR                 (1 << 0)         // Status/error interrupt
#define SIM_ISR_ERR_SHIFT           0
#define SIM_ISR_IN                  (1 << 1)         // SIM presence interrupt
#define SIM_ISR_IN_SHIFT            1
#define SIM_ISR_OK                  (1 << 2)         // Successful character interrupt
#define SIM_ISR_OK_SHIFT            2

/* DMA Enable Register */
#define SIM_DMAE                    0x84
#define SIM_DMAE_OK                 (1 << 0)         // Successful-character DMA request enable
#define SIM_DMAE_OK_SHIFT           0

extern const DebugRegs ifx_sim_debug_regs;
