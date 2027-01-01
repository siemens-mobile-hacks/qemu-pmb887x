#pragma once

#include "qemu/debug-regs.h"

// DSP_CLKM
// DSP clock/reset/power mode control registers (SPRU678A section 4, Tables 17-23)
#define DSP_CLKM_IO_SIZE                                        0x00000100
/* DSP clock control: DSP_GPIO_CK and DSPTIM_CK frequency */
#define DSP_CLKM_DSP_CKCTL                                      0x00
#define DSP_CLKM_DSP_CKCTL_GPIODIV                              (0x3 << 5)   // Prescaler from CK_GEN2 to DSP_GPIO_CK
#define DSP_CLKM_DSP_CKCTL_GPIODIV_SHIFT                        5
#define DSP_CLKM_DSP_CKCTL_GPIODIV_DIV1                         0x0
#define DSP_CLKM_DSP_CKCTL_GPIODIV_DIV2                         0x20
#define DSP_CLKM_DSP_CKCTL_GPIODIV_DIV4                         0x40
#define DSP_CLKM_DSP_CKCTL_GPIODIV_DIV8                         0x60
#define DSP_CLKM_DSP_CKCTL_GPIOXO                               (1 << 7)     // Clock of the DSP GPIO (DSP_GPIO_CK)
#define DSP_CLKM_DSP_CKCTL_GPIOXO_SHIFT                         7
#define DSP_CLKM_DSP_CKCTL_GPIOXO_CLKIN                         0x0
#define DSP_CLKM_DSP_CKCTL_GPIOXO_CK_GEN2                       0x80
#define DSP_CLKM_DSP_CKCTL_TIMXO                                (1 << 8)     // Clock of the DSP timers (DSPTIM_CK)
#define DSP_CLKM_DSP_CKCTL_TIMXO_SHIFT                          8
#define DSP_CLKM_DSP_CKCTL_TIMXO_CLKIN                          0x0
#define DSP_CLKM_DSP_CKCTL_TIMXO_CK_GEN2_DIV2                   0x100

/* DSP idle mode entry 1: idle-mode entry of each clock domain */
#define DSP_CLKM_DSP_IDLECT1                                    0x04
#define DSP_CLKM_DSP_IDLECT1_IDLWDT_DSP                         (1 << 0)     // Stop the DSP timer/watchdog clock in DSP idle mode; never stopped in watchdog mode
#define DSP_CLKM_DSP_IDLECT1_IDLWDT_DSP_SHIFT                   0
#define DSP_CLKM_DSP_IDLECT1_IDLXORP_DSP                        (1 << 1)     // Stop DSPXOR_CK in DSP idle mode
#define DSP_CLKM_DSP_IDLECT1_IDLXORP_DSP_SHIFT                  1
#define DSP_CLKM_DSP_IDLECT1_IDLTIM_DSP                         (1 << 8)     // Stop DSPTIM_CK in DSP idle mode
#define DSP_CLKM_DSP_IDLECT1_IDLTIM_DSP_SHIFT                   8

/* DSP idle mode entry 2: clock domain enables */
#define DSP_CLKM_DSP_IDLECT2                                    0x08
#define DSP_CLKM_DSP_IDLECT2_EN_WDTCK                           (1 << 0)     // Enable DSPWDT_CK
#define DSP_CLKM_DSP_IDLECT2_EN_WDTCK_SHIFT                     0
#define DSP_CLKM_DSP_IDLECT2_EN_XORPCK                          (1 << 1)     // Enable DSPXOR_CK
#define DSP_CLKM_DSP_IDLECT2_EN_XORPCK_SHIFT                    1
#define DSP_CLKM_DSP_IDLECT2_EN_GPIOCK                          (1 << 4)     // Enable GPIO_CK; clear before sleep modes
#define DSP_CLKM_DSP_IDLECT2_EN_GPIOCK_SHIFT                    4
#define DSP_CLKM_DSP_IDLECT2_EN_TIMCK                           (1 << 5)     // Enable DSPTIM_CK
#define DSP_CLKM_DSP_IDLECT2_EN_TIMCK_SHIFT                     5

/* DSP reset control 2 */
#define DSP_CLKM_DSP_RSTCT2                                     0x14
#define DSP_CLKM_DSP_RSTCT2_PER_EN                              (1 << 0)     // Release DSPPER_nRST of the DSP peripherals
#define DSP_CLKM_DSP_RSTCT2_PER_EN_SHIFT                        0

/* DSP system status: reset flags, processor state */
#define DSP_CLKM_DSP_SYSST                                      0x18
#define DSP_CLKM_DSP_SYSST_DSP_WDRST                            (1 << 0)     // DSP timer/watchdog underflow reset; write 0 to clear
#define DSP_CLKM_DSP_SYSST_DSP_WDRST_SHIFT                      0
#define DSP_CLKM_DSP_SYSST_GLOB_SWRST                           (1 << 1)     // Global software reset requested; write 0 to clear
#define DSP_CLKM_DSP_SYSST_GLOB_SWRST_SHIFT                     1
#define DSP_CLKM_DSP_SYSST_ARM_WDRST                            (1 << 2)     // MPU timer/watchdog underflow reset; write 0 to clear
#define DSP_CLKM_DSP_SYSST_ARM_WDRST_SHIFT                      2
#define DSP_CLKM_DSP_SYSST_DSP_ARM_RST                          (1 << 3)     // Hold the MPU in reset; testing and debugging only
#define DSP_CLKM_DSP_SYSST_DSP_ARM_RST_SHIFT                    3
#define DSP_CLKM_DSP_SYSST_EXT_RST                              (1 << 4)     // External reset asserted; write 0 to clear
#define DSP_CLKM_DSP_SYSST_EXT_RST_SHIFT                        4
#define DSP_CLKM_DSP_SYSST_POR                                  (1 << 5)     // Power-on reset occurred; write 0 to clear
#define DSP_CLKM_DSP_SYSST_POR_SHIFT                            5
#define DSP_CLKM_DSP_SYSST_IDLE_ARM                             (1 << 6)     // MPU is in idle state
#define DSP_CLKM_DSP_SYSST_IDLE_ARM_SHIFT                       6
#define DSP_CLKM_DSP_SYSST_CLOCK_SELECT                         (0x7 << 11)  // Clocking scheme
#define DSP_CLKM_DSP_SYSST_CLOCK_SELECT_SHIFT                   11
#define DSP_CLKM_DSP_SYSST_CLOCK_SELECT_FULLY_SYNCHRONOUS       0x0
#define DSP_CLKM_DSP_SYSST_CLOCK_SELECT_SYNCHRONOUS_SCALABLE    0x1000

extern const DebugRegs ti_dsp_clkm_debug_regs;
