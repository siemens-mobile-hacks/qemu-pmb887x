#pragma once

#include "qemu/debug-regs.h"

// INTC
// Interrupt controller
#define INTC_IO_SIZE                            0x00000164
/* Pending interrupts */
#define INTC_IRQ_STATUS_0                       0x00

/* Pending interrupts */
#define INTC_IRQ_STATUS_1                       0x04

/* Clears pending interrupts: write 1 to clear */
#define INTC_IRQ_CLEAR_0                        0x08

/* Clears pending interrupts: write 1 to clear */
#define INTC_IRQ_CLEAR_1                        0x0C

/* Interrupt mask, 1 enables the interrupt */
#define INTC_IRQ_MASK_0                         0x10

/* Interrupt mask, 1 enables the interrupt */
#define INTC_IRQ_MASK_1                         0x14

/* Clears pending fast interrupts (inferred) */
#define INTC_FIQ_CLEAR_0                        0x28

/* Clears pending fast interrupts (inferred) */
#define INTC_FIQ_CLEAR_1                        0x2C

/* Fast interrupt mask (inferred) */
#define INTC_FIQ_MASK_0                         0x30

/* Fast interrupt mask (inferred) */
#define INTC_FIQ_MASK_1                         0x34

#define INTC_UNK40                              0x40
#define INTC_UNK40_UNK0                         (1 << 0)     // Status
#define INTC_UNK40_UNK0_SHIFT                   0

#define INTC_UNK44                              0x44

/* Clear */
#define INTC_UNK48                              0x48

/* Mode */
#define INTC_UNK4C                              0x4C

/* Pending source with the highest priority; the read puts it in service */
#define INTC_IRQ_VEC_INDEX_RD                   0x70
#define INTC_IRQ_VEC_INDEX_RD_INDEX             (0x3F << 0)  // Source number
#define INTC_IRQ_VEC_INDEX_RD_INDEX_SHIFT       0
#define INTC_IRQ_VEC_INDEX_RD_INDEX_NONE        0x3F

/* Ends the service of the last source and puts the next pending one in service */
#define INTC_IRQ_VEC_INDEX_PEND_RD              0x80
#define INTC_IRQ_VEC_INDEX_PEND_RD_INDEX        (0x3F << 0)  // Source number
#define INTC_IRQ_VEC_INDEX_PEND_RD_INDEX_SHIFT  0
#define INTC_IRQ_VEC_INDEX_PEND_RD_INDEX_NONE   0x3F

/* Finished operations */
#define INTC_EVENT_STATUS                       0x90
#define INTC_EVENT_STATUS_DECIPHER_DONE         (1 << 0)     // The WCDMA decipher unit has finished
#define INTC_EVENT_STATUS_DECIPHER_DONE_SHIFT   0

/* Clears bits of EVENT_STATUS: write 1 to clear */
#define INTC_EVENT_CLEAR                        0x94
#define INTC_EVENT_CLEAR_DECIPHER_DONE          (1 << 0)
#define INTC_EVENT_CLEAR_DECIPHER_DONE_SHIFT    0

/* Priority of source n */
#define INTC_IRQ_PRIORITY0                      0xC0
#define INTC_IRQ_PRIORITY1                      0xC4
#define INTC_IRQ_PRIORITY2                      0xC8
#define INTC_IRQ_PRIORITY3                      0xCC
#define INTC_IRQ_PRIORITY4                      0xD0
#define INTC_IRQ_PRIORITY5                      0xD4
#define INTC_IRQ_PRIORITY6                      0xD8
#define INTC_IRQ_PRIORITY7                      0xDC
#define INTC_IRQ_PRIORITY8                      0xE0
#define INTC_IRQ_PRIORITY9                      0xE4
#define INTC_IRQ_PRIORITY10                     0xE8
#define INTC_IRQ_PRIORITY11                     0xEC
#define INTC_IRQ_PRIORITY12                     0xF0
#define INTC_IRQ_PRIORITY13                     0xF4
#define INTC_IRQ_PRIORITY14                     0xF8
#define INTC_IRQ_PRIORITY15                     0xFC
#define INTC_IRQ_PRIORITY16                     0x100
#define INTC_IRQ_PRIORITY17                     0x104
#define INTC_IRQ_PRIORITY18                     0x108
#define INTC_IRQ_PRIORITY19                     0x10C
#define INTC_IRQ_PRIORITY20                     0x110
#define INTC_IRQ_PRIORITY21                     0x114
#define INTC_IRQ_PRIORITY22                     0x118
#define INTC_IRQ_PRIORITY23                     0x11C
#define INTC_IRQ_PRIORITY24                     0x120
#define INTC_IRQ_PRIORITY25                     0x124
#define INTC_IRQ_PRIORITY26                     0x128
#define INTC_IRQ_PRIORITY27                     0x12C
#define INTC_IRQ_PRIORITY28                     0x130
#define INTC_IRQ_PRIORITY29                     0x134
#define INTC_IRQ_PRIORITY30                     0x138
#define INTC_IRQ_PRIORITY31                     0x13C
#define INTC_IRQ_PRIORITY32                     0x140
#define INTC_IRQ_PRIORITY33                     0x144
#define INTC_IRQ_PRIORITY34                     0x148
#define INTC_IRQ_PRIORITY35                     0x14C
#define INTC_IRQ_PRIORITY36                     0x150
#define INTC_IRQ_PRIORITY37                     0x154
#define INTC_IRQ_PRIORITY38                     0x158
#define INTC_IRQ_PRIORITY39                     0x15C
#define INTC_IRQ_PRIORITY40                     0x160
#define INTC_IRQ_PRIORITY_PRIORITY              (0x7 << 0)
#define INTC_IRQ_PRIORITY_PRIORITY_SHIFT        0

extern const DebugRegs qcom_intc_debug_regs;
