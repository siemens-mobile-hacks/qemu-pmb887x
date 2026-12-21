#pragma once

#include "qemu/debug-regs.h"
#include "hw/ifx/mod-regs.h"

// AFC [MOD_NUM=F004, MOD_REV=00, MOD_32BIT=C0]
// AFC [MOD_NUM=F004, MOD_REV=11, MOD_32BIT=C0]
// Automatic Frequency Correction
#define AFC_IO_SIZE             0x00100000
/* Clock Control Register */
#define AFC_CLC                 0x00

/* Module Identifier Register */
#define AFC_ID                  0x08

/* AFC Reference Value Register */
#define AFC_AFCVAL              0x10
#define AFC_AFCVAL_AFC          (0x7FFF << 0)    // Pulse Number Modulation Reference Value
#define AFC_AFCVAL_AFC_SHIFT    0
#define AFC_AFCVAL_ENAFC        (1 << 15)        // AFC Output Enable
#define AFC_AFCVAL_ENAFC_SHIFT  15

extern const DebugRegs ifx_afc_debug_regs;
