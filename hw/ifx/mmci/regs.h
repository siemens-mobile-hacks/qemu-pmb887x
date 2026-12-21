#pragma once

#include "qemu/debug-regs.h"
#include "hw/ifx/mod-regs.h"

// MMCI [MOD_NUM=F041, MOD_REV=22, MOD_32BIT=C0]
// Module wrapper for AMBA PL180 (MMC/SD controller)
#define MMCI_IO_SIZE        0x0000000C
#define MMCI_KERNEL_BASE    0x1000
#define MMCI_KERNEL_SIZE    0x7000

/* Clock Control Register */
#define MMCI_CLC            0x00

/* Module Identifier Register */
#define MMCI_ID             0x08

extern const DebugRegs ifx_mmci_debug_regs;
