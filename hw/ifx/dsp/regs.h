#pragma once

#include "qemu/debug-regs.h"
#include "hw/ifx/mod-regs.h"

// DSP [MOD_NUM=F022, MOD_REV=10, MOD_32BIT=C0]
// DSP [MOD_NUM=F022, MOD_REV=31, MOD_32BIT=C0]
// Digital Signal Processor
#define DSP_IO_SIZE                 0x00100000
#define DSP_RAM_BASE                0x1000
#define DSP_RAM0                    DSP_RAM_BASE
#define DSP_RAM(n)                  (DSP_RAM_BASE + ((n) * 0x4))

/* Clock Control Register */
#define DSP_CLC                     0x00

/* Module Identifier Register */
#define DSP_ID                      0x08

/* MCU Semaphore Set Register (write one to request, reads as zero) */
#define DSP_SEM_SET                 0x10
#define DSP_SEM_SET_FLAGS           (0xFFFF << 0)                    // Semaphores requested by the MCU
#define DSP_SEM_SET_FLAGS_SHIFT     0

/* MCU Semaphore Reset Register (write one to release, reads as zero) */
#define DSP_SEM_CLEAR               0x14
#define DSP_SEM_CLEAR_FLAGS         (0xFFFF << 0)                    // Semaphores released by the MCU
#define DSP_SEM_CLEAR_FLAGS_SHIFT   0

/* MCU Semaphore Status Register (read-only) */
#define DSP_SEM_STATUS              0x18
#define DSP_SEM_STATUS_FLAGS        (0xFFFF << 0)                    // Zero for semaphores owned by the MCU, one for semaphores owned by the DSP or free
#define DSP_SEM_STATUS_FLAGS_SHIFT  0

/* MCU Communication Flag Set Register (write one to set, reads as zero) */
#define DSP_COM_SET                 0x1C
#define DSP_COM_SET_FLAGS           (0xFFFF << 0)                    // Communication flags to set; flag 0 handshakes boot commands on DSP interrupt 0
#define DSP_COM_SET_FLAGS_SHIFT     0

/* MCU Communication Flag Reset Register (write one to clear, reads as zero) */
#define DSP_COM_CLEAR               0x20
#define DSP_COM_CLEAR_FLAGS         (0xFFFF << 0)                    // Communication flags to reset; DSP clears flag 0 after accepting a boot command
#define DSP_COM_CLEAR_FLAGS_SHIFT   0

/* MCU Communication Flag Status Register (read-only) */
#define DSP_COM_STATUS              0x24
#define DSP_COM_STATUS_FLAGS        (0xFFFF << 0)                    // Shared MCU/DSP communication flag status
#define DSP_COM_STATUS_FLAGS_SHIFT  0

extern const DebugRegs ifx_dsp_debug_regs;
