#pragma once

#include "qemu/debug-regs.h"

// ADSP
// Application DSP, QDSP4000: memories and control registers
#define ADSP_IO_SIZE                0x00C00014
/* Reset */
#define ADSP_RESET                  0xC00000
#define ADSP_RESET_RESET            (1 << 0)     // 0 starts the DSP
#define ADSP_RESET_RESET_SHIFT      0

/* Interrupt to the DSP after a command in the shared memory */
#define ADSP_CMD_INT                0xC00004
#define ADSP_CMD_INT_REQUEST        (1 << 0)
#define ADSP_CMD_INT_REQUEST_SHIFT  0

#define ADSP_UNKC00008              0xC00008

#define ADSP_UNKC00010              0xC00010

extern const DebugRegs qcom_adsp_debug_regs;
