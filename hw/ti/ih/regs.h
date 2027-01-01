#pragma once

#include "qemu/debug-regs.h"

// IH
// MPU level-1 and level-2 interrupt handler (SPRU671 section 13)
#define IH_IO_SIZE                          0x00000100
/* Interrupt input: bit n is IRQ_n */
#define IH_ITR                              0x00

/* Mask interrupt: bit n is IRQ_n_MSK */
#define IH_MIR                              0x04

/* Interrupt encoded source (IRQ) */
#define IH_SIR_IRQ_CODE                     0x10
#define IH_SIR_IRQ_CODE_IRQ_NUM             (0x1F << 0)  // IRQ interrupt currently serviced by the MPU
#define IH_SIR_IRQ_CODE_IRQ_NUM_SHIFT       0

/* Interrupt encoded source (FIQ) */
#define IH_SIR_FIQ_CODE                     0x14
#define IH_SIR_FIQ_CODE_FIQ_NUM             (0x1F << 0)  // FIQ interrupt currently serviced by the MPU
#define IH_SIR_FIQ_CODE_FIQ_NUM_SHIFT       0

/* Interrupt control */
#define IH_CONTROL_REG                      0x18
#define IH_CONTROL_REG_NEW_IRQ_AGR          (1 << 0)     // New IRQ agreement: reset IRQ output, clear source IRQ register, enable new IRQ generation
#define IH_CONTROL_REG_NEW_IRQ_AGR_SHIFT    0
#define IH_CONTROL_REG_NEW_FIQ_AGR          (1 << 1)     // New FIQ agreement: reset FIQ output, clear source FIQ register, enable new FIQ generation
#define IH_CONTROL_REG_NEW_FIQ_AGR_SHIFT    1

/* Interrupt priority level for IRQ n */
#define IH_ILR0                             0x1C
#define IH_ILR1                             0x20
#define IH_ILR2                             0x24
#define IH_ILR3                             0x28
#define IH_ILR4                             0x2C
#define IH_ILR5                             0x30
#define IH_ILR6                             0x34
#define IH_ILR7                             0x38
#define IH_ILR8                             0x3C
#define IH_ILR9                             0x40
#define IH_ILR10                            0x44
#define IH_ILR11                            0x48
#define IH_ILR12                            0x4C
#define IH_ILR13                            0x50
#define IH_ILR14                            0x54
#define IH_ILR15                            0x58
#define IH_ILR16                            0x5C
#define IH_ILR17                            0x60
#define IH_ILR18                            0x64
#define IH_ILR19                            0x68
#define IH_ILR20                            0x6C
#define IH_ILR21                            0x70
#define IH_ILR22                            0x74
#define IH_ILR23                            0x78
#define IH_ILR24                            0x7C
#define IH_ILR25                            0x80
#define IH_ILR26                            0x84
#define IH_ILR27                            0x88
#define IH_ILR28                            0x8C
#define IH_ILR29                            0x90
#define IH_ILR30                            0x94
#define IH_ILR31                            0x98
#define IH_ILR_FIQ                          (1 << 0)     // Route to FIQ
#define IH_ILR_FIQ_SHIFT                    0
#define IH_ILR_FIQ_IRQ                      0x0
#define IH_ILR_FIQ_FIQ                      0x1
#define IH_ILR_SENS_EDGE                    (1 << 1)     // Trigger type
#define IH_ILR_SENS_EDGE_SHIFT              1
#define IH_ILR_SENS_EDGE_FALLING_EDGE       0x0
#define IH_ILR_SENS_EDGE_LOW_LEVEL          0x2
#define IH_ILR_PRIORITY                     (0x1F << 2)  // Priority level when routed to IRQ or FIQ
#define IH_ILR_PRIORITY_SHIFT               2

/* Software interrupt set: writing 1 to bit n raises edge-triggered IRQ n; reads 0 */
#define IH_ISR                              0x9C

extern const DebugRegs ti_ih_debug_regs;
