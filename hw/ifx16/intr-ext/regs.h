#pragma once

#include "qemu/debug-regs.h"

// INTR_EXT
// Interrupts between the MCU and the DSP and the break bus switch
#define INTR_EXT_IO_SIZE                                0x00001000
/* Break bus switch */
#define INTR_EXT_MCD_BBS                                0x00
#define INTR_EXT_MCD_BBS_BS_MCU                         (1 << 0)     // Break bus driven by the MCU
#define INTR_EXT_MCD_BBS_BS_MCU_SHIFT                   0
#define INTR_EXT_MCD_BBS_BS_DSP                         (1 << 1)     // Break bus driven by the DSP
#define INTR_EXT_MCD_BBS_BS_DSP_SHIFT                   1
#define INTR_EXT_MCD_BBS_BS_DSPEN                       (1 << 2)     // DSP drives its break bus
#define INTR_EXT_MCD_BBS_BS_DSPEN_SHIFT                 2
#define INTR_EXT_MCD_BBS_BT_MCU                         (1 << 3)     // Break bus that stops the MCU
#define INTR_EXT_MCD_BBS_BT_MCU_SHIFT                   3
#define INTR_EXT_MCD_BBS_BT_DSP                         (1 << 4)     // Break bus that stops the DSP
#define INTR_EXT_MCD_BBS_BT_DSP_SHIFT                   4
#define INTR_EXT_MCD_BBS_BT_DSPEN                       (1 << 5)     // Break bus stops the DSP
#define INTR_EXT_MCD_BBS_BT_DSPEN_SHIFT                 5
#define INTR_EXT_MCD_BBS_BS_PIN0                        (1 << 6)     // Pin TRIG_IN drives the break bus 0
#define INTR_EXT_MCD_BBS_BS_PIN0_SHIFT                  6
#define INTR_EXT_MCD_BBS_BS_PIN1                        (1 << 7)     // Pin TRIG_IN drives the break bus 1
#define INTR_EXT_MCD_BBS_BS_PIN1_SHIFT                  7
#define INTR_EXT_MCD_BBS_BT_PIN1                        (1 << 8)     // Break bus 1 drives the pin TRIG_OUT
#define INTR_EXT_MCD_BBS_BT_PIN1_SHIFT                  8
#define INTR_EXT_MCD_BBS_TRIG_IN_LATCH                  (1 << 9)     // Level of TRIG_IN at reset, 1 = boot from NAND flash
#define INTR_EXT_MCD_BBS_TRIG_IN_LATCH_SHIFT            9
#define INTR_EXT_MCD_BBS_BSS_MCU                        (1 << 12)    // State of the break source MCU
#define INTR_EXT_MCD_BBS_BSS_MCU_SHIFT                  12
#define INTR_EXT_MCD_BBS_BSS_DSP                        (1 << 13)    // State of the break source DSP
#define INTR_EXT_MCD_BBS_BSS_DSP_SHIFT                  13
#define INTR_EXT_MCD_BBS_BBS0                           (1 << 14)    // State of the break bus 0
#define INTR_EXT_MCD_BBS_BBS0_SHIFT                     14
#define INTR_EXT_MCD_BBS_BBS1                           (1 << 15)    // State of the break bus 1
#define INTR_EXT_MCD_BBS_BBS1_SHIFT                     15

/* Interrupts and acknowledges between the MCU and the DSP */
#define INTR_EXT_MCU_DSP_INT_ACK                        0xF7A
#define INTR_EXT_MCU_DSP_INT_ACK_MCU_TO_DSP_IRQ         (0xF << 0)   // Interrupt requests to the DSP
#define INTR_EXT_MCU_DSP_INT_ACK_MCU_TO_DSP_IRQ_SHIFT   0
#define INTR_EXT_MCU_DSP_INT_ACK_MCU_TO_DSP_ACK         (0xF << 4)   // Acknowledges of the MCU to the DSP
#define INTR_EXT_MCU_DSP_INT_ACK_MCU_TO_DSP_ACK_SHIFT   4
#define INTR_EXT_MCU_DSP_INT_ACK_DSP_TO_MCU_ACK         (0xF << 8)   // Acknowledges of the DSP to the MCU
#define INTR_EXT_MCU_DSP_INT_ACK_DSP_TO_MCU_ACK_SHIFT   8

extern const DebugRegs c166_intr_ext_debug_regs;
