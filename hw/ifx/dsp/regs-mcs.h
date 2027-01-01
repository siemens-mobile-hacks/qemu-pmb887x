#pragma once

#include "qemu/debug-regs.h"
#include "hw/ifx/mod16-regs.h"

// MCS [MOD_NUM=00AA, MOD_REV=01, MOD_32BIT=00]
// Communication flags and semaphores between the MCU and the DSP, MCU side
#define MCS_IO_SIZE                 0x00000012
/* Communication flag set */
#define MCS_MCU_CFS                 0x00
#define MCS_MCU_CFS_CFS0            (1 << 0)     // Set the communication flag 0
#define MCS_MCU_CFS_CFS0_SHIFT      0
#define MCS_MCU_CFS_CFS1            (1 << 1)     // Set the communication flag 1
#define MCS_MCU_CFS_CFS1_SHIFT      1
#define MCS_MCU_CFS_CFS2            (1 << 2)     // Set the communication flag 2
#define MCS_MCU_CFS_CFS2_SHIFT      2
#define MCS_MCU_CFS_CFS3            (1 << 3)     // Set the communication flag 3
#define MCS_MCU_CFS_CFS3_SHIFT      3
#define MCS_MCU_CFS_CFS4            (1 << 4)     // Set the communication flag 4
#define MCS_MCU_CFS_CFS4_SHIFT      4
#define MCS_MCU_CFS_CFS5            (1 << 5)     // Set the communication flag 5
#define MCS_MCU_CFS_CFS5_SHIFT      5
#define MCS_MCU_CFS_CFS6            (1 << 6)     // Set the communication flag 6
#define MCS_MCU_CFS_CFS6_SHIFT      6
#define MCS_MCU_CFS_CFS7            (1 << 7)     // Set the communication flag 7
#define MCS_MCU_CFS_CFS7_SHIFT      7
#define MCS_MCU_CFS_CFS8            (1 << 8)     // Set the communication flag 8
#define MCS_MCU_CFS_CFS8_SHIFT      8
#define MCS_MCU_CFS_CFS9            (1 << 9)     // Set the communication flag 9
#define MCS_MCU_CFS_CFS9_SHIFT      9
#define MCS_MCU_CFS_CFS10           (1 << 10)    // Set the communication flag 10
#define MCS_MCU_CFS_CFS10_SHIFT     10
#define MCS_MCU_CFS_CFS11           (1 << 11)    // Set the communication flag 11
#define MCS_MCU_CFS_CFS11_SHIFT     11
#define MCS_MCU_CFS_CFS12           (1 << 12)    // Set the communication flag 12
#define MCS_MCU_CFS_CFS12_SHIFT     12
#define MCS_MCU_CFS_CFS13           (1 << 13)    // Set the communication flag 13
#define MCS_MCU_CFS_CFS13_SHIFT     13
#define MCS_MCU_CFS_CFS14           (1 << 14)    // Set the communication flag 14
#define MCS_MCU_CFS_CFS14_SHIFT     14
#define MCS_MCU_CFS_CFS15           (1 << 15)    // Set the communication flag 15
#define MCS_MCU_CFS_CFS15_SHIFT     15

/* Communication flag reset */
#define MCS_MCU_CFR                 0x02
#define MCS_MCU_CFR_CFR0            (1 << 0)     // Reset the communication flag 0
#define MCS_MCU_CFR_CFR0_SHIFT      0
#define MCS_MCU_CFR_CFR1            (1 << 1)     // Reset the communication flag 1
#define MCS_MCU_CFR_CFR1_SHIFT      1
#define MCS_MCU_CFR_CFR2            (1 << 2)     // Reset the communication flag 2
#define MCS_MCU_CFR_CFR2_SHIFT      2
#define MCS_MCU_CFR_CFR3            (1 << 3)     // Reset the communication flag 3
#define MCS_MCU_CFR_CFR3_SHIFT      3
#define MCS_MCU_CFR_CFR4            (1 << 4)     // Reset the communication flag 4
#define MCS_MCU_CFR_CFR4_SHIFT      4
#define MCS_MCU_CFR_CFR5            (1 << 5)     // Reset the communication flag 5
#define MCS_MCU_CFR_CFR5_SHIFT      5
#define MCS_MCU_CFR_CFR6            (1 << 6)     // Reset the communication flag 6
#define MCS_MCU_CFR_CFR6_SHIFT      6
#define MCS_MCU_CFR_CFR7            (1 << 7)     // Reset the communication flag 7
#define MCS_MCU_CFR_CFR7_SHIFT      7
#define MCS_MCU_CFR_CFR8            (1 << 8)     // Reset the communication flag 8
#define MCS_MCU_CFR_CFR8_SHIFT      8
#define MCS_MCU_CFR_CFR9            (1 << 9)     // Reset the communication flag 9
#define MCS_MCU_CFR_CFR9_SHIFT      9
#define MCS_MCU_CFR_CFR10           (1 << 10)    // Reset the communication flag 10
#define MCS_MCU_CFR_CFR10_SHIFT     10
#define MCS_MCU_CFR_CFR11           (1 << 11)    // Reset the communication flag 11
#define MCS_MCU_CFR_CFR11_SHIFT     11
#define MCS_MCU_CFR_CFR12           (1 << 12)    // Reset the communication flag 12
#define MCS_MCU_CFR_CFR12_SHIFT     12
#define MCS_MCU_CFR_CFR13           (1 << 13)    // Reset the communication flag 13
#define MCS_MCU_CFR_CFR13_SHIFT     13
#define MCS_MCU_CFR_CFR14           (1 << 14)    // Reset the communication flag 14
#define MCS_MCU_CFR_CFR14_SHIFT     14
#define MCS_MCU_CFR_CFR15           (1 << 15)    // Reset the communication flag 15
#define MCS_MCU_CFR_CFR15_SHIFT     15

/* Communication flag status */
#define MCS_MCU_CFSTA               0x04
#define MCS_MCU_CFSTA_CFSTA0        (1 << 0)     // State of the communication flag 0
#define MCS_MCU_CFSTA_CFSTA0_SHIFT  0
#define MCS_MCU_CFSTA_CFSTA1        (1 << 1)     // State of the communication flag 1
#define MCS_MCU_CFSTA_CFSTA1_SHIFT  1
#define MCS_MCU_CFSTA_CFSTA2        (1 << 2)     // State of the communication flag 2
#define MCS_MCU_CFSTA_CFSTA2_SHIFT  2
#define MCS_MCU_CFSTA_CFSTA3        (1 << 3)     // State of the communication flag 3
#define MCS_MCU_CFSTA_CFSTA3_SHIFT  3
#define MCS_MCU_CFSTA_CFSTA4        (1 << 4)     // State of the communication flag 4
#define MCS_MCU_CFSTA_CFSTA4_SHIFT  4
#define MCS_MCU_CFSTA_CFSTA5        (1 << 5)     // State of the communication flag 5
#define MCS_MCU_CFSTA_CFSTA5_SHIFT  5
#define MCS_MCU_CFSTA_CFSTA6        (1 << 6)     // State of the communication flag 6
#define MCS_MCU_CFSTA_CFSTA6_SHIFT  6
#define MCS_MCU_CFSTA_CFSTA7        (1 << 7)     // State of the communication flag 7
#define MCS_MCU_CFSTA_CFSTA7_SHIFT  7
#define MCS_MCU_CFSTA_CFSTA8        (1 << 8)     // State of the communication flag 8
#define MCS_MCU_CFSTA_CFSTA8_SHIFT  8
#define MCS_MCU_CFSTA_CFSTA9        (1 << 9)     // State of the communication flag 9
#define MCS_MCU_CFSTA_CFSTA9_SHIFT  9
#define MCS_MCU_CFSTA_CFSTA10       (1 << 10)    // State of the communication flag 10
#define MCS_MCU_CFSTA_CFSTA10_SHIFT 10
#define MCS_MCU_CFSTA_CFSTA11       (1 << 11)    // State of the communication flag 11
#define MCS_MCU_CFSTA_CFSTA11_SHIFT 11
#define MCS_MCU_CFSTA_CFSTA12       (1 << 12)    // State of the communication flag 12
#define MCS_MCU_CFSTA_CFSTA12_SHIFT 12
#define MCS_MCU_CFSTA_CFSTA13       (1 << 13)    // State of the communication flag 13
#define MCS_MCU_CFSTA_CFSTA13_SHIFT 13
#define MCS_MCU_CFSTA_CFSTA14       (1 << 14)    // State of the communication flag 14
#define MCS_MCU_CFSTA_CFSTA14_SHIFT 14
#define MCS_MCU_CFSTA_CFSTA15       (1 << 15)    // State of the communication flag 15
#define MCS_MCU_CFSTA_CFSTA15_SHIFT 15

/* Module identification of the communication flags */
#define MCS_MCU_CFID                0x06

/* Semaphore set, DSP_SEMS in the register map */
#define MCS_MCU_SEMS                0x08
#define MCS_MCU_SEMS_SEMS0          (1 << 0)     // Set the semaphore 0
#define MCS_MCU_SEMS_SEMS0_SHIFT    0
#define MCS_MCU_SEMS_SEMS1          (1 << 1)     // Set the semaphore 1
#define MCS_MCU_SEMS_SEMS1_SHIFT    1
#define MCS_MCU_SEMS_SEMS2          (1 << 2)     // Set the semaphore 2
#define MCS_MCU_SEMS_SEMS2_SHIFT    2
#define MCS_MCU_SEMS_SEMS3          (1 << 3)     // Set the semaphore 3
#define MCS_MCU_SEMS_SEMS3_SHIFT    3
#define MCS_MCU_SEMS_SEMS4          (1 << 4)     // Set the semaphore 4
#define MCS_MCU_SEMS_SEMS4_SHIFT    4
#define MCS_MCU_SEMS_SEMS5          (1 << 5)     // Set the semaphore 5
#define MCS_MCU_SEMS_SEMS5_SHIFT    5
#define MCS_MCU_SEMS_SEMS6          (1 << 6)     // Set the semaphore 6
#define MCS_MCU_SEMS_SEMS6_SHIFT    6
#define MCS_MCU_SEMS_SEMS7          (1 << 7)     // Set the semaphore 7
#define MCS_MCU_SEMS_SEMS7_SHIFT    7
#define MCS_MCU_SEMS_SEMS8          (1 << 8)     // Set the semaphore 8
#define MCS_MCU_SEMS_SEMS8_SHIFT    8
#define MCS_MCU_SEMS_SEMS9          (1 << 9)     // Set the semaphore 9
#define MCS_MCU_SEMS_SEMS9_SHIFT    9
#define MCS_MCU_SEMS_SEMS10         (1 << 10)    // Set the semaphore 10
#define MCS_MCU_SEMS_SEMS10_SHIFT   10
#define MCS_MCU_SEMS_SEMS11         (1 << 11)    // Set the semaphore 11
#define MCS_MCU_SEMS_SEMS11_SHIFT   11
#define MCS_MCU_SEMS_SEMS12         (1 << 12)    // Set the semaphore 12
#define MCS_MCU_SEMS_SEMS12_SHIFT   12
#define MCS_MCU_SEMS_SEMS13         (1 << 13)    // Set the semaphore 13
#define MCS_MCU_SEMS_SEMS13_SHIFT   13
#define MCS_MCU_SEMS_SEMS14         (1 << 14)    // Set the semaphore 14
#define MCS_MCU_SEMS_SEMS14_SHIFT   14
#define MCS_MCU_SEMS_SEMS15         (1 << 15)    // Set the semaphore 15
#define MCS_MCU_SEMS_SEMS15_SHIFT   15

/* Semaphore reset, DSP_SEMR in the register map */
#define MCS_MCU_SEMR                0x0A
#define MCS_MCU_SEMR_SEMR0          (1 << 0)     // Reset the semaphore 0
#define MCS_MCU_SEMR_SEMR0_SHIFT    0
#define MCS_MCU_SEMR_SEMR1          (1 << 1)     // Reset the semaphore 1
#define MCS_MCU_SEMR_SEMR1_SHIFT    1
#define MCS_MCU_SEMR_SEMR2          (1 << 2)     // Reset the semaphore 2
#define MCS_MCU_SEMR_SEMR2_SHIFT    2
#define MCS_MCU_SEMR_SEMR3          (1 << 3)     // Reset the semaphore 3
#define MCS_MCU_SEMR_SEMR3_SHIFT    3
#define MCS_MCU_SEMR_SEMR4          (1 << 4)     // Reset the semaphore 4
#define MCS_MCU_SEMR_SEMR4_SHIFT    4
#define MCS_MCU_SEMR_SEMR5          (1 << 5)     // Reset the semaphore 5
#define MCS_MCU_SEMR_SEMR5_SHIFT    5
#define MCS_MCU_SEMR_SEMR6          (1 << 6)     // Reset the semaphore 6
#define MCS_MCU_SEMR_SEMR6_SHIFT    6
#define MCS_MCU_SEMR_SEMR7          (1 << 7)     // Reset the semaphore 7
#define MCS_MCU_SEMR_SEMR7_SHIFT    7
#define MCS_MCU_SEMR_SEMR8          (1 << 8)     // Reset the semaphore 8
#define MCS_MCU_SEMR_SEMR8_SHIFT    8
#define MCS_MCU_SEMR_SEMR9          (1 << 9)     // Reset the semaphore 9
#define MCS_MCU_SEMR_SEMR9_SHIFT    9
#define MCS_MCU_SEMR_SEMR10         (1 << 10)    // Reset the semaphore 10
#define MCS_MCU_SEMR_SEMR10_SHIFT   10
#define MCS_MCU_SEMR_SEMR11         (1 << 11)    // Reset the semaphore 11
#define MCS_MCU_SEMR_SEMR11_SHIFT   11
#define MCS_MCU_SEMR_SEMR12         (1 << 12)    // Reset the semaphore 12
#define MCS_MCU_SEMR_SEMR12_SHIFT   12
#define MCS_MCU_SEMR_SEMR13         (1 << 13)    // Reset the semaphore 13
#define MCS_MCU_SEMR_SEMR13_SHIFT   13
#define MCS_MCU_SEMR_SEMR14         (1 << 14)    // Reset the semaphore 14
#define MCS_MCU_SEMR_SEMR14_SHIFT   14
#define MCS_MCU_SEMR_SEMR15         (1 << 15)    // Reset the semaphore 15
#define MCS_MCU_SEMR_SEMR15_SHIFT   15

/* Semaphore state, DSP_SEM in the register map */
#define MCS_MCU_SEM                 0x0C
#define MCS_MCU_SEM_SEM0            (1 << 0)     // State of the semaphore 0
#define MCS_MCU_SEM_SEM0_SHIFT      0
#define MCS_MCU_SEM_SEM1            (1 << 1)     // State of the semaphore 1
#define MCS_MCU_SEM_SEM1_SHIFT      1
#define MCS_MCU_SEM_SEM2            (1 << 2)     // State of the semaphore 2
#define MCS_MCU_SEM_SEM2_SHIFT      2
#define MCS_MCU_SEM_SEM3            (1 << 3)     // State of the semaphore 3
#define MCS_MCU_SEM_SEM3_SHIFT      3
#define MCS_MCU_SEM_SEM4            (1 << 4)     // State of the semaphore 4
#define MCS_MCU_SEM_SEM4_SHIFT      4
#define MCS_MCU_SEM_SEM5            (1 << 5)     // State of the semaphore 5
#define MCS_MCU_SEM_SEM5_SHIFT      5
#define MCS_MCU_SEM_SEM6            (1 << 6)     // State of the semaphore 6
#define MCS_MCU_SEM_SEM6_SHIFT      6
#define MCS_MCU_SEM_SEM7            (1 << 7)     // State of the semaphore 7
#define MCS_MCU_SEM_SEM7_SHIFT      7
#define MCS_MCU_SEM_SEM8            (1 << 8)     // State of the semaphore 8
#define MCS_MCU_SEM_SEM8_SHIFT      8
#define MCS_MCU_SEM_SEM9            (1 << 9)     // State of the semaphore 9
#define MCS_MCU_SEM_SEM9_SHIFT      9
#define MCS_MCU_SEM_SEM10           (1 << 10)    // State of the semaphore 10
#define MCS_MCU_SEM_SEM10_SHIFT     10
#define MCS_MCU_SEM_SEM11           (1 << 11)    // State of the semaphore 11
#define MCS_MCU_SEM_SEM11_SHIFT     11
#define MCS_MCU_SEM_SEM12           (1 << 12)    // State of the semaphore 12
#define MCS_MCU_SEM_SEM12_SHIFT     12
#define MCS_MCU_SEM_SEM13           (1 << 13)    // State of the semaphore 13
#define MCS_MCU_SEM_SEM13_SHIFT     13
#define MCS_MCU_SEM_SEM14           (1 << 14)    // State of the semaphore 14
#define MCS_MCU_SEM_SEM14_SHIFT     14
#define MCS_MCU_SEM_SEM15           (1 << 15)    // State of the semaphore 15
#define MCS_MCU_SEM_SEM15_SHIFT     15

/* Module identification of the semaphores */
#define MCS_MCU_SEMID               0x0E

extern const DebugRegs ifx_mcs_debug_regs;
