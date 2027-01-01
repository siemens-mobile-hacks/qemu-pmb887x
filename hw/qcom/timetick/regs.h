#pragma once

#include "qemu/debug-regs.h"

// TIMETICK
// 40-bit counter of the 32768 Hz clock; the module name is descriptive
#define TIMETICK_IO_SIZE                0x0000000A
/* Bits 15:0 of the count */
#define TIMETICK_COUNT_LO               0x02

/* Bits 31:16 of the count */
#define TIMETICK_COUNT_MID              0x04

/* Bits 39:32 of the count */
#define TIMETICK_COUNT_HI               0x06
#define TIMETICK_COUNT_HI_VALUE         (0xFF << 0)
#define TIMETICK_COUNT_HI_VALUE_SHIFT   0

extern const DebugRegs qcom_timetick_debug_regs;
