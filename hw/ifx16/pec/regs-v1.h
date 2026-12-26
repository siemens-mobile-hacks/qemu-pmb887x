#pragma once

#include "qemu/debug-regs.h"

// PECv1
// Peripheral event controller of the C166 and C167
#define PECv1_IO_SIZE           0x00000012
/* Channel control */
#define PECv1_PECC0             0x00
#define PECv1_PECC1             0x02
#define PECv1_PECC2             0x04
#define PECv1_PECC3             0x06
#define PECv1_PECC4             0x08
#define PECv1_PECC5             0x0A
#define PECv1_PECC6             0x0C
#define PECv1_PECC7             0x0E
#define PECv1_PECC_COUNT        (0xFF << 0)  // Transfer count
#define PECv1_PECC_COUNT_SHIFT  0
#define PECv1_PECC_BWT          (1 << 8)     // Byte transfer
#define PECv1_PECC_BWT_SHIFT    8
#define PECv1_PECC_INC          (0x3 << 9)   // Pointer increment
#define PECv1_PECC_INC_SHIFT    9
#define PECv1_PECC_INC_NONE     0x0
#define PECv1_PECC_INC_DST      0x200
#define PECv1_PECC_INC_SRC      0x400

extern const DebugRegs c166_pecv1_debug_regs;
