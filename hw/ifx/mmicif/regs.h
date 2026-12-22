#pragma once

#include "qemu/debug-regs.h"
#include "hw/ifx/mod-regs.h"

// MMICIF [MOD_NUM=F053, MOD_REV=12, MOD_32BIT=C0]
// Multi Media Controller Interface
#define MMICIF_IO_SIZE              0x00100000
#define MMICIF_MMAP_BASE            0x2000000
#define MMICIF_MMAP_SIZE            0x1000000

/* Clock Control Register */
#define MMICIF_CLC                  0x00

/* Identification Register */
#define MMICIF_ID                   0x04

/* Interface Configuration Register */
#define MMICIF_CONFIG               0x08
#define MMICIF_CONFIG_MODE          (0x1F << 0)
#define MMICIF_CONFIG_MODE_SHIFT    0

#define MMICIF_CON1                 0x10

#define MMICIF_CON2                 0x14
#define MMICIF_CON2_MMAP_DIS        (0xF << 0)       // Any set bit makes every MMAP window access abort
#define MMICIF_CON2_MMAP_DIS_SHIFT  0

#define MMICIF_CON3                 0x18

#define MMICIF_STAT1                0x1C

#define MMICIF_STAT2                0x20

/* Transmit Word Count Register; a written count becomes the length of the next DMA transfer (at once when idle) and then reads as zero */
#define MMICIF_TXCNT                0x24
#define MMICIF_TXCNT_WORDS          (0x3FFF << 0)
#define MMICIF_TXCNT_WORDS_SHIFT    0

/* Transmit FIFO Status Register */
#define MMICIF_TXSTAT               0x28
#define MMICIF_TXSTAT_LEVEL         (0x3F << 0)      // Filled FIFO stages
#define MMICIF_TXSTAT_LEVEL_SHIFT   0

/* Transmit Address Register; target of TXD writes in the MMICIF address space (MMAP window at 0x02000000) */
#define MMICIF_TXADDR               0x2C
#define MMICIF_TXADDR_ADDR          (0xFFFFFF << 2)
#define MMICIF_TXADDR_ADDR_SHIFT    2

/* Timing Set Control Register */
#define MMICIF_TCON0                0x30
#define MMICIF_TCON1                0x44
#define MMICIF_TCON2                0x58

/* Timing Set Register A */
#define MMICIF_TIMA0                0x34
#define MMICIF_TIMA1                0x48
#define MMICIF_TIMA2                0x5C
#define MMICIF_TIMA_CYCLE           (0x1F << 0)      // Bus cycle length in module clocks
#define MMICIF_TIMA_CYCLE_SHIFT     0
#define MMICIF_TIMA_POS1            (0x1F << 8)      // Edge position, at most CYCLE
#define MMICIF_TIMA_POS1_SHIFT      8
#define MMICIF_TIMA_POS2            (0x1F << 16)     // Edge position
#define MMICIF_TIMA_POS2_SHIFT      16
#define MMICIF_TIMA_POS3            (0x1F << 24)     // Edge position
#define MMICIF_TIMA_POS3_SHIFT      24

/* Timing Set Register B */
#define MMICIF_TIMB0                0x38
#define MMICIF_TIMB1                0x4C
#define MMICIF_TIMB2                0x60
#define MMICIF_TIMB_POS0            (0x1F << 0)      // Edge position
#define MMICIF_TIMB_POS0_SHIFT      0
#define MMICIF_TIMB_POS1            (0x1F << 8)      // Edge position
#define MMICIF_TIMB_POS1_SHIFT      8
#define MMICIF_TIMB_POS2            (0x1F << 16)     // Edge position
#define MMICIF_TIMB_POS2_SHIFT      16

/* Timing Set Register C */
#define MMICIF_TIMC0                0x3C
#define MMICIF_TIMC1                0x50
#define MMICIF_TIMC2                0x64
#define MMICIF_TIMC_POS0            (0x1F << 0)      // Edge position
#define MMICIF_TIMC_POS0_SHIFT      0
#define MMICIF_TIMC_POS1            (0x1F << 8)      // Edge position
#define MMICIF_TIMC_POS1_SHIFT      8
#define MMICIF_TIMC_UNK15           (1 << 15)
#define MMICIF_TIMC_UNK15_SHIFT     15
#define MMICIF_TIMC_POS2            (0x1F << 16)     // Edge position
#define MMICIF_TIMC_POS2_SHIFT      16
#define MMICIF_TIMC_POS3            (0x1F << 24)     // Edge position
#define MMICIF_TIMC_POS3_SHIFT      24
#define MMICIF_TIMC_UNK31           (1U << 31)
#define MMICIF_TIMC_UNK31_SHIFT     31

/* Timing Set Register D */
#define MMICIF_TIMD0                0x40
#define MMICIF_TIMD1                0x54
#define MMICIF_TIMD2                0x68
#define MMICIF_TIMD_POS0            (0x1F << 0)      // Edge position
#define MMICIF_TIMD_POS0_SHIFT      0
#define MMICIF_TIMD_POS1            (0x1F << 8)      // Edge position
#define MMICIF_TIMD_POS1_SHIFT      8
#define MMICIF_TIMD_UNK15           (1 << 15)
#define MMICIF_TIMD_UNK15_SHIFT     15
#define MMICIF_TIMD_POS2            (0x1F << 16)     // Edge position
#define MMICIF_TIMD_POS2_SHIFT      16
#define MMICIF_TIMD_POS3            (0x1F << 24)     // Edge position
#define MMICIF_TIMD_POS3_SHIFT      24
#define MMICIF_TIMD_UNK31           (1U << 31)
#define MMICIF_TIMD_UNK31_SHIFT     31

/* Raw Interrupt Status Register */
#define MMICIF_RIS                  0x6C
#define MMICIF_RIS_LSREQ            (1 << 0)         // Last single request
#define MMICIF_RIS_LSREQ_SHIFT      0
#define MMICIF_RIS_SREQ             (1 << 1)         // Single request
#define MMICIF_RIS_SREQ_SHIFT       1
#define MMICIF_RIS_LBREQ            (1 << 2)         // Last burst request
#define MMICIF_RIS_LBREQ_SHIFT      2
#define MMICIF_RIS_BREQ             (1 << 3)         // Burst request
#define MMICIF_RIS_BREQ_SHIFT       3
#define MMICIF_RIS_UNK4             (1 << 4)
#define MMICIF_RIS_UNK4_SHIFT       4
#define MMICIF_RIS_UNK5             (1 << 5)
#define MMICIF_RIS_UNK5_SHIFT       5
#define MMICIF_RIS_UNK6             (1 << 6)
#define MMICIF_RIS_UNK6_SHIFT       6
#define MMICIF_RIS_UNK7             (1 << 7)
#define MMICIF_RIS_UNK7_SHIFT       7

/* Interrupt Mask Control Register */
#define MMICIF_IMSC                 0x70
#define MMICIF_IMSC_LSREQ           (1 << 0)         // Last single request
#define MMICIF_IMSC_LSREQ_SHIFT     0
#define MMICIF_IMSC_SREQ            (1 << 1)         // Single request
#define MMICIF_IMSC_SREQ_SHIFT      1
#define MMICIF_IMSC_LBREQ           (1 << 2)         // Last burst request
#define MMICIF_IMSC_LBREQ_SHIFT     2
#define MMICIF_IMSC_BREQ            (1 << 3)         // Burst request
#define MMICIF_IMSC_BREQ_SHIFT      3
#define MMICIF_IMSC_UNK4            (1 << 4)
#define MMICIF_IMSC_UNK4_SHIFT      4
#define MMICIF_IMSC_UNK5            (1 << 5)
#define MMICIF_IMSC_UNK5_SHIFT      5
#define MMICIF_IMSC_UNK6            (1 << 6)
#define MMICIF_IMSC_UNK6_SHIFT      6
#define MMICIF_IMSC_UNK7            (1 << 7)
#define MMICIF_IMSC_UNK7_SHIFT      7

/* Masked Interrupt Status Register */
#define MMICIF_MIS                  0x74
#define MMICIF_MIS_LSREQ            (1 << 0)         // Last single request
#define MMICIF_MIS_LSREQ_SHIFT      0
#define MMICIF_MIS_SREQ             (1 << 1)         // Single request
#define MMICIF_MIS_SREQ_SHIFT       1
#define MMICIF_MIS_LBREQ            (1 << 2)         // Last burst request
#define MMICIF_MIS_LBREQ_SHIFT      2
#define MMICIF_MIS_BREQ             (1 << 3)         // Burst request
#define MMICIF_MIS_BREQ_SHIFT       3
#define MMICIF_MIS_UNK4             (1 << 4)
#define MMICIF_MIS_UNK4_SHIFT       4
#define MMICIF_MIS_UNK5             (1 << 5)
#define MMICIF_MIS_UNK5_SHIFT       5
#define MMICIF_MIS_UNK6             (1 << 6)
#define MMICIF_MIS_UNK6_SHIFT       6
#define MMICIF_MIS_UNK7             (1 << 7)
#define MMICIF_MIS_UNK7_SHIFT       7

/* Interrupt Clear Register */
#define MMICIF_ICR                  0x78
#define MMICIF_ICR_LSREQ            (1 << 0)         // Last single request
#define MMICIF_ICR_LSREQ_SHIFT      0
#define MMICIF_ICR_SREQ             (1 << 1)         // Single request
#define MMICIF_ICR_SREQ_SHIFT       1
#define MMICIF_ICR_LBREQ            (1 << 2)         // Last burst request
#define MMICIF_ICR_LBREQ_SHIFT      2
#define MMICIF_ICR_BREQ             (1 << 3)         // Burst request
#define MMICIF_ICR_BREQ_SHIFT       3
#define MMICIF_ICR_UNK4             (1 << 4)
#define MMICIF_ICR_UNK4_SHIFT       4
#define MMICIF_ICR_UNK5             (1 << 5)
#define MMICIF_ICR_UNK5_SHIFT       5
#define MMICIF_ICR_UNK6             (1 << 6)
#define MMICIF_ICR_UNK6_SHIFT       6
#define MMICIF_ICR_UNK7             (1 << 7)
#define MMICIF_ICR_UNK7_SHIFT       7

/* Interrupt Set Register */
#define MMICIF_ISR                  0x7C
#define MMICIF_ISR_LSREQ            (1 << 0)         // Last single request
#define MMICIF_ISR_LSREQ_SHIFT      0
#define MMICIF_ISR_SREQ             (1 << 1)         // Single request
#define MMICIF_ISR_SREQ_SHIFT       1
#define MMICIF_ISR_LBREQ            (1 << 2)         // Last burst request
#define MMICIF_ISR_LBREQ_SHIFT      2
#define MMICIF_ISR_BREQ             (1 << 3)         // Burst request
#define MMICIF_ISR_BREQ_SHIFT       3
#define MMICIF_ISR_UNK4             (1 << 4)
#define MMICIF_ISR_UNK4_SHIFT       4
#define MMICIF_ISR_UNK5             (1 << 5)
#define MMICIF_ISR_UNK5_SHIFT       5
#define MMICIF_ISR_UNK6             (1 << 6)
#define MMICIF_ISR_UNK6_SHIFT       6
#define MMICIF_ISR_UNK7             (1 << 7)
#define MMICIF_ISR_UNK7_SHIFT       7

/* DMA Request Enable Register */
#define MMICIF_DMAE                 0x80
#define MMICIF_DMAE_LSREQ           (1 << 0)         // Last single request
#define MMICIF_DMAE_LSREQ_SHIFT     0
#define MMICIF_DMAE_SREQ            (1 << 1)         // Single request
#define MMICIF_DMAE_SREQ_SHIFT      1
#define MMICIF_DMAE_LBREQ           (1 << 2)         // Last burst request
#define MMICIF_DMAE_LBREQ_SHIFT     2
#define MMICIF_DMAE_BREQ            (1 << 3)         // Burst request
#define MMICIF_DMAE_BREQ_SHIFT      3

/* Transmit FIFO Data Register */
#define MMICIF_TXD0                 0x4000
#define MMICIF_TXD1                 0x4004

extern const DebugRegs ifx_mmicif_debug_regs;
