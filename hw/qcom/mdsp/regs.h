#pragma once

#include "qemu/debug-regs.h"

// MDSP
// Modem DSP, QDSP4000: memories and control registers
#define MDSP_IO_SIZE                    0x00C00014
/* Reset */
#define MDSP_RESET                      0xC00000
#define MDSP_RESET_RESET                (1 << 0)     // 1 stops and resets the DSP
#define MDSP_RESET_RESET_SHIFT          0

/* Interrupt to the DSP after a WCDMA command in the shared memory */
#define MDSP_CMD_INT                    0xC00004
#define MDSP_CMD_INT_REQUEST            (1 << 0)
#define MDSP_CMD_INT_REQUEST_SHIFT      0

/* Interrupts to the DSP */
#define MDSP_DSP_INT                    0xC00008
#define MDSP_DSP_INT_SLEEP              (1 << 7)     // Sleep command of the GSM module
#define MDSP_DSP_INT_SLEEP_SHIFT        7
#define MDSP_DSP_INT_CONTROL            (1 << 9)     // Command of the master controller
#define MDSP_DSP_INT_CONTROL_SHIFT      9
#define MDSP_DSP_INT_BLUETOOTH          (1 << 22)    // Command of the Bluetooth module
#define MDSP_DSP_INT_BLUETOOTH_SHIFT    22
#define MDSP_DSP_INT_REQUEST            (1U << 31)   // The firmware always writes it together with a source
#define MDSP_DSP_INT_REQUEST_SHIFT      31

#define MDSP_UNKC0000C                  0xC0000C

#define MDSP_UNKC00010                  0xC00010

extern const DebugRegs qcom_mdsp_debug_regs;
