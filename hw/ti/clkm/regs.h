#pragma once

#include "qemu/debug-regs.h"

// CLKM
// MPU clock/reset/power mode control registers (SPRU678A section 4, Table 5)
#define CLKM_IO_SIZE                                        0x00000100
/* MPU clock control: frequency of the MPU, LCD, LCLB, MPUPER clocks */
#define CLKM_ARM_CKCTL                                      0x00
#define CLKM_ARM_CKCTL_PERDIV                               (0x3 << 0)   // Prescaler from CK_GEN1 to MPUPER_CK
#define CLKM_ARM_CKCTL_PERDIV_SHIFT                         0
#define CLKM_ARM_CKCTL_PERDIV_DIV1                          0x0
#define CLKM_ARM_CKCTL_PERDIV_DIV2                          0x1
#define CLKM_ARM_CKCTL_PERDIV_DIV4                          0x2
#define CLKM_ARM_CKCTL_PERDIV_DIV8                          0x3
#define CLKM_ARM_CKCTL_LCDDIV                               (0x3 << 2)   // Prescaler from CK_GEN3 to LCD_CK
#define CLKM_ARM_CKCTL_LCDDIV_SHIFT                         2
#define CLKM_ARM_CKCTL_LCDDIV_DIV1                          0x0
#define CLKM_ARM_CKCTL_LCDDIV_DIV2                          0x4
#define CLKM_ARM_CKCTL_LCDDIV_DIV4                          0x8
#define CLKM_ARM_CKCTL_LCDDIV_DIV8                          0xC
#define CLKM_ARM_CKCTL_ARMDIV                               (0x3 << 4)   // Prescaler from CK_GEN1 to ARM_CK
#define CLKM_ARM_CKCTL_ARMDIV_SHIFT                         4
#define CLKM_ARM_CKCTL_ARMDIV_DIV1                          0x0
#define CLKM_ARM_CKCTL_ARMDIV_DIV2                          0x10
#define CLKM_ARM_CKCTL_ARMDIV_DIV4                          0x20
#define CLKM_ARM_CKCTL_ARMDIV_DIV8                          0x30
#define CLKM_ARM_CKCTL_DSPDIV                               (0x3 << 6)   // Prescaler from CK_GEN2 to DSP_CK
#define CLKM_ARM_CKCTL_DSPDIV_SHIFT                         6
#define CLKM_ARM_CKCTL_DSPDIV_DIV1                          0x0
#define CLKM_ARM_CKCTL_DSPDIV_DIV2                          0x40
#define CLKM_ARM_CKCTL_DSPDIV_DIV4                          0x80
#define CLKM_ARM_CKCTL_DSPDIV_DIV8                          0xC0
#define CLKM_ARM_CKCTL_TCDIV                                (0x3 << 8)   // Prescaler from CK_GEN3 to TC_CK
#define CLKM_ARM_CKCTL_TCDIV_SHIFT                          8
#define CLKM_ARM_CKCTL_TCDIV_DIV1                           0x0
#define CLKM_ARM_CKCTL_TCDIV_DIV2                           0x100
#define CLKM_ARM_CKCTL_TCDIV_DIV4                           0x200
#define CLKM_ARM_CKCTL_TCDIV_DIV8                           0x300
#define CLKM_ARM_CKCTL_DSPMMUDIV                            (0x3 << 10)  // Prescaler from CK_GEN2 to DSPMMU_CK
#define CLKM_ARM_CKCTL_DSPMMUDIV_SHIFT                      10
#define CLKM_ARM_CKCTL_ARM_TIMXO                            (1 << 12)    // Clock of the internal MPU timers (ARMTIM_CK)
#define CLKM_ARM_CKCTL_ARM_TIMXO_SHIFT                      12
#define CLKM_ARM_CKCTL_ARM_TIMXO_CLKIN                      0x0
#define CLKM_ARM_CKCTL_ARM_TIMXO_CK_GEN1                    0x1000
#define CLKM_ARM_CKCTL_EN_DSPCK                             (1 << 13)    // Turn on DSP_CK while the DSP is in reset
#define CLKM_ARM_CKCTL_EN_DSPCK_SHIFT                       13
#define CLKM_ARM_CKCTL_ARM_INTHCK_SEL                       (1 << 14)    // Clock used for ARM_INTH_CK; must stay TC_CK
#define CLKM_ARM_CKCTL_ARM_INTHCK_SEL_SHIFT                 14
#define CLKM_ARM_CKCTL_ARM_INTHCK_SEL_TC_CK                 0x0

/* MPU idle mode entry 1: idle-mode entry of each clock domain */
#define CLKM_ARM_IDLECT1                                    0x04
#define CLKM_ARM_IDLECT1_IDLWDT_ARM                         (1 << 0)     // Stop the timer/watchdog clock in MPU idle mode
#define CLKM_ARM_IDLECT1_IDLWDT_ARM_SHIFT                   0
#define CLKM_ARM_IDLECT1_IDLXORP_ARM                        (1 << 1)     // Stop the OS timer and MPUXOR_CK in MPU idle mode
#define CLKM_ARM_IDLECT1_IDLXORP_ARM_SHIFT                  1
#define CLKM_ARM_IDLECT1_IDLPER_ARM                         (1 << 2)     // Stop MPUPER_CK in MPU idle mode
#define CLKM_ARM_IDLECT1_IDLPER_ARM_SHIFT                   2
#define CLKM_ARM_IDLECT1_IDLIF_ARM                          (1 << 6)     // Stop TIPB_CK, DMA_CK and TC_CK in MPU idle mode
#define CLKM_ARM_IDLECT1_IDLIF_ARM_SHIFT                    6
#define CLKM_ARM_IDLECT1_IDLDPLL_ARM                        (1 << 7)     // Let DPLL1 enter idle mode
#define CLKM_ARM_IDLECT1_IDLDPLL_ARM_SHIFT                  7
#define CLKM_ARM_IDLECT1_IDLTIM_ARM                         (1 << 9)     // Stop the MPU timer clock in MPU idle mode
#define CLKM_ARM_IDLECT1_IDLTIM_ARM_SHIFT                   9
#define CLKM_ARM_IDLECT1_WKUP_MODE                          (1 << 10)    // Idle exit on MPU interrupt regardless of CHIP_nWAKEUP
#define CLKM_ARM_IDLECT1_WKUP_MODE_SHIFT                    10
#define CLKM_ARM_IDLECT1_SETARM_IDLE                        (1 << 11)    // Write 1 to enter MPU idle mode; cleared by reset or interrupt
#define CLKM_ARM_IDLECT1_SETARM_IDLE_SHIFT                  11

/* MPU idle mode entry 2: clock domain enables */
#define CLKM_ARM_IDLECT2                                    0x08
#define CLKM_ARM_IDLECT2_EN_WDTCK                           (1 << 0)     // Enable the timer/watchdog clock
#define CLKM_ARM_IDLECT2_EN_WDTCK_SHIFT                     0
#define CLKM_ARM_IDLECT2_EN_XORPCK                          (1 << 1)     // Enable the OS timer clock and XORP_CK
#define CLKM_ARM_IDLECT2_EN_XORPCK_SHIFT                    1
#define CLKM_ARM_IDLECT2_EN_PERCK                           (1 << 2)     // Enable MPUPER_CK
#define CLKM_ARM_IDLECT2_EN_PERCK_SHIFT                     2
#define CLKM_ARM_IDLECT2_EN_LCDCK                           (1 << 3)     // Enable the LCD controller clock
#define CLKM_ARM_IDLECT2_EN_LCDCK_SHIFT                     3
#define CLKM_ARM_IDLECT2_EN_LBCK                            (1 << 4)     // Enable the local bus clock
#define CLKM_ARM_IDLECT2_EN_LBCK_SHIFT                      4
#define CLKM_ARM_IDLECT2_EN_APICK                           (1 << 6)     // Enable the MPUI clock
#define CLKM_ARM_IDLECT2_EN_APICK_SHIFT                     6
#define CLKM_ARM_IDLECT2_EN_TIMCK                           (1 << 7)     // Enable the MPU timer clock
#define CLKM_ARM_IDLECT2_EN_TIMCK_SHIFT                     7
#define CLKM_ARM_IDLECT2_DMACK_REQ                          (1 << 8)     // DMA clock on request only
#define CLKM_ARM_IDLECT2_DMACK_REQ_SHIFT                    8
#define CLKM_ARM_IDLECT2_EN_GPIOCK                          (1 << 9)     // Enable the MPU GPIO clock
#define CLKM_ARM_IDLECT2_EN_GPIOCK_SHIFT                    9

/* MPU external wake-up: delay of an external device to restore power */
#define CLKM_ARM_EWUPCT                                     0x0C
#define CLKM_ARM_EWUPCT_EXTPW                               (0x1F << 0)  // Delay from PWRON_RESET high to the clock restart: (EXTPW +/- 1) CLKIN periods
#define CLKM_ARM_EWUPCT_EXTPW_SHIFT                         0
#define CLKM_ARM_EWUPCT_REPWR_EN                            (1 << 5)     // External power control: FLASH.RP not driven low in TC idle mode
#define CLKM_ARM_EWUPCT_REPWR_EN_SHIFT                      5

/* MPU reset control 1: software reset of the MPU and DSP */
#define CLKM_ARM_RSTCT1                                     0x10
#define CLKM_ARM_RSTCT1_ARM_RST                             (1 << 0)     // Reset the MPU; DSP_EN=0 with ARM_RST=1 is a global software reset
#define CLKM_ARM_RSTCT1_ARM_RST_SHIFT                       0
#define CLKM_ARM_RSTCT1_DSP_EN                              (1 << 1)     // Enable the DSP; 0 holds it in reset
#define CLKM_ARM_RSTCT1_DSP_EN_SHIFT                        1
#define CLKM_ARM_RSTCT1_DSP_RST                             (1 << 2)     // Release the DSP priority, EMIF configuration and MPUI reset
#define CLKM_ARM_RSTCT1_DSP_RST_SHIFT                       2
#define CLKM_ARM_RSTCT1_SW_RST                              (1 << 3)     // Reset the DSP, MPU and peripherals
#define CLKM_ARM_RSTCT1_SW_RST_SHIFT                        3

/* MPU reset control 2 */
#define CLKM_ARM_RSTCT2                                     0x14
#define CLKM_ARM_RSTCT2_PER_EN                              (1 << 0)     // Release MPUPER_nRST of the MPU TIPB peripherals
#define CLKM_ARM_RSTCT2_PER_EN_SHIFT                        0

/* MPU system status: reset flags, processor state */
#define CLKM_ARM_SYSST                                      0x18
#define CLKM_ARM_SYSST_DSP_WDRST                            (1 << 0)     // DSP timer/watchdog underflow reset; write 0 to clear
#define CLKM_ARM_SYSST_DSP_WDRST_SHIFT                      0
#define CLKM_ARM_SYSST_GLOB_SWRST                           (1 << 1)     // Global software reset requested; write 0 to clear
#define CLKM_ARM_SYSST_GLOB_SWRST_SHIFT                     1
#define CLKM_ARM_SYSST_ARM_WDRST                            (1 << 2)     // MPU timer/watchdog underflow reset; write 0 to clear
#define CLKM_ARM_SYSST_ARM_WDRST_SHIFT                      2
#define CLKM_ARM_SYSST_ARM_MCRST                            (1 << 3)     // MPU reset occurred; write 0 to clear
#define CLKM_ARM_SYSST_ARM_MCRST_SHIFT                      3
#define CLKM_ARM_SYSST_EXT_RST                              (1 << 4)     // External reset asserted; write 0 to clear
#define CLKM_ARM_SYSST_EXT_RST_SHIFT                        4
#define CLKM_ARM_SYSST_POR                                  (1 << 5)     // Power-on reset occurred; write 0 to clear
#define CLKM_ARM_SYSST_POR_SHIFT                            5
#define CLKM_ARM_SYSST_IDLE_DSP                             (1 << 6)     // DSP is in global idle
#define CLKM_ARM_SYSST_IDLE_DSP_SHIFT                       6
#define CLKM_ARM_SYSST_CLOCK_SELECT                         (0x7 << 11)  // Clocking scheme
#define CLKM_ARM_SYSST_CLOCK_SELECT_SHIFT                   11
#define CLKM_ARM_SYSST_CLOCK_SELECT_FULLY_SYNCHRONOUS       0x0
#define CLKM_ARM_SYSST_CLOCK_SELECT_SYNCHRONOUS_SCALABLE    0x1000

extern const DebugRegs ti_clkm_debug_regs;
