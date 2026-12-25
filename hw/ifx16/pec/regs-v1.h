#pragma once

#include "qemu/debug-regs.h"

// PECv1
// Peripheral event controller of the C166 and C167
#define PECv1_IO_SIZE           0x00010000
/* Channel control */
#define PECv1_PECC0             0xFEC0
#define PECv1_PECC1             0xFEC2
#define PECv1_PECC2             0xFEC4
#define PECv1_PECC3             0xFEC6
#define PECv1_PECC4             0xFEC8
#define PECv1_PECC5             0xFECA
#define PECv1_PECC6             0xFECC
#define PECv1_PECC7             0xFECE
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
