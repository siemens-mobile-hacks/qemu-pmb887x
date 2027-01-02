#pragma once

#include "qemu/debug-regs.h"
#include "hw/ifx/mod16-regs.h"

// CGU [MOD_NUM=00AE, MOD_REV=01, MOD_32BIT=00]
// Clock generation unit
#define CGU_IO_SIZE                     0x00000040
/* Module identification */
#define CGU_ID                          0x08

/* Core clock */
#define CGU_CORE_CLK                    0x10
#define CGU_CORE_CLK_PLL_ENABLE         (1 << 0)     // Enable the PLL
#define CGU_CORE_CLK_PLL_ENABLE_SHIFT   0
#define CGU_CORE_CLK_DSP_PLL            (1 << 1)     // Clock the DSP from the PLL
#define CGU_CORE_CLK_DSP_PLL_SHIFT      1
#define CGU_CORE_CLK_DIV                (0x7 << 8)   // Divider
#define CGU_CORE_CLK_DIV_SHIFT          8
#define CGU_CORE_CLK_DIV_DIV1           0x0
#define CGU_CORE_CLK_DIV_DIV2           0x100
#define CGU_CORE_CLK_MODULE_CLK         (1 << 15)    // Clock of the modules outside the DSP and input of the PLL
#define CGU_CORE_CLK_MODULE_CLK_SHIFT   15
#define CGU_CORE_CLK_MODULE_CLK_DIV2    0x0
#define CGU_CORE_CLK_MODULE_CLK_DIV1    0x8000

/* Clock requests */
#define CGU_CLK_REQ                     0x14
#define CGU_CLK_REQ_AFE                 (1 << 0)     // Request of the clock of the voice front end
#define CGU_CLK_REQ_AFE_SHIFT           0
#define CGU_CLK_REQ_BASEBAND            (1 << 1)     // Request of the clock of the baseband receiver
#define CGU_CLK_REQ_BASEBAND_SHIFT      1
#define CGU_CLK_REQ_DSP                 (1 << 2)     // Request of the DSP clock
#define CGU_CLK_REQ_DSP_SHIFT           2

/* Clock status */
#define CGU_CLK_STAT                    0x18
#define CGU_CLK_STAT_AFE                (1 << 0)     // The clock of the voice front end is requested
#define CGU_CLK_STAT_AFE_SHIFT          0
#define CGU_CLK_STAT_BASEBAND           (1 << 1)     // The clock of the baseband receiver is requested
#define CGU_CLK_STAT_BASEBAND_SHIFT     1
#define CGU_CLK_STAT_DSP                (1 << 2)     // The DSP clock is requested
#define CGU_CLK_STAT_DSP_SHIFT          2

/* Module clocks */
#define CGU_MOD_CLK                     0x1A
#define CGU_MOD_CLK_ASC0                (0x3 << 0)   // Clock of the ASC0
#define CGU_MOD_CLK_ASC0_SHIFT          0
#define CGU_MOD_CLK_ASC0_DIV2           0x0
#define CGU_MOD_CLK_ASC0_DIV1           0x1
#define CGU_MOD_CLK_SSC                 (0x3 << 4)   // Clock of the SSC
#define CGU_MOD_CLK_SSC_SHIFT           4
#define CGU_MOD_CLK_SSC_DIV2            0x0
#define CGU_MOD_CLK_SSC_DIV1_01         0x10
#define CGU_MOD_CLK_SSC_DIV1_10         0x20
#define CGU_MOD_CLK_SSC_DIV1_11         0x30
#define CGU_MOD_CLK_CAPCOM              (0x3 << 6)   // Clock of the CAPCOM1 and the CAPCOM2
#define CGU_MOD_CLK_CAPCOM_SHIFT        6
#define CGU_MOD_CLK_CAPCOM_DIV4         0x0
#define CGU_MOD_CLK_CAPCOM_DIV2         0x40
#define CGU_MOD_CLK_CAPCOM_DIV1_10      0x80
#define CGU_MOD_CLK_CAPCOM_DIV1_11      0xC0
#define CGU_MOD_CLK_GPT                 (1 << 9)     // Clock of the GPT
#define CGU_MOD_CLK_GPT_SHIFT           9
#define CGU_MOD_CLK_GPT_DIV4            0x0
#define CGU_MOD_CLK_GPT_DIV1            0x200

/* DSP control */
#define CGU_DSP_CTRL                    0x20
#define CGU_DSP_CTRL_RESET              (1 << 0)     // DSP reset
#define CGU_DSP_CTRL_RESET_SHIFT        0
#define CGU_DSP_CTRL_DIV2               (1 << 15)    // Divide the clock of the DSP core by 2 and the clock of the DSP modules by 1.5
#define CGU_DSP_CTRL_DIV2_SHIFT         15

extern const DebugRegs c166_cgu_debug_regs;
