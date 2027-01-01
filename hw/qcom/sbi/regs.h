#pragma once

#include "qemu/debug-regs.h"

// SBI
// Serial bus interface controller to the RF chips and the internal analog registers
#define SBI_IO_SIZE                 0x00000038
/* Control */
#define SBI_CTRL                    0x00
#define SBI_CTRL_DIVIDER            (0x3 << 0)   // SBCK is TCXO / (DIVIDER + 1) (inferred); the firmware uses 2 and 3
#define SBI_CTRL_DIVIDER_SHIFT      0
#define SBI_CTRL_UNK6               (0x3 << 6)   // The firmware always sets both bits
#define SBI_CTRL_UNK6_SHIFT         6

/* Configuration */
#define SBI_CFG                     0x04
#define SBI_CFG_SLAVE_ID            (0x3F << 0)  // Slave address
#define SBI_CFG_SLAVE_ID_SHIFT      0
#define SBI_CFG_MODE                (0x3 << 6)   // Transfer mode, the first two bits of a frame
#define SBI_CFG_MODE_SHIFT          6
#define SBI_CFG_MODE_IMMEDIATE      0x0
#define SBI_CFG_MODE_FAST           0x40
#define SBI_CFG_MODE_BLOCK          0x80
#define SBI_CFG_UNK11               (1 << 11)    // The firmware always sets it
#define SBI_CFG_UNK11_SHIFT         11
#define SBI_CFG_HW_REQ0_EN          (1 << 13)    // Hardware request channel 0
#define SBI_CFG_HW_REQ0_EN_SHIFT    13
#define SBI_CFG_HW_REQ1_EN          (1 << 16)    // Hardware request channel 1
#define SBI_CFG_HW_REQ1_EN_SHIFT    16
#define SBI_CFG_HW_REQ2_EN          (1 << 19)    // Hardware request channel 2
#define SBI_CFG_HW_REQ2_EN_SHIFT    19
#define SBI_CFG_HW_REQ3_EN          (1 << 22)    // Hardware request channel 3
#define SBI_CFG_HW_REQ3_EN_SHIFT    22

/* Adds one register access to the operation, up to three */
#define SBI_CMD                     0x10
#define SBI_CMD_DATA                (0xFF << 0)  // Data to write
#define SBI_CMD_DATA_SHIFT          0
#define SBI_CMD_REG                 (0x7F << 8)  // Slave register
#define SBI_CMD_REG_SHIFT           8
#define SBI_CMD_READ                (1 << 15)    // Read access
#define SBI_CMD_READ_SHIFT          15

/* Data of the reads of the operation, 0 is the last one */
#define SBI_RDATA0                  0x14
#define SBI_RDATA1                  0x18
#define SBI_RDATA2                  0x1C
#define SBI_RDATA_DATA              (0xFF << 0)
#define SBI_RDATA_DATA_SHIFT        0

/* Writing 0 and then 1 starts the operation */
#define SBI_START                   0x20
#define SBI_START_START             (1 << 0)
#define SBI_START_START_SHIFT       0

/* First byte of a frame, written once at startup (use by the hardware requests inferred) */
#define SBI_SLAVE_ID                0x24
#define SBI_SLAVE_ID_SLAVE_ID       (0x3F << 0)  // Slave address
#define SBI_SLAVE_ID_SLAVE_ID_SHIFT 0
#define SBI_SLAVE_ID_MODE           (0x3 << 6)   // Transfer mode, the first two bits of a frame
#define SBI_SLAVE_ID_MODE_SHIFT     6
#define SBI_SLAVE_ID_MODE_IMMEDIATE 0x0
#define SBI_SLAVE_ID_MODE_FAST      0x40
#define SBI_SLAVE_ID_MODE_BLOCK     0x80

/* Status */
#define SBI_STATUS                  0x28
#define SBI_STATUS_BUSY             (0x7 << 2)   // Operation in progress
#define SBI_STATUS_BUSY_SHIFT       2

/* Completion */
#define SBI_DONE                    0x2C
#define SBI_DONE_DONE               (1 << 0)     // The operation is complete; writing 0 clears it
#define SBI_DONE_DONE_SHIFT         0

/* Clock enable */
#define SBI_CLK_EN                  0x34
#define SBI_CLK_EN_EN               (1 << 0)     // Enables the clock of the controller
#define SBI_CLK_EN_EN_SHIFT         0
#define SBI_CLK_EN_UNK1             (1 << 1)     // Set by AMSS for another clock user
#define SBI_CLK_EN_UNK1_SHIFT       1

extern const DebugRegs qcom_sbi_debug_regs;
