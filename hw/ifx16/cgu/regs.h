#pragma once

#include "qemu/debug-regs.h"

// CGU
// Clock generation unit of the PMB7850
#define CGU_IO_SIZE             0x00000020
/* Module identification */
#define CGU_ID                  0x08
#define CGU_ID_REV              (0xFF << 0)  // Module revision
#define CGU_ID_REV_SHIFT        0
#define CGU_ID_NUMBER           (0xFF << 8)  // Module number
#define CGU_ID_NUMBER_SHIFT     8

/* Core clock */
#define CGU_CORE_CLK            0x10
#define CGU_CORE_CLK_DIV        (0x7 << 8)   // Divider
#define CGU_CORE_CLK_DIV_SHIFT  8
#define CGU_CORE_CLK_DIV_DIV1   0x0
#define CGU_CORE_CLK_DIV_DIV2   0x100

/* Module clocks */
#define CGU_MOD_CLK             0x1A
#define CGU_MOD_CLK_ASC0        (0x3 << 0)   // Clock of the ASC0
#define CGU_MOD_CLK_ASC0_SHIFT  0
#define CGU_MOD_CLK_ASC0_DIV2   0x0
#define CGU_MOD_CLK_ASC0_DIV1   0x1
#define CGU_MOD_CLK_SSC         (0x3 << 4)   // Clock of the SSC
#define CGU_MOD_CLK_SSC_SHIFT   4
#define CGU_MOD_CLK_GPT         (1 << 9)     // Clock of the GPT
#define CGU_MOD_CLK_GPT_SHIFT   9
#define CGU_MOD_CLK_GPT_DIV4    0x0
#define CGU_MOD_CLK_GPT_DIV1    0x200

extern const DebugRegs c166_cgu_debug_regs;
