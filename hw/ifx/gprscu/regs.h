#pragma once

#include "qemu/debug-regs.h"
#include "hw/ifx/mod-regs.h"

// GPRSCU [MOD_NUM=F003, MOD_REV=10, MOD_32BIT=C0]
// GPRSCU [MOD_NUM=F003, MOD_REV=22, MOD_32BIT=C0]
// GPRS Cipher Unit
#define GPRSCU_IO_SIZE                      0x00100000
/* Clock Control Register */
#define GPRSCU_CLC                          0x00

/* Module Identifier Register */
#define GPRSCU_ID                           0x08

/* GPRS Control Register */
#define GPRSCU_CON                          0x10
#define GPRSCU_CON_INIT                     (1 << 0)             // Start initialization
#define GPRSCU_CON_INIT_SHIFT               0
#define GPRSCU_CON_DIRECTION                (1 << 1)             // Data direction
#define GPRSCU_CON_DIRECTION_SHIFT          1
#define GPRSCU_CON_DIRECTION_UPLINK         0x0
#define GPRSCU_CON_DIRECTION_DOWNLINK       0x2
#define GPRSCU_CON_CRC_CTRL                 (1 << 2)             // CRC processing enable
#define GPRSCU_CON_CRC_CTRL_SHIFT           2
#define GPRSCU_CON_CRC_CTRL_OFF             0x0
#define GPRSCU_CON_CRC_CTRL_ON              0x4
#define GPRSCU_CON_CIPH_CTRL                (1 << 3)             // Cipher processing enable
#define GPRSCU_CON_CIPH_CTRL_SHIFT          3
#define GPRSCU_CON_CIPH_CTRL_OFF            0x0
#define GPRSCU_CON_CIPH_CTRL_ON             0x8
#define GPRSCU_CON_GEA2                     (1 << 4)             // Select GEA2 instead of GEA1
#define GPRSCU_CON_GEA2_SHIFT               4
#define GPRSCU_CON_SEGMENT_MODE             (1 << 5)             // Segment-list processing mode
#define GPRSCU_CON_SEGMENT_MODE_SHIFT       5
#define GPRSCU_CON_SEGMENT_START            (1 << 6)             // Start segment-list processing
#define GPRSCU_CON_SEGMENT_START_SHIFT      6
#define GPRSCU_CON_SEGMENT_RESET            (1 << 9)             // Reset segment-list processing state
#define GPRSCU_CON_SEGMENT_RESET_SHIFT      9
#define GPRSCU_CON_BUSY                     (1 << 16)            // Initialization in progress
#define GPRSCU_CON_BUSY_SHIFT               16
#define GPRSCU_CON_GEA3                     (1 << 20)            // Select GEA3 instead of GEA1/2
#define GPRSCU_CON_GEA3_SHIFT               20

/* Input and Output FIFO Data Register */
#define GPRSCU_DATA                         0x14
#define GPRSCU_DATA_VALUE                   (0xFFFFFFFFU << 0)
#define GPRSCU_DATA_VALUE_SHIFT             0

/* FIFO Status Register */
#define GPRSCU_STAT                         0x18
#define GPRSCU_STAT_OUTPUT_COUNT            (0x3F << 0)          // Bytes available in the output FIFO
#define GPRSCU_STAT_OUTPUT_COUNT_SHIFT      0
#define GPRSCU_STAT_INPUT_FREE              (0x3F << 8)          // Bytes free in the input FIFO
#define GPRSCU_STAT_INPUT_FREE_SHIFT        8
#define GPRSCU_STAT_OUTPUT_UNDERRUN         (1 << 23)            // Output FIFO was read while empty
#define GPRSCU_STAT_OUTPUT_UNDERRUN_SHIFT   23

/* Segment Descriptor Register */
#define GPRSCU_SEGMENT                      0x20
#define GPRSCU_SEGMENT_LENGTH               (0x7FF << 0)         // Segment length in bytes
#define GPRSCU_SEGMENT_LENGTH_SHIFT         0
#define GPRSCU_SEGMENT_CRC_CTRL             (1 << 18)            // Enable CRC processing for the segment
#define GPRSCU_SEGMENT_CRC_CTRL_SHIFT       18
#define GPRSCU_SEGMENT_CIPH_CTRL            (1 << 19)            // Enable cipher processing for the segment
#define GPRSCU_SEGMENT_CIPH_CTRL_SHIFT      19

/* Cipher Input Register */
#define GPRSCU_INPUT0                       0x24
#define GPRSCU_INPUT1                       0x28
#define GPRSCU_INPUT_VALUE                  (0xFFFFFFFFU << 0)
#define GPRSCU_INPUT_VALUE_SHIFT            0

/* Cipher Key Register */
#define GPRSCU_KEY0                         0x2C
#define GPRSCU_KEY1                         0x30
#define GPRSCU_KEY2                         0x34
#define GPRSCU_KEY3                         0x38
#define GPRSCU_KEY_VALUE                    (0xFFFFFFFFU << 0)
#define GPRSCU_KEY_VALUE_SHIFT              0

/* Frame Check Sequence Register */
#define GPRSCU_FCS                          0x3C
#define GPRSCU_FCS_VALUE                    (0xFFFFFFFFU << 0)
#define GPRSCU_FCS_VALUE_SHIFT              0

/* CRC Polynomial Register */
#define GPRSCU_POLYNOM                      0x44
#define GPRSCU_POLYNOM_VALUE                (0xFFFFFFFFU << 0)
#define GPRSCU_POLYNOM_VALUE_SHIFT          0

/* Service Routing Control Register */
#define GPRSCU_SRC0                         0xF8
#define GPRSCU_SRC1                         0xFC

extern const DebugRegs ifx_gprscu_debug_regs;
