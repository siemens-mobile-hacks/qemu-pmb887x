#pragma once

#include "qemu/debug-regs.h"

// I2C
// Master/slave I2C controller (SPRU681B section 2.7, Table 3)
#define I2C_IO_SIZE                     0x00000040
/* Module version */
#define I2C_REV                         0x00
#define I2C_REV_REV                     (0xFF << 0)      // Module version: major in bits 7-4, minor in bits 3-0
#define I2C_REV_REV_SHIFT               0

/* Interrupt enable */
#define I2C_IE                          0x04
#define I2C_IE_AL_IE                    (1 << 0)         // Arbitration lost interrupt enable
#define I2C_IE_AL_IE_SHIFT              0
#define I2C_IE_NACK_IE                  (1 << 1)         // No acknowledgment interrupt enable
#define I2C_IE_NACK_IE_SHIFT            1
#define I2C_IE_ARDY_IE                  (1 << 2)         // Register access ready interrupt enable
#define I2C_IE_ARDY_IE_SHIFT            2
#define I2C_IE_RRDY_IE                  (1 << 3)         // Receive data ready interrupt enable
#define I2C_IE_RRDY_IE_SHIFT            3
#define I2C_IE_XRDY_IE                  (1 << 4)         // Transmit data ready interrupt enable
#define I2C_IE_XRDY_IE_SHIFT            4

/* Status */
#define I2C_STAT                        0x08
#define I2C_STAT_AL                     (1 << 0)         // Arbitration lost
#define I2C_STAT_AL_SHIFT               0
#define I2C_STAT_NACK                   (1 << 1)         // No acknowledgment
#define I2C_STAT_NACK_SHIFT             1
#define I2C_STAT_ARDY                   (1 << 2)         // Register access ready
#define I2C_STAT_ARDY_SHIFT             2
#define I2C_STAT_RRDY                   (1 << 3)         // Receive data ready
#define I2C_STAT_RRDY_SHIFT             3
#define I2C_STAT_XRDY                   (1 << 4)         // Transmit data ready
#define I2C_STAT_XRDY_SHIFT             4
#define I2C_STAT_AD0                    (1 << 8)         // Address zero (general call)
#define I2C_STAT_AD0_SHIFT              8
#define I2C_STAT_AAS                    (1 << 9)         // Address as slave
#define I2C_STAT_AAS_SHIFT              9
#define I2C_STAT_XUDF                   (1 << 10)        // Transmit underflow
#define I2C_STAT_XUDF_SHIFT             10
#define I2C_STAT_ROVR                   (1 << 11)        // Receive overrun
#define I2C_STAT_ROVR_SHIFT             11
#define I2C_STAT_BB                     (1 << 12)        // Bus busy
#define I2C_STAT_BB_SHIFT               12
#define I2C_STAT_SBD                    (1 << 15)        // Single byte data in the last 16-bit read
#define I2C_STAT_SBD_SHIFT              15

/* Interrupt vector */
#define I2C_IV                          0x0C
#define I2C_IV_INTCODE                  (0x7 << 0)       // Interrupt code; reading clears the highest priority flag
#define I2C_IV_INTCODE_SHIFT            0
#define I2C_IV_INTCODE_NONE             0x0
#define I2C_IV_INTCODE_AL               0x1
#define I2C_IV_INTCODE_NACK             0x2
#define I2C_IV_INTCODE_ARDY             0x3
#define I2C_IV_INTCODE_RRDY             0x4
#define I2C_IV_INTCODE_XRDY             0x5

/* Buffer configuration */
#define I2C_BUF                         0x14
#define I2C_BUF_XDMA_EN                 (1 << 7)         // Transmit DMA channel enable
#define I2C_BUF_XDMA_EN_SHIFT           7
#define I2C_BUF_RDMA_EN                 (1 << 15)        // Receive DMA channel enable
#define I2C_BUF_RDMA_EN_SHIFT           15

/* Data counter */
#define I2C_CNT                         0x18

/* Transmit/receive FIFO data */
#define I2C_DATA                        0x1C

/* Configuration */
#define I2C_CON                         0x24
#define I2C_CON_STT                     (1 << 0)         // Start condition (master mode only)
#define I2C_CON_STT_SHIFT               0
#define I2C_CON_STP                     (1 << 1)         // Stop condition (master mode only)
#define I2C_CON_STP_SHIFT               1
#define I2C_CON_RM                      (1 << 2)         // Repeat mode (master mode only)
#define I2C_CON_RM_SHIFT                2
#define I2C_CON_XA                      (1 << 8)         // Expand address
#define I2C_CON_XA_SHIFT                8
#define I2C_CON_XA_ADDR_7BIT            0x0
#define I2C_CON_XA_ADDR_10BIT           0x100
#define I2C_CON_TRX                     (1 << 9)         // Transmitter/receiver mode (master mode only)
#define I2C_CON_TRX_SHIFT               9
#define I2C_CON_TRX_RECEIVER            0x0
#define I2C_CON_TRX_TRANSMITTER         0x200
#define I2C_CON_MST                     (1 << 10)        // Master/slave mode
#define I2C_CON_MST_SHIFT               10
#define I2C_CON_MST_SLAVE               0x0
#define I2C_CON_MST_MASTER              0x400
#define I2C_CON_STB                     (1 << 11)        // Start byte mode (master mode only)
#define I2C_CON_STB_SHIFT               11
#define I2C_CON_BE                      (1 << 14)        // Big-endian mode
#define I2C_CON_BE_SHIFT                14
#define I2C_CON_BE_LITTLE_ENDIAN        0x0
#define I2C_CON_BE_BIG_ENDIAN           0x4000
#define I2C_CON_I2C_EN                  (1 << 15)        // I2C module enable
#define I2C_CON_I2C_EN_SHIFT            15

/* Own address */
#define I2C_OA                          0x28
#define I2C_OA_OA                       (0x3FF << 0)     // Own address
#define I2C_OA_OA_SHIFT                 0

/* Slave address */
#define I2C_SA                          0x2C
#define I2C_SA_SA                       (0x3FF << 0)     // Slave address
#define I2C_SA_SA_SHIFT                 0

/* Clock prescaler */
#define I2C_PSC                         0x30
#define I2C_PSC_PSC                     (0xFF << 0)      // Prescale sampling clock divider value
#define I2C_PSC_PSC_SHIFT               0

/* SCL low time control */
#define I2C_SCLL                        0x34
#define I2C_SCLL_SCLL                   (0xFF << 0)      // SCL low time
#define I2C_SCLL_SCLL_SHIFT             0

/* SCL high time control */
#define I2C_SCLH                        0x38
#define I2C_SCLH_SCLH                   (0xFF << 0)      // SCL high time
#define I2C_SCLH_SCLH_SHIFT             0

/* System test */
#define I2C_SYSTEST                     0x3C
#define I2C_SYSTEST_SDA_O               (1 << 0)         // SDA line drive output value
#define I2C_SYSTEST_SDA_O_SHIFT         0
#define I2C_SYSTEST_SDA_I               (1 << 1)         // SDA line sense input value
#define I2C_SYSTEST_SDA_I_SHIFT         1
#define I2C_SYSTEST_SCL_O               (1 << 2)         // SCL line drive output value
#define I2C_SYSTEST_SCL_O_SHIFT         2
#define I2C_SYSTEST_SCL_I               (1 << 3)         // SCL line sense input value
#define I2C_SYSTEST_SCL_I_SHIFT         3
#define I2C_SYSTEST_TMODE               (0x3 << 12)      // Test mode select
#define I2C_SYSTEST_TMODE_SHIFT         12
#define I2C_SYSTEST_TMODE_FUNCTIONAL    0x0
#define I2C_SYSTEST_TMODE_SCL_COUNTER   0x2000
#define I2C_SYSTEST_TMODE_LOOPBACK_IO   0x3000
#define I2C_SYSTEST_FREE                (1 << 14)        // Free running mode on breakpoint
#define I2C_SYSTEST_FREE_SHIFT          14
#define I2C_SYSTEST_ST_EN               (1 << 15)        // System test enable
#define I2C_SYSTEST_ST_EN_SHIFT         15

extern const DebugRegs ti_i2c_debug_regs;
