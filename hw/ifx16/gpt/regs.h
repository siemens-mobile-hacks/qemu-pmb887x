#pragma once

#include "qemu/debug-regs.h"

// GPT
// General purpose timer block GPT1 of the C166 family (C166S V1, GPT12E)
#define GPT_IO_SIZE                 0x00000006
/* Core timer T3 */
#define GPT_T3                      0x00

/* Core timer T3 control */
#define GPT_T3CON                   0x02
#define GPT_T3CON_T3I               (0x7 << 0)   // Input selection: prescaler in timer mode
#define GPT_T3CON_T3I_SHIFT         0
#define GPT_T3CON_T3M               (0x7 << 3)   // Mode
#define GPT_T3CON_T3M_SHIFT         3
#define GPT_T3CON_T3M_TIMER         0x0
#define GPT_T3CON_T3M_COUNTER       0x8
#define GPT_T3CON_T3M_GATED_LOW     0x10
#define GPT_T3CON_T3M_GATED_HIGH    0x18
#define GPT_T3CON_T3M_INCREMENTAL   0x30
#define GPT_T3CON_T3R               (1 << 6)     // Run
#define GPT_T3CON_T3R_SHIFT         6
#define GPT_T3CON_T3UD              (1 << 7)     // Count down
#define GPT_T3CON_T3UD_SHIFT        7
#define GPT_T3CON_T3UDE             (1 << 8)     // External direction control
#define GPT_T3CON_T3UDE_SHIFT       8
#define GPT_T3CON_T3OE              (1 << 9)     // Output enable
#define GPT_T3CON_T3OE_SHIFT        9
#define GPT_T3CON_T3OTL             (1 << 10)    // Output toggle latch
#define GPT_T3CON_T3OTL_SHIFT       10
#define GPT_T3CON_BPS1              (0x3 << 11)  // Prescaler of the timer block GPT1
#define GPT_T3CON_BPS1_SHIFT        11
#define GPT_T3CON_T3EDGE            (1 << 13)    // Edge detected
#define GPT_T3CON_T3EDGE_SHIFT      13
#define GPT_T3CON_T3CHDIR           (1 << 14)    // Direction changed
#define GPT_T3CON_T3CHDIR_SHIFT     14
#define GPT_T3CON_T3RDIR            (1 << 15)    // Direction
#define GPT_T3CON_T3RDIR_SHIFT      15

extern const DebugRegs c166_gpt_debug_regs;
