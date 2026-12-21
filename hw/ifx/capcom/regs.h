#pragma once

#include "qemu/debug-regs.h"
#include "hw/ifx/mod-regs.h"

// CAPCOM [MOD_NUM=0050, MOD_REV=03, MOD_32BIT=00]
// CAPCOM [MOD_NUM=0050, MOD_REV=11, MOD_32BIT=00]
// CAPture/COMpare (see drivers/clocksource/xgold_capcom_timer.c)
#define CAPCOM_IO_SIZE                          0x00100000
/* Clock Control Register */
#define CAPCOM_CLC                              0x00

#define CAPCOM_PISEL                            0x04
#define CAPCOM_PISEL_C1C0IS                     (1 << 0)
#define CAPCOM_PISEL_C1C0IS_SHIFT               0
#define CAPCOM_PISEL_C3C2IS                     (1 << 1)
#define CAPCOM_PISEL_C3C2IS_SHIFT               1
#define CAPCOM_PISEL_C5C4IS                     (1 << 2)
#define CAPCOM_PISEL_C5C4IS_SHIFT               2
#define CAPCOM_PISEL_C7C6IS                     (1 << 3)
#define CAPCOM_PISEL_C7C6IS_SHIFT               3
#define CAPCOM_PISEL_T0INIS                     (1 << 4)
#define CAPCOM_PISEL_T0INIS_SHIFT               4
#define CAPCOM_PISEL_T1INIS                     (1 << 5)
#define CAPCOM_PISEL_T1INIS_SHIFT               5

/* Module Identifier Register */
#define CAPCOM_ID                               0x08

#define CAPCOM_T01CON                           0x10
#define CAPCOM_T01CON_T0I                       (0x7 << 0)
#define CAPCOM_T01CON_T0I_SHIFT                 0
#define CAPCOM_T01CON_T0I_OVERFLOW_UNDERFLOW    0x0
#define CAPCOM_T01CON_T0I_RISING_EDGE           0x1
#define CAPCOM_T01CON_T0I_FALLING_EDGE          0x2
#define CAPCOM_T01CON_T0I_BOTH_EDGES            0x3
#define CAPCOM_T01CON_T0M                       (1 << 3)
#define CAPCOM_T01CON_T0M_SHIFT                 3
#define CAPCOM_T01CON_T0M_TIMER                 0x0
#define CAPCOM_T01CON_T0M_COUNTER               0x8
#define CAPCOM_T01CON_T0R                       (1 << 6)
#define CAPCOM_T01CON_T0R_SHIFT                 6
#define CAPCOM_T01CON_T0R_DISABLED              0x0
#define CAPCOM_T01CON_T0R_ENABLED               0x40
#define CAPCOM_T01CON_T1I                       (0x7 << 8)
#define CAPCOM_T01CON_T1I_SHIFT                 8
#define CAPCOM_T01CON_T1I_OVERFLOW_UNDERFLOW    0x0
#define CAPCOM_T01CON_T1I_RISING_EDGE           0x100
#define CAPCOM_T01CON_T1I_FALLING_EDGE          0x200
#define CAPCOM_T01CON_T1I_BOTH_EDGES            0x300
#define CAPCOM_T01CON_T1M                       (1 << 11)
#define CAPCOM_T01CON_T1M_SHIFT                 11
#define CAPCOM_T01CON_T1M_TIMER                 0x0
#define CAPCOM_T01CON_T1M_COUNTER               0x800
#define CAPCOM_T01CON_T1R                       (1 << 14)
#define CAPCOM_T01CON_T1R_SHIFT                 14
#define CAPCOM_T01CON_T1R_DISABLED              0x0
#define CAPCOM_T01CON_T1R_ENABLED               0x4000

#define CAPCOM_CCM0                             0x14
#define CAPCOM_CCM0_MOD0                        (0x7 << 0)
#define CAPCOM_CCM0_MOD0_SHIFT                  0
#define CAPCOM_CCM0_MOD0_DISABLE                0x0
#define CAPCOM_CCM0_MOD0_RISING_EDGE            0x1
#define CAPCOM_CCM0_MOD0_FALLING_EDGE           0x2
#define CAPCOM_CCM0_MOD0_BOTH_EDGES             0x3
#define CAPCOM_CCM0_MOD0_MODE0                  0x4
#define CAPCOM_CCM0_MOD0_MODE1                  0x5
#define CAPCOM_CCM0_MOD0_MODE2                  0x6
#define CAPCOM_CCM0_MOD0_MODE3                  0x7
#define CAPCOM_CCM0_ACC0                        (1 << 3)
#define CAPCOM_CCM0_ACC0_SHIFT                  3
#define CAPCOM_CCM0_ACC0_T0                     0x0
#define CAPCOM_CCM0_ACC0_T1                     0x8
#define CAPCOM_CCM0_MOD1                        (0x7 << 4)
#define CAPCOM_CCM0_MOD1_SHIFT                  4
#define CAPCOM_CCM0_MOD1_DISABLE                0x0
#define CAPCOM_CCM0_MOD1_RISING_EDGE            0x10
#define CAPCOM_CCM0_MOD1_FALLING_EDGE           0x20
#define CAPCOM_CCM0_MOD1_BOTH_EDGES             0x30
#define CAPCOM_CCM0_MOD1_MODE0                  0x40
#define CAPCOM_CCM0_MOD1_MODE1                  0x50
#define CAPCOM_CCM0_MOD1_MODE2                  0x60
#define CAPCOM_CCM0_MOD1_MODE3                  0x70
#define CAPCOM_CCM0_ACC1                        (1 << 7)
#define CAPCOM_CCM0_ACC1_SHIFT                  7
#define CAPCOM_CCM0_ACC1_T0                     0x0
#define CAPCOM_CCM0_ACC1_T1                     0x80
#define CAPCOM_CCM0_MOD2                        (0x7 << 8)
#define CAPCOM_CCM0_MOD2_SHIFT                  8
#define CAPCOM_CCM0_MOD2_DISABLE                0x0
#define CAPCOM_CCM0_MOD2_RISING_EDGE            0x100
#define CAPCOM_CCM0_MOD2_FALLING_EDGE           0x200
#define CAPCOM_CCM0_MOD2_BOTH_EDGES             0x300
#define CAPCOM_CCM0_MOD2_MODE0                  0x400
#define CAPCOM_CCM0_MOD2_MODE1                  0x500
#define CAPCOM_CCM0_MOD2_MODE2                  0x600
#define CAPCOM_CCM0_MOD2_MODE3                  0x700
#define CAPCOM_CCM0_ACC2                        (1 << 11)
#define CAPCOM_CCM0_ACC2_SHIFT                  11
#define CAPCOM_CCM0_ACC2_T0                     0x0
#define CAPCOM_CCM0_ACC2_T1                     0x800
#define CAPCOM_CCM0_MOD3                        (0x7 << 12)
#define CAPCOM_CCM0_MOD3_SHIFT                  12
#define CAPCOM_CCM0_MOD3_DISABLE                0x0
#define CAPCOM_CCM0_MOD3_RISING_EDGE            0x1000
#define CAPCOM_CCM0_MOD3_FALLING_EDGE           0x2000
#define CAPCOM_CCM0_MOD3_BOTH_EDGES             0x3000
#define CAPCOM_CCM0_MOD3_MODE0                  0x4000
#define CAPCOM_CCM0_MOD3_MODE1                  0x5000
#define CAPCOM_CCM0_MOD3_MODE2                  0x6000
#define CAPCOM_CCM0_MOD3_MODE3                  0x7000
#define CAPCOM_CCM0_ACC3                        (1 << 15)
#define CAPCOM_CCM0_ACC3_SHIFT                  15
#define CAPCOM_CCM0_ACC3_T0                     0x0
#define CAPCOM_CCM0_ACC3_T1                     0x8000

#define CAPCOM_CCM1                             0x18
#define CAPCOM_CCM1_MOD4                        (0x7 << 0)
#define CAPCOM_CCM1_MOD4_SHIFT                  0
#define CAPCOM_CCM1_MOD4_DISABLE                0x0
#define CAPCOM_CCM1_MOD4_RISING_EDGE            0x1
#define CAPCOM_CCM1_MOD4_FALLING_EDGE           0x2
#define CAPCOM_CCM1_MOD4_BOTH_EDGES             0x3
#define CAPCOM_CCM1_MOD4_MODE0                  0x4
#define CAPCOM_CCM1_MOD4_MODE1                  0x5
#define CAPCOM_CCM1_MOD4_MODE2                  0x6
#define CAPCOM_CCM1_MOD4_MODE3                  0x7
#define CAPCOM_CCM1_ACC4                        (1 << 3)
#define CAPCOM_CCM1_ACC4_SHIFT                  3
#define CAPCOM_CCM1_ACC4_T0                     0x0
#define CAPCOM_CCM1_ACC4_T1                     0x8
#define CAPCOM_CCM1_MOD5                        (0x7 << 4)
#define CAPCOM_CCM1_MOD5_SHIFT                  4
#define CAPCOM_CCM1_MOD5_DISABLE                0x0
#define CAPCOM_CCM1_MOD5_RISING_EDGE            0x10
#define CAPCOM_CCM1_MOD5_FALLING_EDGE           0x20
#define CAPCOM_CCM1_MOD5_BOTH_EDGES             0x30
#define CAPCOM_CCM1_MOD5_MODE0                  0x40
#define CAPCOM_CCM1_MOD5_MODE1                  0x50
#define CAPCOM_CCM1_MOD5_MODE2                  0x60
#define CAPCOM_CCM1_MOD5_MODE3                  0x70
#define CAPCOM_CCM1_ACC5                        (1 << 7)
#define CAPCOM_CCM1_ACC5_SHIFT                  7
#define CAPCOM_CCM1_ACC5_T0                     0x0
#define CAPCOM_CCM1_ACC5_T1                     0x80
#define CAPCOM_CCM1_MOD6                        (0x7 << 8)
#define CAPCOM_CCM1_MOD6_SHIFT                  8
#define CAPCOM_CCM1_MOD6_DISABLE                0x0
#define CAPCOM_CCM1_MOD6_RISING_EDGE            0x100
#define CAPCOM_CCM1_MOD6_FALLING_EDGE           0x200
#define CAPCOM_CCM1_MOD6_BOTH_EDGES             0x300
#define CAPCOM_CCM1_MOD6_MODE0                  0x400
#define CAPCOM_CCM1_MOD6_MODE1                  0x500
#define CAPCOM_CCM1_MOD6_MODE2                  0x600
#define CAPCOM_CCM1_MOD6_MODE3                  0x700
#define CAPCOM_CCM1_ACC6                        (1 << 11)
#define CAPCOM_CCM1_ACC6_SHIFT                  11
#define CAPCOM_CCM1_ACC6_T0                     0x0
#define CAPCOM_CCM1_ACC6_T1                     0x800
#define CAPCOM_CCM1_MOD7                        (0x7 << 12)
#define CAPCOM_CCM1_MOD7_SHIFT                  12
#define CAPCOM_CCM1_MOD7_DISABLE                0x0
#define CAPCOM_CCM1_MOD7_RISING_EDGE            0x1000
#define CAPCOM_CCM1_MOD7_FALLING_EDGE           0x2000
#define CAPCOM_CCM1_MOD7_BOTH_EDGES             0x3000
#define CAPCOM_CCM1_MOD7_MODE0                  0x4000
#define CAPCOM_CCM1_MOD7_MODE1                  0x5000
#define CAPCOM_CCM1_MOD7_MODE2                  0x6000
#define CAPCOM_CCM1_MOD7_MODE3                  0x7000
#define CAPCOM_CCM1_ACC7                        (1 << 15)
#define CAPCOM_CCM1_ACC7_SHIFT                  15
#define CAPCOM_CCM1_ACC7_T0                     0x0
#define CAPCOM_CCM1_ACC7_T1                     0x8000

#define CAPCOM_OUT                              0x24
#define CAPCOM_OUT_O0                           (1 << 0)
#define CAPCOM_OUT_O0_SHIFT                     0
#define CAPCOM_OUT_O1                           (1 << 1)
#define CAPCOM_OUT_O1_SHIFT                     1
#define CAPCOM_OUT_O2                           (1 << 2)
#define CAPCOM_OUT_O2_SHIFT                     2
#define CAPCOM_OUT_O3                           (1 << 3)
#define CAPCOM_OUT_O3_SHIFT                     3
#define CAPCOM_OUT_O4                           (1 << 4)
#define CAPCOM_OUT_O4_SHIFT                     4
#define CAPCOM_OUT_O5                           (1 << 5)
#define CAPCOM_OUT_O5_SHIFT                     5
#define CAPCOM_OUT_O6                           (1 << 6)
#define CAPCOM_OUT_O6_SHIFT                     6
#define CAPCOM_OUT_O7                           (1 << 7)
#define CAPCOM_OUT_O7_SHIFT                     7

#define CAPCOM_IOC                              0x28
#define CAPCOM_IOC_PL                           (1 << 1)         // Port Lock
#define CAPCOM_IOC_PL_SHIFT                     1
#define CAPCOM_IOC_STAG                         (1 << 2)         // Stagger
#define CAPCOM_IOC_STAG_SHIFT                   2
#define CAPCOM_IOC_PDS                          (1 << 3)         // Port Direction Select
#define CAPCOM_IOC_PDS_SHIFT                    3
#define CAPCOM_IOC_PDS_OUT                      0x0
#define CAPCOM_IOC_PDS_IN                       0x8

#define CAPCOM_SEM                              0x2C
#define CAPCOM_SEM_SEM0                         (1 << 0)
#define CAPCOM_SEM_SEM0_SHIFT                   0
#define CAPCOM_SEM_SEM1                         (1 << 1)
#define CAPCOM_SEM_SEM1_SHIFT                   1
#define CAPCOM_SEM_SEM2                         (1 << 2)
#define CAPCOM_SEM_SEM2_SHIFT                   2
#define CAPCOM_SEM_SEM3                         (1 << 3)
#define CAPCOM_SEM_SEM3_SHIFT                   3
#define CAPCOM_SEM_SEM4                         (1 << 4)
#define CAPCOM_SEM_SEM4_SHIFT                   4
#define CAPCOM_SEM_SEM5                         (1 << 5)
#define CAPCOM_SEM_SEM5_SHIFT                   5
#define CAPCOM_SEM_SEM6                         (1 << 6)
#define CAPCOM_SEM_SEM6_SHIFT                   6
#define CAPCOM_SEM_SEM7                         (1 << 7)
#define CAPCOM_SEM_SEM7_SHIFT                   7

#define CAPCOM_SEE                              0x30
#define CAPCOM_SEE_SEE0                         (1 << 0)
#define CAPCOM_SEE_SEE0_SHIFT                   0
#define CAPCOM_SEE_SEE1                         (1 << 1)
#define CAPCOM_SEE_SEE1_SHIFT                   1
#define CAPCOM_SEE_SEE2                         (1 << 2)
#define CAPCOM_SEE_SEE2_SHIFT                   2
#define CAPCOM_SEE_SEE3                         (1 << 3)
#define CAPCOM_SEE_SEE3_SHIFT                   3
#define CAPCOM_SEE_SEE4                         (1 << 4)
#define CAPCOM_SEE_SEE4_SHIFT                   4
#define CAPCOM_SEE_SEE5                         (1 << 5)
#define CAPCOM_SEE_SEE5_SHIFT                   5
#define CAPCOM_SEE_SEE6                         (1 << 6)
#define CAPCOM_SEE_SEE6_SHIFT                   6
#define CAPCOM_SEE_SEE7                         (1 << 7)
#define CAPCOM_SEE_SEE7_SHIFT                   7

#define CAPCOM_DRM                              0x34
#define CAPCOM_DRM_DR0M                         (0x3 << 0)
#define CAPCOM_DRM_DR0M_SHIFT                   0
#define CAPCOM_DRM_DR0M_CON                     0x0
#define CAPCOM_DRM_DR0M_DIS                     0x1
#define CAPCOM_DRM_DR0M_EN                      0x2
#define CAPCOM_DRM_DR0M_RES                     0x3
#define CAPCOM_DRM_DR1M                         (0x3 << 2)
#define CAPCOM_DRM_DR1M_SHIFT                   2
#define CAPCOM_DRM_DR1M_CON                     0x0
#define CAPCOM_DRM_DR1M_DIS                     0x4
#define CAPCOM_DRM_DR1M_EN                      0x8
#define CAPCOM_DRM_DR1M_RES                     0xC
#define CAPCOM_DRM_DR2M                         (0x3 << 4)
#define CAPCOM_DRM_DR2M_SHIFT                   4
#define CAPCOM_DRM_DR2M_CON                     0x0
#define CAPCOM_DRM_DR2M_DIS                     0x10
#define CAPCOM_DRM_DR2M_EN                      0x20
#define CAPCOM_DRM_DR2M_RES                     0x30
#define CAPCOM_DRM_DR3M                         (0x3 << 6)
#define CAPCOM_DRM_DR3M_SHIFT                   6
#define CAPCOM_DRM_DR3M_CON                     0x0
#define CAPCOM_DRM_DR3M_DIS                     0x40
#define CAPCOM_DRM_DR3M_EN                      0x80
#define CAPCOM_DRM_DR3M_RES                     0xC0

#define CAPCOM_WHBSSEE                          0x38
#define CAPCOM_WHBSSEE_SETSEE0                  (1 << 0)
#define CAPCOM_WHBSSEE_SETSEE0_SHIFT            0
#define CAPCOM_WHBSSEE_SETSEE0_NOE              0x0
#define CAPCOM_WHBSSEE_SETSEE0_SET              0x1
#define CAPCOM_WHBSSEE_SETSEE1                  (1 << 1)
#define CAPCOM_WHBSSEE_SETSEE1_SHIFT            1
#define CAPCOM_WHBSSEE_SETSEE1_NOE              0x0
#define CAPCOM_WHBSSEE_SETSEE1_SET              0x2
#define CAPCOM_WHBSSEE_SETSEE2                  (1 << 2)
#define CAPCOM_WHBSSEE_SETSEE2_SHIFT            2
#define CAPCOM_WHBSSEE_SETSEE2_NOE              0x0
#define CAPCOM_WHBSSEE_SETSEE2_SET              0x4
#define CAPCOM_WHBSSEE_SETSEE3                  (1 << 3)
#define CAPCOM_WHBSSEE_SETSEE3_SHIFT            3
#define CAPCOM_WHBSSEE_SETSEE3_NOE              0x0
#define CAPCOM_WHBSSEE_SETSEE3_SET              0x8
#define CAPCOM_WHBSSEE_SETSEE4                  (1 << 4)
#define CAPCOM_WHBSSEE_SETSEE4_SHIFT            4
#define CAPCOM_WHBSSEE_SETSEE4_NOE              0x0
#define CAPCOM_WHBSSEE_SETSEE4_SET              0x10
#define CAPCOM_WHBSSEE_SETSEE5                  (1 << 5)
#define CAPCOM_WHBSSEE_SETSEE5_SHIFT            5
#define CAPCOM_WHBSSEE_SETSEE5_NOE              0x0
#define CAPCOM_WHBSSEE_SETSEE5_SET              0x20
#define CAPCOM_WHBSSEE_SETSEE6                  (1 << 6)
#define CAPCOM_WHBSSEE_SETSEE6_SHIFT            6
#define CAPCOM_WHBSSEE_SETSEE6_NOE              0x0
#define CAPCOM_WHBSSEE_SETSEE6_SET              0x40
#define CAPCOM_WHBSSEE_SETSEE7                  (1 << 7)
#define CAPCOM_WHBSSEE_SETSEE7_SHIFT            7
#define CAPCOM_WHBSSEE_SETSEE7_NOE              0x0
#define CAPCOM_WHBSSEE_SETSEE7_SET              0x80

#define CAPCOM_WHBCSEE                          0x3C
#define CAPCOM_WHBCSEE_CLRSEE0                  (1 << 0)
#define CAPCOM_WHBCSEE_CLRSEE0_SHIFT            0
#define CAPCOM_WHBCSEE_CLRSEE0_NOE              0x0
#define CAPCOM_WHBCSEE_CLRSEE0_CLR              0x1
#define CAPCOM_WHBCSEE_CLRSEE1                  (1 << 1)
#define CAPCOM_WHBCSEE_CLRSEE1_SHIFT            1
#define CAPCOM_WHBCSEE_CLRSEE1_NOE              0x0
#define CAPCOM_WHBCSEE_CLRSEE1_CLR              0x2
#define CAPCOM_WHBCSEE_CLRSEE2                  (1 << 2)
#define CAPCOM_WHBCSEE_CLRSEE2_SHIFT            2
#define CAPCOM_WHBCSEE_CLRSEE2_NOE              0x0
#define CAPCOM_WHBCSEE_CLRSEE2_CLR              0x4
#define CAPCOM_WHBCSEE_CLRSEE3                  (1 << 3)
#define CAPCOM_WHBCSEE_CLRSEE3_SHIFT            3
#define CAPCOM_WHBCSEE_CLRSEE3_NOE              0x0
#define CAPCOM_WHBCSEE_CLRSEE3_CLR              0x8
#define CAPCOM_WHBCSEE_CLRSEE4                  (1 << 4)
#define CAPCOM_WHBCSEE_CLRSEE4_SHIFT            4
#define CAPCOM_WHBCSEE_CLRSEE4_NOE              0x0
#define CAPCOM_WHBCSEE_CLRSEE4_CLR              0x10
#define CAPCOM_WHBCSEE_CLRSEE5                  (1 << 5)
#define CAPCOM_WHBCSEE_CLRSEE5_SHIFT            5
#define CAPCOM_WHBCSEE_CLRSEE5_NOE              0x0
#define CAPCOM_WHBCSEE_CLRSEE5_CLR              0x20
#define CAPCOM_WHBCSEE_CLRSEE6                  (1 << 6)
#define CAPCOM_WHBCSEE_CLRSEE6_SHIFT            6
#define CAPCOM_WHBCSEE_CLRSEE6_NOE              0x0
#define CAPCOM_WHBCSEE_CLRSEE6_CLR              0x40
#define CAPCOM_WHBCSEE_CLRSEE7                  (1 << 7)
#define CAPCOM_WHBCSEE_CLRSEE7_SHIFT            7
#define CAPCOM_WHBCSEE_CLRSEE7_NOE              0x0
#define CAPCOM_WHBCSEE_CLRSEE7_CLR              0x80

#define CAPCOM_T0                               0x40
#define CAPCOM_T0_T0                            (0xFFFF << 0)
#define CAPCOM_T0_T0_SHIFT                      0
#define CAPCOM_T0_OVF0                          (1U << 31)
#define CAPCOM_T0_OVF0_SHIFT                    31
#define CAPCOM_T0_OVF0_CLEARED                  0x0
#define CAPCOM_T0_OVF0_SET                      0x80000000

#define CAPCOM_T0REL                            0x44
#define CAPCOM_T0REL_T0REL                      (0xFFFF << 0)
#define CAPCOM_T0REL_T0REL_SHIFT                0

#define CAPCOM_T1                               0x48
#define CAPCOM_T1_T1                            (0xFFFF << 0)
#define CAPCOM_T1_T1_SHIFT                      0
#define CAPCOM_T1_OVF1                          (1U << 31)
#define CAPCOM_T1_OVF1_SHIFT                    31
#define CAPCOM_T1_OVF1_CLEARED                  0x0
#define CAPCOM_T1_OVF1_SET                      0x80000000

#define CAPCOM_T1REL                            0x4C
#define CAPCOM_T1REL_T1REL                      (0xFFFF << 0)
#define CAPCOM_T1REL_T1REL_SHIFT                0

#define CAPCOM_CC0                              0x50
#define CAPCOM_CC1                              0x54
#define CAPCOM_CC2                              0x58
#define CAPCOM_CC3                              0x5C
#define CAPCOM_CC4                              0x60
#define CAPCOM_CC5                              0x64
#define CAPCOM_CC6                              0x68
#define CAPCOM_CC7                              0x6C

#define CAPCOM_T01OCR                           0x94
#define CAPCOM_T01OCR_CT0                       (1 << 0)
#define CAPCOM_T01OCR_CT0_SHIFT                 0
#define CAPCOM_T01OCR_CT0_NOC                   0x0
#define CAPCOM_T01OCR_CT0_CSR                   0x1
#define CAPCOM_T01OCR_CT1                       (1 << 1)
#define CAPCOM_T01OCR_CT1_SHIFT                 1
#define CAPCOM_T01OCR_CT1_NOC                   0x0
#define CAPCOM_T01OCR_CT1_CSR                   0x2

#define CAPCOM_WHBSOUT                          0x98
#define CAPCOM_WHBSOUT_SET0O                    (1 << 0)
#define CAPCOM_WHBSOUT_SET0O_SHIFT              0
#define CAPCOM_WHBSOUT_SET1O                    (1 << 1)
#define CAPCOM_WHBSOUT_SET1O_SHIFT              1
#define CAPCOM_WHBSOUT_SET2O                    (1 << 2)
#define CAPCOM_WHBSOUT_SET2O_SHIFT              2
#define CAPCOM_WHBSOUT_SET3O                    (1 << 3)
#define CAPCOM_WHBSOUT_SET3O_SHIFT              3
#define CAPCOM_WHBSOUT_SET4O                    (1 << 4)
#define CAPCOM_WHBSOUT_SET4O_SHIFT              4
#define CAPCOM_WHBSOUT_SET5O                    (1 << 5)
#define CAPCOM_WHBSOUT_SET5O_SHIFT              5
#define CAPCOM_WHBSOUT_SET6O                    (1 << 6)
#define CAPCOM_WHBSOUT_SET6O_SHIFT              6
#define CAPCOM_WHBSOUT_SET7O                    (1 << 7)
#define CAPCOM_WHBSOUT_SET7O_SHIFT              7

#define CAPCOM_WHBCOUT                          0x9C
#define CAPCOM_WHBCOUT_CLR0O                    (1 << 0)
#define CAPCOM_WHBCOUT_CLR0O_SHIFT              0
#define CAPCOM_WHBCOUT_CLR1O                    (1 << 1)
#define CAPCOM_WHBCOUT_CLR1O_SHIFT              1
#define CAPCOM_WHBCOUT_CLR2O                    (1 << 2)
#define CAPCOM_WHBCOUT_CLR2O_SHIFT              2
#define CAPCOM_WHBCOUT_CLR3O                    (1 << 3)
#define CAPCOM_WHBCOUT_CLR3O_SHIFT              3
#define CAPCOM_WHBCOUT_CLR4O                    (1 << 4)
#define CAPCOM_WHBCOUT_CLR4O_SHIFT              4
#define CAPCOM_WHBCOUT_CLR5O                    (1 << 5)
#define CAPCOM_WHBCOUT_CLR5O_SHIFT              5
#define CAPCOM_WHBCOUT_CLR6O                    (1 << 6)
#define CAPCOM_WHBCOUT_CLR6O_SHIFT              6
#define CAPCOM_WHBCOUT_CLR7O                    (1 << 7)
#define CAPCOM_WHBCOUT_CLR7O_SHIFT              7

/* Service Routing Control Register */
#define CAPCOM_CC7_SRC                          0xD8

/* Service Routing Control Register */
#define CAPCOM_CC6_SRC                          0xDC

/* Service Routing Control Register */
#define CAPCOM_CC5_SRC                          0xE0

/* Service Routing Control Register */
#define CAPCOM_CC4_SRC                          0xE4

/* Service Routing Control Register */
#define CAPCOM_CC3_SRC                          0xE8

/* Service Routing Control Register */
#define CAPCOM_CC2_SRC                          0xEC

/* Service Routing Control Register */
#define CAPCOM_CC1_SRC                          0xF0

/* Service Routing Control Register */
#define CAPCOM_CC0_SRC                          0xF4

/* Service Routing Control Register */
#define CAPCOM_T1_SRC                           0xF8

/* Service Routing Control Register */
#define CAPCOM_T0_SRC                           0xFC

extern const DebugRegs ifx_capcom_debug_regs;
