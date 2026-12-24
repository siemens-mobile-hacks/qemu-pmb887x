#pragma once

#include "qemu/debug-regs.h"

// UART_TIPB_SWITCH
// UART TIPB switches, MPU side: UART1-3 at index 0-2 (SPRU676 section 2.4)
#define UART_TIPB_SWITCH_IO_SIZE                                0x00000800
/* TIPB switch configuration */
#define UART_TIPB_SWITCH_RHSW_ARM_CNF0                          0x00
#define UART_TIPB_SWITCH_RHSW_ARM_CNF1                          0x40
#define UART_TIPB_SWITCH_RHSW_ARM_CNF2                          0x80
#define UART_TIPB_SWITCH_RHSW_ARM_CNF_ARM_PERIPH_LOCK           (1 << 0)     // MPU lock of the UART
#define UART_TIPB_SWITCH_RHSW_ARM_CNF_ARM_PERIPH_LOCK_SHIFT     0
#define UART_TIPB_SWITCH_RHSW_ARM_CNF_ARM_PERIPH_LOCK_NO_LOCK   0x0
#define UART_TIPB_SWITCH_RHSW_ARM_CNF_ARM_PERIPH_LOCK_LOCK      0x1
#define UART_TIPB_SWITCH_RHSW_ARM_CNF_DSP_PERIPH_LOCK           (1 << 1)     // DSP lock of the UART
#define UART_TIPB_SWITCH_RHSW_ARM_CNF_DSP_PERIPH_LOCK_SHIFT     1
#define UART_TIPB_SWITCH_RHSW_ARM_CNF_DSP_PERIPH_LOCK_NO_LOCK   0x0
#define UART_TIPB_SWITCH_RHSW_ARM_CNF_DSP_PERIPH_LOCK_LOCK      0x2

/* TIPB switch status */
#define UART_TIPB_SWITCH_RHSW_ARM_STA0                          0x04
#define UART_TIPB_SWITCH_RHSW_ARM_STA1                          0x44
#define UART_TIPB_SWITCH_RHSW_ARM_STA2                          0x84
#define UART_TIPB_SWITCH_RHSW_ARM_STA_RHSW_ERR_NIRQ             (1 << 0)     // Error interrupt line
#define UART_TIPB_SWITCH_RHSW_ARM_STA_RHSW_ERR_NIRQ_SHIFT       0
#define UART_TIPB_SWITCH_RHSW_ARM_STA_RHSW_ERR_NIRQ_CLEAR       0x0
#define UART_TIPB_SWITCH_RHSW_ARM_STA_RHSW_ERR_NIRQ_NORMAL      0x1
#define UART_TIPB_SWITCH_RHSW_ARM_STA_RHSW_DMAREQ_ERR           (1 << 1)     // DMA request error (by name)
#define UART_TIPB_SWITCH_RHSW_ARM_STA_RHSW_DMAREQ_ERR_SHIFT     1
#define UART_TIPB_SWITCH_RHSW_ARM_STA_RHSW_ITPEND_ERR           (1 << 2)     // Interrupt pending error (by name)
#define UART_TIPB_SWITCH_RHSW_ARM_STA_RHSW_ITPEND_ERR_SHIFT     2
#define UART_TIPB_SWITCH_RHSW_ARM_STA_RHSW_BOTH_LCK_ERR         (1 << 3)     // Lock error
#define UART_TIPB_SWITCH_RHSW_ARM_STA_RHSW_BOTH_LCK_ERR_SHIFT   3

extern const DebugRegs ti_uart_tipb_switch_debug_regs;
