#pragma once

#include "qemu/debug-regs.h"
#include "hw/ifx/mod-regs.h"

// KEYPAD [MOD_NUM=F046, MOD_REV=00, MOD_32BIT=C0]
// KEYPAD [MOD_NUM=F046, MOD_REV=21, MOD_32BIT=C0]
// Keypad scanner module
#define KEYPAD_IO_SIZE                      0x00100000
/* Module Identifier Register */
#define KEYPAD_ID                           0x08

/* Keypad Control Register */
#define KEYPAD_CON                          0x10
#define KEYPAD_CON_NEXT_REPEAT_DELAY        (0xF << 0)           // Delay between repeated key events in 10 ms units, encoded as N - 1
#define KEYPAD_CON_NEXT_REPEAT_DELAY_SHIFT  0
#define KEYPAD_CON_FIRST_REPEAT_DELAY       (0xFF << 8)          // Delay before the first repeated key event in 10 ms units
#define KEYPAD_CON_FIRST_REPEAT_DELAY_SHIFT 8

/* Captured Key Matrix State Register */
#define KEYPAD_PORT0                        0x18
#define KEYPAD_PORT1                        0x1C
#define KEYPAD_PORT2                        0x20
#define KEYPAD_PORT_STATE                   (0xFFFFFFFFU << 0)   // Four output rows of eight active-low input states
#define KEYPAD_PORT_STATE_SHIFT             0

/* Keypad Internal Status Register */
#define KEYPAD_ISR                          0x24
#define KEYPAD_ISR_FSM_STATE0               (1 << 0)             // Keypad state machine state bit 0
#define KEYPAD_ISR_FSM_STATE0_SHIFT         0
#define KEYPAD_ISR_FSM_STATE1               (1 << 1)             // Keypad state machine state bit 1
#define KEYPAD_ISR_FSM_STATE1_SHIFT         1
#define KEYPAD_ISR_INT0                     (1 << 2)             // Internal interrupt condition 0
#define KEYPAD_ISR_INT0_SHIFT               2
#define KEYPAD_ISR_INT1                     (1 << 3)             // Internal interrupt condition 1
#define KEYPAD_ISR_INT1_SHIFT               3
#define KEYPAD_ISR_INT2                     (1 << 4)             // Internal interrupt condition 2
#define KEYPAD_ISR_INT2_SHIFT               4
#define KEYPAD_ISR_INT3                     (1 << 5)             // Internal interrupt condition 3
#define KEYPAD_ISR_INT3_SHIFT               5
#define KEYPAD_ISR_KEY_PRESSED              (1 << 6)             // At least one key is pressed
#define KEYPAD_ISR_KEY_PRESSED_SHIFT        6

/* Key press interrupt service request */
#define KEYPAD_INT0_SRC                     0xF0

/* Key repeat interrupt service request */
#define KEYPAD_INT1_SRC                     0xF4

/* Internal interrupt 2 service request */
#define KEYPAD_INT2_SRC                     0xF8

/* Key release interrupt service request */
#define KEYPAD_INT3_SRC                     0xFC

extern const DebugRegs ifx_keypad_debug_regs;
