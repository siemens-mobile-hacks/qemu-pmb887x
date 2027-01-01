#pragma once

#include "qemu/debug-regs.h"

// MAILBOX
// ATI Imageon media DSP mailbox words, shared by the host and the DSP (host 0x1020/0x1220, DSP 0x9FFFFF20)
#define MAILBOX_IO_SIZE             0x00000020
/* Plain 32-bit storage; the firmware passes shared block addresses and message masks here */
#define MAILBOX_MAILBOX0            0x00
#define MAILBOX_MAILBOX1            0x04
#define MAILBOX_MAILBOX2            0x08
#define MAILBOX_MAILBOX3            0x0C
#define MAILBOX_MAILBOX4            0x10
#define MAILBOX_MAILBOX5            0x14
#define MAILBOX_MAILBOX6            0x18
#define MAILBOX_MAILBOX7            0x1C
#define MAILBOX_MAILBOX_DATA        (0xFFFFFFFFU << 0)
#define MAILBOX_MAILBOX_DATA_SHIFT  0

extern const DebugRegs ati_dsp_mailbox_debug_regs;
