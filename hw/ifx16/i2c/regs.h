#pragma once

#include "qemu/debug-regs.h"
#include "hw/ifx16/mod-regs.h"

// I2C [MOD_NUM=00A3, MOD_REV=00, MOD_32BIT=00]
// I2C master interface for a single-master bus, 64-byte transmit buffer, 1-byte receive buffer
#define I2C_IO_SIZE             0x00000100
#define I2C_TXBUF_BASE          0x80
#define I2C_TXBUF0              I2C_TXBUF_BASE
#define I2C_TXBUF(n)            (I2C_TXBUF_BASE + ((n) * 0x2))

/* Module identification */
#define I2C_ID                  0x08

/* Control */
#define I2C_CON                 0x10
#define I2C_CON_DONE_IE         (1 << 0)                         // Interrupt at the end of the transfer
#define I2C_CON_DONE_IE_SHIFT   0
#define I2C_CON_RXRDY_IE        (1 << 1)                         // Interrupt at a received byte
#define I2C_CON_RXRDY_IE_SHIFT  1
#define I2C_CON_ERROR_IE        (1 << 2)                         // Interrupt at a missing acknowledge
#define I2C_CON_ERROR_IE_SHIFT  2
#define I2C_CON_UNK3            (1 << 3)
#define I2C_CON_UNK3_SHIFT      3
#define I2C_CON_SERIAL          (1 << 4)                         // Clock and data only: no start, no acknowledge and no stop condition
#define I2C_CON_SERIAL_SHIFT    4
#define I2C_CON_SHIFT_UP        (1 << 5)                         // Shift from the first bit to the higher bits
#define I2C_CON_SHIFT_UP_SHIFT  5
#define I2C_CON_UNK6            (1 << 6)                         // No effect found
#define I2C_CON_UNK6_SHIFT      6
#define I2C_CON_RESET           (1 << 7)                         // Stops the transfer and clears STAT, the other registers keep their values
#define I2C_CON_RESET_SHIFT     7
#define I2C_CON_BITS            (0xF << 8)                       // Number of the data bits in a word minus 1
#define I2C_CON_BITS_SHIFT      8
#define I2C_CON_UNK12           (1 << 12)                        // The firmware sets it, no effect found
#define I2C_CON_UNK12_SHIFT     12

/* Transfer status, the software can set and clear the flags */
#define I2C_STAT                0x12
#define I2C_STAT_BUSY           (1 << 0)                         // Write 1 to start a transfer, 0 after its end. Write 0 does not stop a running transfer
#define I2C_STAT_BUSY_SHIFT     0
#define I2C_STAT_DONE           (1 << 1)                         // End of the transfer, also set after a received byte and after an error
#define I2C_STAT_DONE_SHIFT     1
#define I2C_STAT_RXRDY          (1 << 2)                         // Data receive completed, the byte is in RXB
#define I2C_STAT_RXRDY_SHIFT    2
#define I2C_STAT_ERROR          (1 << 3)                         // No acknowledge. The unit drops the other words and sends a stop condition
#define I2C_STAT_ERROR_SHIFT    3

/* Length of the transfer */
#define I2C_LEN                 0x14
#define I2C_LEN_LEN             (0x3F << 0)                      // Number of the words minus 1
#define I2C_LEN_LEN_SHIFT       0

/* Receive buffer */
#define I2C_RXB                 0x16
#define I2C_RXB_RX              (0xFF << 0)                      // Received byte
#define I2C_RXB_RX_SHIFT        0

/* Serial clock */
#define I2C_DIV                 0x18
#define I2C_DIV_DIV             (0x3F << 0)                      // One bit takes 4 * (DIV + 1) input clocks
#define I2C_DIV_DIV_SHIFT       0

extern const DebugRegs c166_i2c_debug_regs;
