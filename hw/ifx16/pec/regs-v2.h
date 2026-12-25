#pragma once

#include "qemu/debug-regs.h"

// PECv2
// Peripheral event controller of the C166S V1
#define PECv2_IO_SIZE               0x00010000
/* Extended transfer count of the even channels 8-14 */
#define PECv2_PECXC8_0              0xFEB0
#define PECv2_PECXC8_1              0xFEB2
#define PECv2_PECXC8_2              0xFEB4
#define PECv2_PECXC8_3              0xFEB6

/* Segment pointers of the channels 12-15 */
#define PECv2_PECSN12_0             0xFEB8
#define PECv2_PECSN12_1             0xFEBA
#define PECv2_PECSN12_2             0xFEBC
#define PECv2_PECSN12_3             0xFEBE
#define PECv2_PECSN12__SRC          (0xFF << 0)  // Source segment
#define PECv2_PECSN12__SRC_SHIFT    0
#define PECv2_PECSN12__DST          (0xFF << 8)  // Destination segment
#define PECv2_PECSN12__DST_SHIFT    8

/* Control of the channels 0-7 */
#define PECv2_PECC0_0               0xFEC0
#define PECv2_PECC0_1               0xFEC2
#define PECv2_PECC0_2               0xFEC4
#define PECv2_PECC0_3               0xFEC6
#define PECv2_PECC0_4               0xFEC8
#define PECv2_PECC0_5               0xFECA
#define PECv2_PECC0_6               0xFECC
#define PECv2_PECC0_7               0xFECE
#define PECv2_PECC0__COUNT          (0xFF << 0)  // Transfer count
#define PECv2_PECC0__COUNT_SHIFT    0
#define PECv2_PECC0__BWT            (1 << 8)     // Byte transfer
#define PECv2_PECC0__BWT_SHIFT      8
#define PECv2_PECC0__INC            (0x3 << 9)   // Pointer increment
#define PECv2_PECC0__INC_SHIFT      9
#define PECv2_PECC0__INC_NONE       0x0
#define PECv2_PECC0__INC_DST        0x200
#define PECv2_PECC0__INC_SRC        0x400
#define PECv2_PECC0__CL             (1 << 11)    // Channel link
#define PECv2_PECC0__CL_SHIFT       11
#define PECv2_PECC0__PLEV           (0x3 << 12)  // Priority level group
#define PECv2_PECC0__PLEV_SHIFT     12
#define PECv2_PECC0__EOPINT         (1 << 14)    // End of PEC interrupt through EOPIC
#define PECv2_PECC0__EOPINT_SHIFT   14
#define PECv2_PECC0__PT             (1 << 15)    // Long transfer count, only on the channels 0, 2, 4 and 6
#define PECv2_PECC0__PT_SHIFT       15

/* Segment pointers of the channels 0-7 */
#define PECv2_PECSN0_0              0xFED0
#define PECv2_PECSN0_1              0xFED2
#define PECv2_PECSN0_2              0xFED4
#define PECv2_PECSN0_3              0xFED6
#define PECv2_PECSN0_4              0xFED8
#define PECv2_PECSN0_5              0xFEDA
#define PECv2_PECSN0_6              0xFEDC
#define PECv2_PECSN0_7              0xFEDE
#define PECv2_PECSN0__SRC           (0xFF << 0)  // Source segment
#define PECv2_PECSN0__SRC_SHIFT     0
#define PECv2_PECSN0__DST           (0xFF << 8)  // Destination segment
#define PECv2_PECSN0__DST_SHIFT     8

/* Segment pointers of the channels 8-11 */
#define PECv2_PECSN8_0              0xFEE0
#define PECv2_PECSN8_1              0xFEE2
#define PECv2_PECSN8_2              0xFEE4
#define PECv2_PECSN8_3              0xFEE6
#define PECv2_PECSN8__SRC           (0xFF << 0)  // Source segment
#define PECv2_PECSN8__SRC_SHIFT     0
#define PECv2_PECSN8__DST           (0xFF << 8)  // Destination segment
#define PECv2_PECSN8__DST_SHIFT     8

/* Control of the channels 8-11 */
#define PECv2_PECC8_0               0xFEE8
#define PECv2_PECC8_1               0xFEEA
#define PECv2_PECC8_2               0xFEEC
#define PECv2_PECC8_3               0xFEEE
#define PECv2_PECC8__COUNT          (0xFF << 0)  // Transfer count
#define PECv2_PECC8__COUNT_SHIFT    0
#define PECv2_PECC8__BWT            (1 << 8)     // Byte transfer
#define PECv2_PECC8__BWT_SHIFT      8
#define PECv2_PECC8__INC            (0x3 << 9)   // Pointer increment
#define PECv2_PECC8__INC_SHIFT      9
#define PECv2_PECC8__INC_NONE       0x0
#define PECv2_PECC8__INC_DST        0x200
#define PECv2_PECC8__INC_SRC        0x400
#define PECv2_PECC8__CL             (1 << 11)    // Channel link
#define PECv2_PECC8__CL_SHIFT       11
#define PECv2_PECC8__PLEV           (0x3 << 12)  // Priority level group
#define PECv2_PECC8__PLEV_SHIFT     12
#define PECv2_PECC8__EOPINT         (1 << 14)    // End of PEC interrupt through EOPIC
#define PECv2_PECC8__EOPINT_SHIFT   14

/* Extended transfer count of the even channels 0-6 */
#define PECv2_PECXC0_0              0xFEF0
#define PECv2_PECXC0_1              0xFEF2
#define PECv2_PECXC0_2              0xFEF4
#define PECv2_PECXC0_3              0xFEF6

/* Control of the channels 12-15 */
#define PECv2_PECC12_0              0xFEF8
#define PECv2_PECC12_1              0xFEFA
#define PECv2_PECC12_2              0xFEFC
#define PECv2_PECC12_3              0xFEFE
#define PECv2_PECC12__COUNT         (0xFF << 0)  // Transfer count
#define PECv2_PECC12__COUNT_SHIFT   0
#define PECv2_PECC12__BWT           (1 << 8)     // Byte transfer
#define PECv2_PECC12__BWT_SHIFT     8
#define PECv2_PECC12__INC           (0x3 << 9)   // Pointer increment
#define PECv2_PECC12__INC_SHIFT     9
#define PECv2_PECC12__INC_NONE      0x0
#define PECv2_PECC12__INC_DST       0x200
#define PECv2_PECC12__INC_SRC       0x400
#define PECv2_PECC12__CL            (1 << 11)    // Channel link
#define PECv2_PECC12__CL_SHIFT      11
#define PECv2_PECC12__PLEV          (0x3 << 12)  // Priority level group
#define PECv2_PECC12__PLEV_SHIFT    12
#define PECv2_PECC12__EOPINT        (1 << 14)    // End of PEC interrupt through EOPIC
#define PECv2_PECC12__EOPINT_SHIFT  14

/* End of PEC interrupts of the channels 0-7 */
#define PECv2_PECISNC               0xFFA8
#define PECv2_PECISNC_C0IE          (1 << 0)     // Channel 0 interrupt enable
#define PECv2_PECISNC_C0IE_SHIFT    0
#define PECv2_PECISNC_C0IR          (1 << 1)     // Channel 0 interrupt request
#define PECv2_PECISNC_C0IR_SHIFT    1
#define PECv2_PECISNC_C1IE          (1 << 2)     // Channel 1 interrupt enable
#define PECv2_PECISNC_C1IE_SHIFT    2
#define PECv2_PECISNC_C1IR          (1 << 3)     // Channel 1 interrupt request
#define PECv2_PECISNC_C1IR_SHIFT    3
#define PECv2_PECISNC_C2IE          (1 << 4)     // Channel 2 interrupt enable
#define PECv2_PECISNC_C2IE_SHIFT    4
#define PECv2_PECISNC_C2IR          (1 << 5)     // Channel 2 interrupt request
#define PECv2_PECISNC_C2IR_SHIFT    5
#define PECv2_PECISNC_C3IE          (1 << 6)     // Channel 3 interrupt enable
#define PECv2_PECISNC_C3IE_SHIFT    6
#define PECv2_PECISNC_C3IR          (1 << 7)     // Channel 3 interrupt request
#define PECv2_PECISNC_C3IR_SHIFT    7
#define PECv2_PECISNC_C4IE          (1 << 8)     // Channel 4 interrupt enable
#define PECv2_PECISNC_C4IE_SHIFT    8
#define PECv2_PECISNC_C4IR          (1 << 9)     // Channel 4 interrupt request
#define PECv2_PECISNC_C4IR_SHIFT    9
#define PECv2_PECISNC_C5IE          (1 << 10)    // Channel 5 interrupt enable
#define PECv2_PECISNC_C5IE_SHIFT    10
#define PECv2_PECISNC_C5IR          (1 << 11)    // Channel 5 interrupt request
#define PECv2_PECISNC_C5IR_SHIFT    11
#define PECv2_PECISNC_C6IE          (1 << 12)    // Channel 6 interrupt enable
#define PECv2_PECISNC_C6IE_SHIFT    12
#define PECv2_PECISNC_C6IR          (1 << 13)    // Channel 6 interrupt request
#define PECv2_PECISNC_C6IR_SHIFT    13
#define PECv2_PECISNC_C7IE          (1 << 14)    // Channel 7 interrupt enable
#define PECv2_PECISNC_C7IE_SHIFT    14
#define PECv2_PECISNC_C7IR          (1 << 15)    // Channel 7 interrupt request
#define PECv2_PECISNC_C7IR_SHIFT    15

/* End of PEC interrupts of the channels 8-15 */
#define PECv2_PECXISNC              0xFFBA
#define PECv2_PECXISNC_C8IE         (1 << 0)     // Channel 8 interrupt enable
#define PECv2_PECXISNC_C8IE_SHIFT   0
#define PECv2_PECXISNC_C8IR         (1 << 1)     // Channel 8 interrupt request
#define PECv2_PECXISNC_C8IR_SHIFT   1
#define PECv2_PECXISNC_C9IE         (1 << 2)     // Channel 9 interrupt enable
#define PECv2_PECXISNC_C9IE_SHIFT   2
#define PECv2_PECXISNC_C9IR         (1 << 3)     // Channel 9 interrupt request
#define PECv2_PECXISNC_C9IR_SHIFT   3
#define PECv2_PECXISNC_C10IE        (1 << 4)     // Channel 10 interrupt enable
#define PECv2_PECXISNC_C10IE_SHIFT  4
#define PECv2_PECXISNC_C10IR        (1 << 5)     // Channel 10 interrupt request
#define PECv2_PECXISNC_C10IR_SHIFT  5
#define PECv2_PECXISNC_C11IE        (1 << 6)     // Channel 11 interrupt enable
#define PECv2_PECXISNC_C11IE_SHIFT  6
#define PECv2_PECXISNC_C11IR        (1 << 7)     // Channel 11 interrupt request
#define PECv2_PECXISNC_C11IR_SHIFT  7
#define PECv2_PECXISNC_C12IE        (1 << 8)     // Channel 12 interrupt enable
#define PECv2_PECXISNC_C12IE_SHIFT  8
#define PECv2_PECXISNC_C12IR        (1 << 9)     // Channel 12 interrupt request
#define PECv2_PECXISNC_C12IR_SHIFT  9
#define PECv2_PECXISNC_C13IE        (1 << 10)    // Channel 13 interrupt enable
#define PECv2_PECXISNC_C13IE_SHIFT  10
#define PECv2_PECXISNC_C13IR        (1 << 11)    // Channel 13 interrupt request
#define PECv2_PECXISNC_C13IR_SHIFT  11
#define PECv2_PECXISNC_C14IE        (1 << 12)    // Channel 14 interrupt enable
#define PECv2_PECXISNC_C14IE_SHIFT  12
#define PECv2_PECXISNC_C14IR        (1 << 13)    // Channel 14 interrupt request
#define PECv2_PECXISNC_C14IR_SHIFT  13
#define PECv2_PECXISNC_C15IE        (1 << 14)    // Channel 15 interrupt enable
#define PECv2_PECXISNC_C15IE_SHIFT  14
#define PECv2_PECXISNC_C15IR        (1 << 15)    // Channel 15 interrupt request
#define PECv2_PECXISNC_C15IR_SHIFT  15

extern const DebugRegs c166_pecv2_debug_regs;
