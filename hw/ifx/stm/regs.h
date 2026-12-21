#pragma once

#include "qemu/debug-regs.h"
#include "hw/ifx/mod-regs.h"

// STM [MOD_NUM=0000, MOD_REV=02, MOD_32BIT=C0]
// STM [MOD_NUM=0000, MOD_REV=11, MOD_32BIT=C0]
// System Timer with a 56-bit counter (see STM in TC1766 datasheet)
#define STM_IO_SIZE         0x00100000
/* Clock Control Register */
#define STM_CLC             0x00
#define STM_CLC_RMC2        (0xFF << 16)     // Additional PLL-source divider; total divisor is RMC + RMC2
#define STM_CLC_RMC2_SHIFT  16

/* Module Identifier Register */
#define STM_ID              0x08

#define STM_TIM0            0x10

#define STM_TIM1            0x14

#define STM_TIM2            0x18

#define STM_TIM3            0x1C

#define STM_TIM4            0x20

#define STM_TIM5            0x24

#define STM_TIM6            0x28

#define STM_CAP             0x2C

extern const DebugRegs ifx_stm_debug_regs;
