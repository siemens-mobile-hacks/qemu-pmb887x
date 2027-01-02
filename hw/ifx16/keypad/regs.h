#pragma once

#include "qemu/debug-regs.h"
#include "hw/ifx/mod16-regs.h"

// KEYPAD [MOD_NUM=00A8, MOD_REV=01, MOD_32BIT=00]
// KEYPAD [MOD_NUM=00A8, MOD_REV=02, MOD_32BIT=00]
// KEYPAD [MOD_NUM=00A8, MOD_REV=03, MOD_32BIT=00]
// Keypad interface
#define KEYPAD_IO_SIZE                  0x00000012
/* Module identification */
#define KEYPAD_ID                       0x08

/* Keypad input */
#define KEYPAD_KBDINP                   0x0A
#define KEYPAD_KBDINP_KYIN              (0x1F << 0)  // Input lines; line 4 exists only in the 5x5 mode
#define KEYPAD_KBDINP_KYIN_SHIFT        0

/* Keypad output */
#define KEYPAD_KBDOUT                   0x0C
#define KEYPAD_KBDOUT_KYOUT             (0x3F << 0)  // Output lines
#define KEYPAD_KBDOUT_KYOUT_SHIFT       0

/* Keypad control */
#define KEYPAD_KPCTRL                   0x0E
#define KEYPAD_KPCTRL_MODE_SEL          (1 << 0)     // Matrix size
#define KEYPAD_KPCTRL_MODE_SEL_SHIFT    0
#define KEYPAD_KPCTRL_MODE_SEL_4X6      0x0
#define KEYPAD_KPCTRL_MODE_SEL_5X5      0x1

extern const DebugRegs c166_keypad_debug_regs;
