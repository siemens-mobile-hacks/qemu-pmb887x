#pragma once

#include "qemu/debug-regs.h"

// GPT
// General purpose timer unit GPT12E: block GPT1 with T2-T4, block GPT2 with T5, T6 and CAPREL
#define GPT_IO_SIZE                     0x00010000
/* Module identification */
#define GPT_ID                          0xF0C4
#define GPT_ID_REV                      (0xFF << 0)  // Module revision
#define GPT_ID_REV_SHIFT                0
#define GPT_ID_NUMBER                   (0xFF << 8)  // Module number
#define GPT_ID_NUMBER_SHIFT             8

/* Auxiliary timer T2 */
#define GPT_T2                          0xF0C6

/* Core timer T3 */
#define GPT_T3                          0xF0C8

/* Auxiliary timer T4 */
#define GPT_T4                          0xF0CA

/* Auxiliary timer T5 */
#define GPT_T5                          0xF0CC

/* Core timer T6 */
#define GPT_T6                          0xF0CE

/* Capture/reload value of the block GPT2 */
#define GPT_CAPREL                      0xF0D0

/* Port input selection */
#define GPT_PISEL                       0xF0D2
#define GPT_PISEL_T2INIS                (1 << 0)     // T2 count input
#define GPT_PISEL_T2INIS_SHIFT          0
#define GPT_PISEL_T3INIS                (1 << 1)     // T3 count input
#define GPT_PISEL_T3INIS_SHIFT          1
#define GPT_PISEL_T4INIS                (1 << 2)     // T4 count input
#define GPT_PISEL_T4INIS_SHIFT          2
#define GPT_PISEL_T2EUDIS               (1 << 3)     // T2 direction input
#define GPT_PISEL_T2EUDIS_SHIFT         3
#define GPT_PISEL_T3EUDIS               (1 << 4)     // T3 direction input
#define GPT_PISEL_T3EUDIS_SHIFT         4
#define GPT_PISEL_T4EUDIS               (1 << 5)     // T4 direction input
#define GPT_PISEL_T4EUDIS_SHIFT         5
#define GPT_PISEL_T5INIS                (1 << 6)     // T5 count input
#define GPT_PISEL_T5INIS_SHIFT          6
#define GPT_PISEL_T6INIS                (1 << 7)     // T6 count input
#define GPT_PISEL_T6INIS_SHIFT          7
#define GPT_PISEL_CAPINIS               (1 << 8)     // CAPREL capture input
#define GPT_PISEL_CAPINIS_SHIFT         8
#define GPT_PISEL_T5EUDIS               (1 << 9)     // T5 direction input
#define GPT_PISEL_T5EUDIS_SHIFT         9
#define GPT_PISEL_T6EUDIS               (1 << 10)    // T6 direction input
#define GPT_PISEL_T6EUDIS_SHIFT         10

/* Auxiliary timer T2 control */
#define GPT_T2CON                       0xFFB0
#define GPT_T2CON_T2I                   (0x7 << 0)   // Input selection: prescaler in timer mode
#define GPT_T2CON_T2I_SHIFT             0
#define GPT_T2CON_T2M                   (0x7 << 3)   // Mode
#define GPT_T2CON_T2M_SHIFT             3
#define GPT_T2CON_T2M_TIMER             0x0
#define GPT_T2CON_T2M_COUNTER           0x8
#define GPT_T2CON_T2M_GATED_LOW         0x10
#define GPT_T2CON_T2M_GATED_HIGH        0x18
#define GPT_T2CON_T2M_RELOAD            0x20
#define GPT_T2CON_T2M_CAPTURE           0x28
#define GPT_T2CON_T2M_INCREMENTAL       0x30
#define GPT_T2CON_T2M_INCREMENTAL_EDGE  0x38
#define GPT_T2CON_T2R                   (1 << 6)     // Run
#define GPT_T2CON_T2R_SHIFT             6
#define GPT_T2CON_T2UD                  (1 << 7)     // Count down
#define GPT_T2CON_T2UD_SHIFT            7
#define GPT_T2CON_T2UDE                 (1 << 8)     // External direction control
#define GPT_T2CON_T2UDE_SHIFT           8
#define GPT_T2CON_T2RC                  (1 << 9)     // Remote control by T3R
#define GPT_T2CON_T2RC_SHIFT            9
#define GPT_T2CON_T2IRDIS               (1 << 12)    // Interrupt disable in the incremental interface mode
#define GPT_T2CON_T2IRDIS_SHIFT         12
#define GPT_T2CON_T2EDGE                (1 << 13)    // Edge detected
#define GPT_T2CON_T2EDGE_SHIFT          13
#define GPT_T2CON_T2CHDIR               (1 << 14)    // Direction changed
#define GPT_T2CON_T2CHDIR_SHIFT         14
#define GPT_T2CON_T2RDIR                (1 << 15)    // Direction
#define GPT_T2CON_T2RDIR_SHIFT          15

/* Core timer T3 control */
#define GPT_T3CON                       0xFFB2
#define GPT_T3CON_T3I                   (0x7 << 0)   // Input selection: prescaler in timer mode
#define GPT_T3CON_T3I_SHIFT             0
#define GPT_T3CON_T3M                   (0x7 << 3)   // Mode
#define GPT_T3CON_T3M_SHIFT             3
#define GPT_T3CON_T3M_TIMER             0x0
#define GPT_T3CON_T3M_COUNTER           0x8
#define GPT_T3CON_T3M_GATED_LOW         0x10
#define GPT_T3CON_T3M_GATED_HIGH        0x18
#define GPT_T3CON_T3M_INCREMENTAL       0x30
#define GPT_T3CON_T3M_INCREMENTAL_EDGE  0x38
#define GPT_T3CON_T3R                   (1 << 6)     // Run
#define GPT_T3CON_T3R_SHIFT             6
#define GPT_T3CON_T3UD                  (1 << 7)     // Count down
#define GPT_T3CON_T3UD_SHIFT            7
#define GPT_T3CON_T3UDE                 (1 << 8)     // External direction control
#define GPT_T3CON_T3UDE_SHIFT           8
#define GPT_T3CON_T3OE                  (1 << 9)     // Output enable
#define GPT_T3CON_T3OE_SHIFT            9
#define GPT_T3CON_T3OTL                 (1 << 10)    // Output toggle latch
#define GPT_T3CON_T3OTL_SHIFT           10
#define GPT_T3CON_BPS1                  (0x3 << 11)  // Prescaler of the timer block GPT1
#define GPT_T3CON_BPS1_SHIFT            11
#define GPT_T3CON_BPS1_DIV8             0x0
#define GPT_T3CON_BPS1_DIV4             0x800
#define GPT_T3CON_BPS1_DIV32            0x1000
#define GPT_T3CON_BPS1_DIV16            0x1800
#define GPT_T3CON_T3EDGE                (1 << 13)    // Edge detected
#define GPT_T3CON_T3EDGE_SHIFT          13
#define GPT_T3CON_T3CHDIR               (1 << 14)    // Direction changed
#define GPT_T3CON_T3CHDIR_SHIFT         14
#define GPT_T3CON_T3RDIR                (1 << 15)    // Direction
#define GPT_T3CON_T3RDIR_SHIFT          15

/* Auxiliary timer T4 control */
#define GPT_T4CON                       0xFFB4
#define GPT_T4CON_T4I                   (0x7 << 0)   // Input selection: prescaler in timer mode
#define GPT_T4CON_T4I_SHIFT             0
#define GPT_T4CON_T4M                   (0x7 << 3)   // Mode
#define GPT_T4CON_T4M_SHIFT             3
#define GPT_T4CON_T4M_TIMER             0x0
#define GPT_T4CON_T4M_COUNTER           0x8
#define GPT_T4CON_T4M_GATED_LOW         0x10
#define GPT_T4CON_T4M_GATED_HIGH        0x18
#define GPT_T4CON_T4M_RELOAD            0x20
#define GPT_T4CON_T4M_CAPTURE           0x28
#define GPT_T4CON_T4M_INCREMENTAL       0x30
#define GPT_T4CON_T4M_INCREMENTAL_EDGE  0x38
#define GPT_T4CON_T4R                   (1 << 6)     // Run
#define GPT_T4CON_T4R_SHIFT             6
#define GPT_T4CON_T4UD                  (1 << 7)     // Count down
#define GPT_T4CON_T4UD_SHIFT            7
#define GPT_T4CON_T4UDE                 (1 << 8)     // External direction control
#define GPT_T4CON_T4UDE_SHIFT           8
#define GPT_T4CON_T4RC                  (1 << 9)     // Remote control by T3R
#define GPT_T4CON_T4RC_SHIFT            9
#define GPT_T4CON_T4IRDIS               (1 << 12)    // Interrupt disable in the incremental interface mode
#define GPT_T4CON_T4IRDIS_SHIFT         12
#define GPT_T4CON_T4EDGE                (1 << 13)    // Edge detected
#define GPT_T4CON_T4EDGE_SHIFT          13
#define GPT_T4CON_T4CHDIR               (1 << 14)    // Direction changed
#define GPT_T4CON_T4CHDIR_SHIFT         14
#define GPT_T4CON_T4RDIR                (1 << 15)    // Direction
#define GPT_T4CON_T4RDIR_SHIFT          15

/* Auxiliary timer T5 control */
#define GPT_T5CON                       0xFFB6
#define GPT_T5CON_T5I                   (0x7 << 0)   // Input selection: prescaler in timer mode
#define GPT_T5CON_T5I_SHIFT             0
#define GPT_T5CON_T5M                   (0x7 << 3)   // Mode
#define GPT_T5CON_T5M_SHIFT             3
#define GPT_T5CON_T5M_TIMER             0x0
#define GPT_T5CON_T5M_COUNTER           0x8
#define GPT_T5CON_T5M_GATED_LOW         0x10
#define GPT_T5CON_T5M_GATED_HIGH        0x18
#define GPT_T5CON_T5R                   (1 << 6)     // Run
#define GPT_T5CON_T5R_SHIFT             6
#define GPT_T5CON_T5UD                  (1 << 7)     // Count down
#define GPT_T5CON_T5UD_SHIFT            7
#define GPT_T5CON_T5UDE                 (1 << 8)     // External direction control
#define GPT_T5CON_T5UDE_SHIFT           8
#define GPT_T5CON_T5RC                  (1 << 9)     // Remote control by T6R
#define GPT_T5CON_T5RC_SHIFT            9
#define GPT_T5CON_CT3                   (1 << 10)    // Capture trigger from the T3 inputs instead of CAPIN
#define GPT_T5CON_CT3_SHIFT             10
#define GPT_T5CON_T5CC                  (1 << 11)    // Capture correction
#define GPT_T5CON_T5CC_SHIFT            11
#define GPT_T5CON_CI                    (0x3 << 12)  // Capture input edge
#define GPT_T5CON_CI_SHIFT              12
#define GPT_T5CON_CI_DISABLED           0x0
#define GPT_T5CON_CI_RISING_EDGE        0x1000
#define GPT_T5CON_CI_FALLING_EDGE       0x2000
#define GPT_T5CON_CI_BOTH_EDGES         0x3000
#define GPT_T5CON_T5CLR                 (1 << 14)    // Clear T5 on a capture
#define GPT_T5CON_T5CLR_SHIFT           14
#define GPT_T5CON_T5SC                  (1 << 15)    // Capture into CAPREL enable
#define GPT_T5CON_T5SC_SHIFT            15

/* Core timer T6 control */
#define GPT_T6CON                       0xFFB8
#define GPT_T6CON_T6I                   (0x7 << 0)   // Input selection: prescaler in timer mode
#define GPT_T6CON_T6I_SHIFT             0
#define GPT_T6CON_T6M                   (0x7 << 3)   // Mode
#define GPT_T6CON_T6M_SHIFT             3
#define GPT_T6CON_T6M_TIMER             0x0
#define GPT_T6CON_T6M_COUNTER           0x8
#define GPT_T6CON_T6M_GATED_LOW         0x10
#define GPT_T6CON_T6M_GATED_HIGH        0x18
#define GPT_T6CON_T6R                   (1 << 6)     // Run
#define GPT_T6CON_T6R_SHIFT             6
#define GPT_T6CON_T6UD                  (1 << 7)     // Count down
#define GPT_T6CON_T6UD_SHIFT            7
#define GPT_T6CON_T6UDE                 (1 << 8)     // External direction control
#define GPT_T6CON_T6UDE_SHIFT           8
#define GPT_T6CON_T6OE                  (1 << 9)     // Output enable
#define GPT_T6CON_T6OE_SHIFT            9
#define GPT_T6CON_T6OTL                 (1 << 10)    // Output toggle latch
#define GPT_T6CON_T6OTL_SHIFT           10
#define GPT_T6CON_BPS2                  (0x3 << 11)  // Prescaler of the timer block GPT2
#define GPT_T6CON_BPS2_SHIFT            11
#define GPT_T6CON_BPS2_DIV4             0x0
#define GPT_T6CON_BPS2_DIV2             0x800
#define GPT_T6CON_BPS2_DIV16            0x1000
#define GPT_T6CON_BPS2_DIV8             0x1800
#define GPT_T6CON_T6CLR                 (1 << 14)    // Clear T6 on a capture
#define GPT_T6CON_T6CLR_SHIFT           14
#define GPT_T6CON_T6SR                  (1 << 15)    // Reload from CAPREL enable
#define GPT_T6CON_T6SR_SHIFT            15

extern const DebugRegs c166_gpt_debug_regs;
