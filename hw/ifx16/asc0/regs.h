#pragma once

#include "qemu/debug-regs.h"

// ASC0
// Asynchronous/synchronous serial interface of the C166 family (C167CR ASC0)
#define ASC0_IO_SIZE                0x00000004
/* Transmit buffer */
#define ASC0_TBUF                   0x00
#define ASC0_TBUF_TD_VALUE          (0x1FF << 0)     // Transmit data
#define ASC0_TBUF_TD_VALUE_SHIFT    0

extern const DebugRegs c166_asc0_debug_regs;
