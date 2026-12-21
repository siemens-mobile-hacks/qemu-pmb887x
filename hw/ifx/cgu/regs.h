#pragma once

#include "qemu/debug-regs.h"
#include "hw/ifx/mod-regs.h"

// CGU
// Clock Generation Unit
#define CGU_IO_SIZE                         0x00100000
/* Clock Generation Unit Control Register 1 (CGU_CTL1) */
#define CGU_OSC                             0xA0
#define CGU_OSC_PLL_POWER_UP                (1 << 0)         // Power up PLL
#define CGU_OSC_PLL_POWER_UP_SHIFT          0
#define CGU_OSC_PHASE1_POWER_UP             (1 << 1)         // Power up phase-shifter output 1
#define CGU_OSC_PHASE1_POWER_UP_SHIFT       1
#define CGU_OSC_PHASE2_POWER_UP             (1 << 2)         // Power up phase-shifter output 2
#define CGU_OSC_PHASE2_POWER_UP_SHIFT       2
#define CGU_OSC_PHASE3_POWER_UP             (1 << 3)         // Power up phase-shifter output 3
#define CGU_OSC_PHASE3_POWER_UP_SHIFT       3
#define CGU_OSC_PHASE4_POWER_UP             (1 << 4)         // Power up phase-shifter output 4
#define CGU_OSC_PHASE4_POWER_UP_SHIFT       4
#define CGU_OSC_PLL_BYPASS_N                (1 << 8)         // Disable PLL bypass
#define CGU_OSC_PLL_BYPASS_N_SHIFT          8
#define CGU_OSC_PHASE1_BYPASS_N             (1 << 9)         // Disable bypass for phase-shifter output 1
#define CGU_OSC_PHASE1_BYPASS_N_SHIFT       9
#define CGU_OSC_PHASE2_BYPASS_N             (1 << 10)        // Disable bypass for phase-shifter output 2
#define CGU_OSC_PHASE2_BYPASS_N_SHIFT       10
#define CGU_OSC_PHASE3_BYPASS_N             (1 << 11)        // Disable bypass for phase-shifter output 3
#define CGU_OSC_PHASE3_BYPASS_N_SHIFT       11
#define CGU_OSC_PHASE4_BYPASS_N             (1 << 12)        // Disable bypass for phase-shifter output 4
#define CGU_OSC_PHASE4_BYPASS_N_SHIFT       12
#define CGU_OSC_NDIV                        (0x3F << 16)     // PLL feedback divider (multiply by N+1)
#define CGU_OSC_NDIV_SHIFT                  16
#define CGU_OSC_MDIV                        (0xF << 24)      // PLL input divider (divide by M+1)
#define CGU_OSC_MDIV_SHIFT                  24

/* Clock Generation Unit Control Register 3 (CGU_CTL3) */
#define CGU_CON0                            0xA4
#define CGU_CON0_PHASE1_CONFIG              (0xFF << 0)      // Complete K1/K2 configuration byte for phase-shifter output 1
#define CGU_CON0_PHASE1_CONFIG_SHIFT        0
#define CGU_CON0_PHASE1_K2                  (0x7 << 0)       // Phase 1 divider denominator term, valid values 0..5
#define CGU_CON0_PHASE1_K2_SHIFT            0
#define CGU_CON0_PHASE1_K1                  (0xF << 3)       // Phase 1 divider: fPLL * 12 / (K1 * 6 + K2)
#define CGU_CON0_PHASE1_K1_SHIFT            3
#define CGU_CON0_PHASE2_CONFIG              (0xFF << 8)      // Complete K1/K2 configuration byte for phase-shifter output 2
#define CGU_CON0_PHASE2_CONFIG_SHIFT        8
#define CGU_CON0_PHASE2_K2                  (0x7 << 8)       // Phase 2 divider denominator term, valid values 0..5
#define CGU_CON0_PHASE2_K2_SHIFT            8
#define CGU_CON0_PHASE2_K1                  (0xF << 11)      // Phase 2 divider: fPLL * 12 / (K1 * 6 + K2)
#define CGU_CON0_PHASE2_K1_SHIFT            11
#define CGU_CON0_PHASE3_CONFIG              (0xFF << 16)     // Complete K1/K2 configuration byte for phase-shifter output 3
#define CGU_CON0_PHASE3_CONFIG_SHIFT        16
#define CGU_CON0_PHASE3_K2                  (0x7 << 16)      // Phase 3 divider denominator term, valid values 0..5
#define CGU_CON0_PHASE3_K2_SHIFT            16
#define CGU_CON0_PHASE3_K1                  (0xF << 19)      // Phase 3 divider: fPLL * 12 / (K1 * 6 + K2)
#define CGU_CON0_PHASE3_K1_SHIFT            19
#define CGU_CON0_PHASE4_CONFIG              (0xFFU << 24)    // Complete K1/K2 configuration byte for phase-shifter output 4
#define CGU_CON0_PHASE4_CONFIG_SHIFT        24
#define CGU_CON0_PHASE4_K2                  (0x7 << 24)      // Phase 4 divider denominator term, valid values 0..5
#define CGU_CON0_PHASE4_K2_SHIFT            24
#define CGU_CON0_PHASE4_K1                  (0xF << 27)      // Phase 4 divider: fPLL * 12 / (K1 * 6 + K2)
#define CGU_CON0_PHASE4_K1_SHIFT            27

/* Clock Generation Unit Control Register 4 (CGU_CTL4) */
#define CGU_CON1                            0xA8
#define CGU_CON1_FPI1_CLKSEL                (0x3 << 0)       // Source clock for FPI1
#define CGU_CON1_FPI1_CLKSEL_SHIFT          0
#define CGU_CON1_FPI1_CLKSEL_OSC            0x0
#define CGU_CON1_FPI1_CLKSEL_CLK32K         0x1
#define CGU_CON1_FPI1_CLKSEL_PLL_DIV_2      0x2
#define CGU_CON1_FPI1_CLKSEL_DISABLE        0x3
#define CGU_CON1_FPI1_CLKDIV                (0x3 << 4)       // FPI1 clock divider; bypassed for CLK32K
#define CGU_CON1_FPI1_CLKDIV_SHIFT          4
#define CGU_CON1_FPI1_CLKDIV_DIV1           0x0
#define CGU_CON1_FPI1_CLKDIV_DIV2           0x10
#define CGU_CON1_FPI1_CLKDIV_DIV4           0x20
#define CGU_CON1_FPI1_CLKDIV_DIV8           0x30
#define CGU_CON1_FSYS_CLKSEL                (0x3 << 16)      // Source clock for fSYS (BYPASS: fSYS=fOSC, PLL: fSYS=fPLL / 2)
#define CGU_CON1_FSYS_CLKSEL_SHIFT          16
#define CGU_CON1_FSYS_CLKSEL_BYPASS         0x0
#define CGU_CON1_FSYS_CLKSEL_PLL            0x20000
#define CGU_CON1_FSYS_CLKSEL_DISABLE        0x30000
#define CGU_CON1_AHB_CLKSEL                 (0x7 << 20)      // Source clock for fAHB
#define CGU_CON1_AHB_CLKSEL_SHIFT           20
#define CGU_CON1_AHB_CLKSEL_BYPASS          0x0
#define CGU_CON1_AHB_CLKSEL_DISABLE         0x100000
#define CGU_CON1_AHB_CLKSEL_PLL             0x200000
#define CGU_CON1_AHB_CLKSEL_PHASE1          0x300000
#define CGU_CON1_AHB_CLKSEL_PHASE2          0x400000
#define CGU_CON1_AHB_CLKSEL_PHASE3          0x500000
#define CGU_CON1_AHB_CLKSEL_PHASE4          0x600000
#define CGU_CON1_FPI2_OSC_DISABLE           (1 << 24)        // Disable the oscillator source for FPI2
#define CGU_CON1_FPI2_OSC_DISABLE_SHIFT     24
#define CGU_CON1_FPI2_CLKSEL                (1 << 25)        // Source clock for FPI2; PLL takes priority over FPI2_OSC_DISABLE
#define CGU_CON1_FPI2_CLKSEL_SHIFT          25
#define CGU_CON1_FPI2_CLKSEL_OSC            0x0
#define CGU_CON1_FPI2_CLKSEL_PLL            0x2000000
#define CGU_CON1_FPI2_CLKDIV                (0x3 << 28)      // FPI2 divider after the fixed PLL divide-by-two stage
#define CGU_CON1_FPI2_CLKDIV_SHIFT          28
#define CGU_CON1_FPI2_CLKDIV_DIV1           0x0
#define CGU_CON1_FPI2_CLKDIV_DIV2           0x10000000
#define CGU_CON1_FPI2_CLKDIV_DIV4           0x20000000
#define CGU_CON1_FPI2_CLKDIV_DIV8           0x30000000

/* Clock Generation Unit Control Register 5 (CGU_CTL5) */
#define CGU_CON2                            0xAC
#define CGU_CON2_DSP_CLKSEL                 (0x7 << 0)       // Source clock for DSP
#define CGU_CON2_DSP_CLKSEL_SHIFT           0
#define CGU_CON2_DSP_CLKSEL_OSC             0x0
#define CGU_CON2_DSP_CLKSEL_PLL             0x2
#define CGU_CON2_DSP_CLKSEL_PHASE1          0x3
#define CGU_CON2_DSP_CLKSEL_DISABLE         0x7
#define CGU_CON2_EBU_CLKSEL                 (0x7 << 4)       // Source clock for EBU
#define CGU_CON2_EBU_CLKSEL_SHIFT           4
#define CGU_CON2_EBU_CLKSEL_OSC             0x0
#define CGU_CON2_EBU_CLKSEL_DISABLE         0x10
#define CGU_CON2_EBU_CLKSEL_PLL             0x20
#define CGU_CON2_EBU_CLKSEL_PHASE1          0x30
#define CGU_CON2_EBU_CLKSEL_PHASE2          0x40
#define CGU_CON2_EBU_CLKSEL_PHASE3          0x50
#define CGU_CON2_EBU_CLKSEL_PHASE4          0x60
#define CGU_CON2_EBU_CLKSEL_AHB             0x70
#define CGU_CON2_CPU_DIV                    (0x3 << 8)       // ARM clock divider: divide fAHB by N+1
#define CGU_CON2_CPU_DIV_SHIFT              8
#define CGU_CON2_CPU_DIV_EN                 (1 << 12)        // Enable ARM clock divider
#define CGU_CON2_CPU_DIV_EN_SHIFT           12
#define CGU_CON2_AFC32K_EN                  (1 << 13)        // Enable the 32 kHz standby clock for AFC
#define CGU_CON2_AFC32K_EN_SHIFT            13
#define CGU_CON2_CLK48M_CLKSEL              (0x3 << 14)      // Source clock for CLK48M
#define CGU_CON2_CLK48M_CLKSEL_SHIFT        14
#define CGU_CON2_CLK48M_CLKSEL_OSC          0x0
#define CGU_CON2_CLK48M_CLKSEL_PHASE4       0x8000
#define CGU_CON2_CLK48M_CLKSEL_DISABLE      0xC000
#define CGU_CON2_CLKOUT0_EN                 (1 << 16)        // Enable CLKOUT0
#define CGU_CON2_CLKOUT0_EN_SHIFT           16
#define CGU_CON2_CLKOUT0_CLKDIV             (0x3 << 17)      // CLKOUT0 divider from the oscillator
#define CGU_CON2_CLKOUT0_CLKDIV_SHIFT       17
#define CGU_CON2_CLKOUT0_CLKDIV_DIV1        0x0
#define CGU_CON2_CLKOUT0_CLKDIV_DIV2        0x20000
#define CGU_CON2_CLKOUT0_CLKDIV_DIV4        0x40000
#define CGU_CON2_CLKOUT0_CLKDIV_DIV8        0x60000
#define CGU_CON2_CLKOUT1_EN                 (1 << 20)        // Enable CLKOUT1
#define CGU_CON2_CLKOUT1_EN_SHIFT           20
#define CGU_CON2_CLKOUT1_CLKDIV             (0x3 << 21)      // CLKOUT1 divider from the oscillator
#define CGU_CON2_CLKOUT1_CLKDIV_SHIFT       21
#define CGU_CON2_CLKOUT1_CLKDIV_DIV1        0x0
#define CGU_CON2_CLKOUT1_CLKDIV_DIV2        0x200000
#define CGU_CON2_CLKOUT1_CLKDIV_DIV4        0x400000
#define CGU_CON2_CLKOUT1_CLKDIV_DIV8        0x600000
#define CGU_CON2_CLK32K_EN                  (1 << 24)        // Enable external 32 kHz clock output
#define CGU_CON2_CLK32K_EN_SHIFT            24
#define CGU_CON2_MS_CLKSEL                  (0x3 << 28)      // Source clock for the mixed-signal domain (CLK_MS_O)
#define CGU_CON2_MS_CLKSEL_SHIFT            28
#define CGU_CON2_MS_CLKSEL_CLK_IN           0x0
#define CGU_CON2_MS_CLKSEL_DISABLE_01       0x10000000
#define CGU_CON2_MS_CLKSEL_PLL              0x20000000
#define CGU_CON2_MS_CLKSEL_DISABLE_11       0x30000000

/* PLL Status Register */
#define CGU_STAT                            0xB0
#define CGU_STAT_DSP_CLK                    (1 << 9)         // DSP core is active (not idle)
#define CGU_STAT_DSP_CLK_SHIFT              9
#define CGU_STAT_LOCK                       (1 << 13)        // PLL lock status
#define CGU_STAT_LOCK_SHIFT                 13

/* Clock Generation Unit Control Register 6 (CGU_CTL6); absent on PMB8870 and PMB8875 */
#define CGU_CON3                            0xB4
#define CGU_CON3_AHB_PER_CLKSEL             (0x3 << 0)       // Source clock for AHB_PER
#define CGU_CON3_AHB_PER_CLKSEL_SHIFT       0
#define CGU_CON3_AHB_PER_CLKSEL_OSC         0x0
#define CGU_CON3_AHB_PER_CLKSEL_CLK32K      0x1
#define CGU_CON3_AHB_PER_CLKSEL_PLL_DIV_2   0x2
#define CGU_CON3_AHB_PER_CLKSEL_DISABLE     0x3
#define CGU_CON3_AHB_PER_CLKDIV             (0x3 << 4)       // AHB_PER clock divider; bypassed for CLK32K
#define CGU_CON3_AHB_PER_CLKDIV_SHIFT       4
#define CGU_CON3_AHB_PER_CLKDIV_DIV1        0x0
#define CGU_CON3_AHB_PER_CLKDIV_DIV2        0x10
#define CGU_CON3_AHB_PER_CLKDIV_DIV4        0x20
#define CGU_CON3_AHB_PER_CLKDIV_DIV8        0x30
#define CGU_CON3_MMCI_CLKSEL                (0x3 << 8)       // Source clock for MMCI
#define CGU_CON3_MMCI_CLKSEL_SHIFT          8
#define CGU_CON3_MMCI_CLKSEL_OSC            0x0
#define CGU_CON3_MMCI_CLKSEL_CLK32K         0x100
#define CGU_CON3_MMCI_CLKSEL_PHASE4         0x200
#define CGU_CON3_MMCI_CLKSEL_DISABLE        0x300
#define CGU_CON3_MMCI_CLKDIV                (0x3 << 12)      // MMCI clock divider
#define CGU_CON3_MMCI_CLKDIV_SHIFT          12
#define CGU_CON3_MMCI_CLKDIV_DIV1           0x0
#define CGU_CON3_MMCI_CLKDIV_DIV2           0x1000
#define CGU_CON3_MMCI_CLKDIV_DIV4           0x2000
#define CGU_CON3_MMCI_CLKDIV_DIV8           0x3000
#define CGU_CON3_CLKOUT2_EN                 (1 << 16)        // Enable CLKOUT2
#define CGU_CON3_CLKOUT2_EN_SHIFT           16
#define CGU_CON3_CLKOUT2_CLKDIV             (0x3 << 20)      // CLKOUT2 divider from phase 4
#define CGU_CON3_CLKOUT2_CLKDIV_SHIFT       20
#define CGU_CON3_CLKOUT2_CLKDIV_DIV1        0x0
#define CGU_CON3_CLKOUT2_CLKDIV_DIV2        0x100000
#define CGU_CON3_CLKOUT2_CLKDIV_DIV4        0x200000
#define CGU_CON3_CLKOUT2_CLKDIV_DIV8        0x300000
#define CGU_CON3_CLK48M_CLKDIV              (0x3 << 24)      // CLK48M divider
#define CGU_CON3_CLK48M_CLKDIV_SHIFT        24
#define CGU_CON3_CLK48M_CLKDIV_DIV1         0x0
#define CGU_CON3_CLK48M_CLKDIV_DIV2         0x1000000
#define CGU_CON3_CLK48M_CLKDIV_DIV4         0x2000000
#define CGU_CON3_CLK48M_CLKDIV_DIV8         0x3000000
#define CGU_CON3_DMA_CLK_DISABLE            (1 << 28)        // Disable the 104 MHz DMA clock when set
#define CGU_CON3_DMA_CLK_DISABLE_SHIFT      28

/* Service Request Control Register */
#define CGU_SRC                             0xCC

extern const DebugRegs ifx_cgu_debug_regs;
