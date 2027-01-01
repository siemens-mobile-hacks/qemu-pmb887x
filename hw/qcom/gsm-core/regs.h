#pragma once

#include "qemu/debug-regs.h"

// GSM_CORE
// GSM core: time counter, A5 and GEA ciphering
#define GSM_CORE_IO_SIZE                                        0x00000084
/* Present time */
#define GSM_CORE_MICRO_GSM_TIME_RD                              0x00
#define GSM_CORE_MICRO_GSM_TIME_RD_PRESCALE_TIME                (0xF << 0)           // Clocks in the quarter symbol
#define GSM_CORE_MICRO_GSM_TIME_RD_PRESCALE_TIME_SHIFT          0
#define GSM_CORE_MICRO_GSM_TIME_RD_QSYMBOL                      (0x3FFF << 4)        // Quarter symbol in the frame
#define GSM_CORE_MICRO_GSM_TIME_RD_QSYMBOL_SHIFT                4
#define GSM_CORE_MICRO_GSM_TIME_RD_ODD_FRAME                    (1 << 18)            // Odd frame
#define GSM_CORE_MICRO_GSM_TIME_RD_ODD_FRAME_SHIFT              18

/* Interrupt at a time in the frame; 0x180000 gives one interrupt per frame */
#define GSM_CORE_MICRO_IRQ_CONFIG_RW                            0x04
#define GSM_CORE_MICRO_IRQ_CONFIG_RW_TIME                       (0x7FFFF << 0)       // Time, in the format of MICRO_GSM_TIME_RD
#define GSM_CORE_MICRO_IRQ_CONFIG_RW_TIME_SHIFT                 0
#define GSM_CORE_MICRO_IRQ_CONFIG_RW_EN                         (1 << 19)            // Enable the interrupt
#define GSM_CORE_MICRO_IRQ_CONFIG_RW_EN_SHIFT                   19
#define GSM_CORE_MICRO_IRQ_CONFIG_RW_IGNORE_MSB                 (0xF << 20)          // Number of upper bits of TIME that are not compared, from ODD_FRAME down (inferred)
#define GSM_CORE_MICRO_IRQ_CONFIG_RW_IGNORE_MSB_SHIFT           20

/* Length of one frame */
#define GSM_CORE_GSM_TIME_TC_ADJ_CMD                            0x0C
#define GSM_CORE_GSM_TIME_TC_ADJ_CMD_TC                         (0x3FFFF << 0)       // Last count of the frame; 0x9387A in the register is a normal frame
#define GSM_CORE_GSM_TIME_TC_ADJ_CMD_TC_SHIFT                   0
#define GSM_CORE_GSM_TIME_TC_ADJ_CMD_EN                         (1 << 19)            // Use TC once
#define GSM_CORE_GSM_TIME_TC_ADJ_CMD_EN_SHIFT                   19

/* Alignment of the 20 ms vocoder frame reference (VFR), which has a counter of its own */
#define GSM_CORE_VFR_IRQ_ALIGN_CMD                              0x10
#define GSM_CORE_VFR_IRQ_ALIGN_CMD_VFR_IRQ_FRAME_ALIGN          (1 << 0)             // At the next frame boundary, give a VFR and restart its counter
#define GSM_CORE_VFR_IRQ_ALIGN_CMD_VFR_IRQ_FRAME_ALIGN_SHIFT    0

/* Writing 1 starts the sleep */
#define GSM_CORE_GO_TO_SLEEP_CMD                                0x18
#define GSM_CORE_GO_TO_SLEEP_CMD_GEN_GO_TO_SLEEP                (1 << 0)             // The time stops at the end of the frame and the sleep controller starts
#define GSM_CORE_GO_TO_SLEEP_CMD_GEN_GO_TO_SLEEP_SHIFT          0

/* Resets the parts of the core by their clock, 1 holds the reset */
#define GSM_CORE_MICRO_RESET                                    0x1C
#define GSM_CORE_MICRO_RESET_GSMCLK                             (1 << 0)             // GSM clock: the time counter
#define GSM_CORE_MICRO_RESET_GSMCLK_SHIFT                       0
#define GSM_CORE_MICRO_RESET_MDSPCLK                            (1 << 1)             // Clock of the modem DSP
#define GSM_CORE_MICRO_RESET_MDSPCLK_SHIFT                      1
#define GSM_CORE_MICRO_RESET_ENCRYPTCLK                         (1 << 3)             // Clock of the ciphers
#define GSM_CORE_MICRO_RESET_ENCRYPTCLK_SHIFT                   3

/* A5 cipher control */
#define GSM_CORE_A5_CTL                                         0x24
#define GSM_CORE_A5_CTL_UNK1                                    (1 << 1)             // Always set
#define GSM_CORE_A5_CTL_UNK1_SHIFT                              1
#define GSM_CORE_A5_CTL_ALGORITHM                               (1 << 2)             // Algorithm
#define GSM_CORE_A5_CTL_ALGORITHM_SHIFT                         2
#define GSM_CORE_A5_CTL_ALGORITHM_A5_2                          0x0
#define GSM_CORE_A5_CTL_ALGORITHM_A5_1                          0x4

/* Frame number for A5, plus 1 */
#define GSM_CORE_A5_COUNT                                       0x28
#define GSM_CORE_A5_COUNT_T2                                    (0x1F << 0)
#define GSM_CORE_A5_COUNT_T2_SHIFT                              0
#define GSM_CORE_A5_COUNT_T3                                    (0x3F << 5)
#define GSM_CORE_A5_COUNT_T3_SHIFT                              5
#define GSM_CORE_A5_COUNT_T1                                    (0x7FF << 11)
#define GSM_CORE_A5_COUNT_T1_SHIFT                              11

/* Upper half of the key Kc */
#define GSM_CORE_A5_KC_HI                                       0x2C

/* Lower half of the key Kc */
#define GSM_CORE_A5_KC_LO                                       0x30

/* GEA cipher control */
#define GSM_CORE_GEA_CONFIG                                     0x54
#define GSM_CORE_GEA_CONFIG_START                               (1 << 0)             // Starts the cipher
#define GSM_CORE_GEA_CONFIG_START_SHIFT                         0
#define GSM_CORE_GEA_CONFIG_ALGORITHM                           (0x3 << 2)           // Algorithm
#define GSM_CORE_GEA_CONFIG_ALGORITHM_SHIFT                     2
#define GSM_CORE_GEA_CONFIG_ALGORITHM_GEA2                      0x8
#define GSM_CORE_GEA_CONFIG_ALGORITHM_GEA1                      0xC
#define GSM_CORE_GEA_CONFIG_AUTO_CONTINUE                       (1 << 4)             // Compute the next words after a read
#define GSM_CORE_GEA_CONFIG_AUTO_CONTINUE_SHIFT                 4
#define GSM_CORE_GEA_CONFIG_BIT_ORDER                           (1 << 6)             // Bit order
#define GSM_CORE_GEA_CONFIG_BIT_ORDER_SHIFT                     6
#define GSM_CORE_GEA_CONFIG_KC_LSB                              (1 << 7)             // Least significant bit of the key
#define GSM_CORE_GEA_CONFIG_KC_LSB_SHIFT                        7

/* Input of the cipher */
#define GSM_CORE_GEA_INPUT                                      0x58

/* Upper half of the key */
#define GSM_CORE_GEA_KC_1                                       0x5C

/* Lower half of the key without its bit 0, which is GEA_CONFIG.KC_LSB */
#define GSM_CORE_GEA_KC_0                                       0x60
#define GSM_CORE_GEA_KC_0_DIRECTION                             (1 << 0)             // Direction
#define GSM_CORE_GEA_KC_0_DIRECTION_SHIFT                       0
#define GSM_CORE_GEA_KC_0_DIRECTION_ENCRYPT                     0x0
#define GSM_CORE_GEA_KC_0_DIRECTION_DECRYPT                     0x1
#define GSM_CORE_GEA_KC_0_KC                                    (0x7FFFFFFFU << 1)
#define GSM_CORE_GEA_KC_0_KC_SHIFT                              1

/* Key stream */
#define GSM_CORE_GEA_KEY_STREAM0                                0x64
#define GSM_CORE_GEA_KEY_STREAM1                                0x68
#define GSM_CORE_GEA_KEY_STREAM2                                0x6C
#define GSM_CORE_GEA_KEY_STREAM3                                0x70
#define GSM_CORE_GEA_KEY_STREAM4                                0x74
#define GSM_CORE_GEA_KEY_STREAM5                                0x78
#define GSM_CORE_GEA_KEY_STREAM6                                0x7C

/* GEA cipher status */
#define GSM_CORE_GEA_STATUS                                     0x80
#define GSM_CORE_GEA_STATUS_PENDING                             (0x7F << 0)          // Words of the key stream that are not ready yet
#define GSM_CORE_GEA_STATUS_PENDING_SHIFT                       0
#define GSM_CORE_GEA_STATUS_BUSY                                (1U << 31)           // The cipher runs
#define GSM_CORE_GEA_STATUS_BUSY_SHIFT                          31

extern const DebugRegs qcom_gsm_core_debug_regs;
