#pragma once

#include "qemu/debug-regs.h"

// DPLL
// DPLL control (SPRU678A section 4.1, Table 24)
#define DPLL_IO_SIZE                    0x00000100
/* DPLL control */
#define DPLL_CTL_REG                    0x00
#define DPLL_CTL_REG_LOCK               (1 << 0)     // DPLL is in lock mode
#define DPLL_CTL_REG_LOCK_SHIFT         0
#define DPLL_CTL_REG_BREAKLN            (1 << 1)     // 0: the DPLL has lost the lock
#define DPLL_CTL_REG_BREAKLN_SHIFT      1
#define DPLL_CTL_REG_BYPASS_DIV         (0x3 << 2)   // CLKOUT divider in bypass mode
#define DPLL_CTL_REG_BYPASS_DIV_SHIFT   2
#define DPLL_CTL_REG_BYPASS_DIV_DIV1    0x0
#define DPLL_CTL_REG_BYPASS_DIV_DIV2    0x4
#define DPLL_CTL_REG_BYPASS_DIV_DIV4    0x8
#define DPLL_CTL_REG_PLL_ENABLE         (1 << 4)     // Request lock mode; 0 switches to bypass mode
#define DPLL_CTL_REG_PLL_ENABLE_SHIFT   4
#define DPLL_CTL_REG_PLL_DIV            (0x3 << 5)   // Divide value
#define DPLL_CTL_REG_PLL_DIV_SHIFT      5
#define DPLL_CTL_REG_PLL_DIV_DIV1       0x0
#define DPLL_CTL_REG_PLL_DIV_DIV2       0x20
#define DPLL_CTL_REG_PLL_DIV_DIV3       0x40
#define DPLL_CTL_REG_PLL_DIV_DIV4       0x60
#define DPLL_CTL_REG_PLL_MULT           (0x1F << 7)  // Multiply value; 0 or 1 gives a divided CLKREF without synthesis
#define DPLL_CTL_REG_PLL_MULT_SHIFT     7
#define DPLL_CTL_REG_IOB                (1 << 13)    // Initialize on break: return to bypass mode and relock when the lock is lost
#define DPLL_CTL_REG_IOB_SHIFT          13

extern const DebugRegs ti_dpll_debug_regs;
