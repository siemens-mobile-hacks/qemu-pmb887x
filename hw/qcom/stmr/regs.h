#pragma once

#include "qemu/debug-regs.h"

// STMR
// WCDMA system timer
#define STMR_IO_SIZE                                        0x000000F0
/* Event at a time in the frame */
#define STMR_ST_EVENT_CTL                                   0x04
#define STMR_ST_EVENT_CTL_EVENT_TIME                        (0xFFFF << 0)    // Time in chips
#define STMR_ST_EVENT_CTL_EVENT_TIME_SHIFT                  0
#define STMR_ST_EVENT_CTL_ARM_ST_EVENT                      (1 << 16)        // Arms the event
#define STMR_ST_EVENT_CTL_ARM_ST_EVENT_SHIFT                16

/* Commands */
#define STMR_TIME_CMD                                       0x08
#define STMR_TIME_CMD_WALL_TIME_CMD                         (0x7 << 0)       // Loads WALL_TIME_MODIFIER into the frame reference counter
#define STMR_TIME_CMD_WALL_TIME_CMD_SHIFT                   0
#define STMR_TIME_CMD_WALL_TIME_CMD_NOW                     0x4
#define STMR_TIME_CMD_WALL_TIME_CMD_ON_LINE_START           0x5
#define STMR_TIME_CMD_WALL_TIME_CMD_ST_EVENT                0x6
#define STMR_TIME_CMD_WALL_TIME_CMD_SAMPLE_RAM_START        0x7
#define STMR_TIME_CMD_SAMPLE_RAM_CMD                        (0x3 << 6)       // Starts the sample RAM
#define STMR_TIME_CMD_SAMPLE_RAM_CMD_SHIFT                  6
#define STMR_TIME_CMD_SAMPLE_RAM_CMD_NONE                   0x0
#define STMR_TIME_CMD_SAMPLE_RAM_CMD_ON_LINE_START          0x40
#define STMR_TIME_CMD_SAMPLE_RAM_CMD_ST_EVENT               0x80
#define STMR_TIME_CMD_SAMPLE_RAM_CMD_NOW                    0xC0

/* Frame reference counter */
#define STMR_REF_COUNT                                      0x0C
#define STMR_REF_COUNT_FRAME_REF_COUNT                      (0xFFFF << 0)    // Chips in the frame
#define STMR_REF_COUNT_FRAME_REF_COUNT_SHIFT                0

/* Combiner counters, 256 chips per step */
#define STMR_COMBINER_COUNT                                 0x10
#define STMR_COMBINER_COUNT_C0                              (0xFF << 0)
#define STMR_COMBINER_COUNT_C0_SHIFT                        0
#define STMR_COMBINER_COUNT_C1                              (0xFF << 8)
#define STMR_COMBINER_COUNT_C1_SHIFT                        8
#define STMR_COMBINER_COUNT_C2                              (0xFF << 16)
#define STMR_COMBINER_COUNT_C2_SHIFT                        16
#define STMR_COMBINER_COUNT_C3                              (0xFFU << 24)
#define STMR_COMBINER_COUNT_C3_SHIFT                        24

/* Value for the frame reference counter */
#define STMR_WALL_TIME_MODIFIER                             0x14
#define STMR_WALL_TIME_MODIFIER_TIME                        (0x7FFFF << 0)   // Time in eighths of a chip
#define STMR_WALL_TIME_MODIFIER_TIME_SHIFT                  0
#define STMR_WALL_TIME_MODIFIER_SLOT                        (0x7 << 19)      // Slot counter
#define STMR_WALL_TIME_MODIFIER_SLOT_SHIFT                  19

/* Copies the counters to the status registers */
#define STMR_STATUS_DUMP_CMD                                0x18
#define STMR_STATUS_DUMP_CMD_STATUS_DUMP                    (0x3 << 0)       // Time of the copy
#define STMR_STATUS_DUMP_CMD_STATUS_DUMP_SHIFT              0
#define STMR_STATUS_DUMP_CMD_STATUS_DUMP_NONE               0x0
#define STMR_STATUS_DUMP_CMD_STATUS_DUMP_NOW                0x1
#define STMR_STATUS_DUMP_CMD_STATUS_DUMP_ST_EVENT           0x2
#define STMR_STATUS_DUMP_CMD_STATUS_DUMP_SAMPLE_RAM_START   0x3

/* Copy of the frame reference counter */
#define STMR_REF_COUNT_STATUS                               0x20
#define STMR_REF_COUNT_STATUS_FRAME_REF_COUNT               (0x7FFFF << 0)   // Eighths of a chip in the frame
#define STMR_REF_COUNT_STATUS_FRAME_REF_COUNT_SHIFT         0

/* Copy of the transmit time */
#define STMR_TX_TIME_STATUS                                 0x24
#define STMR_TX_TIME_STATUS_TX_FRAME_COUNT                  (0x7FFFF << 0)   // Eighths of a chip in the frame
#define STMR_TX_TIME_STATUS_TX_FRAME_COUNT_SHIFT            0

/* Copy of a combiner counter */
#define STMR_COMBINER_COUNT_STATUS0                         0x28
#define STMR_COMBINER_COUNT_STATUS1                         0x2C
#define STMR_COMBINER_COUNT_STATUS2                         0x30
#define STMR_COMBINER_COUNT_STATUS3                         0x34
#define STMR_COMBINER_COUNT_STATUS_COUNT                    (0x7FFFF << 0)   // Eighths of a chip in the frame
#define STMR_COMBINER_COUNT_STATUS_COUNT_SHIFT              0

/* Events of the programmable interrupt 0 */
#define STMR_PROG_INT0_STATUS                               0x38
#define STMR_PROG_INT0_STATUS_EVENT                         (0xFFFF << 0)
#define STMR_PROG_INT0_STATUS_EVENT_SHIFT                   0

/* Events of the programmable interrupt 1 */
#define STMR_PROG_INT1_STATUS                               0x3C
#define STMR_PROG_INT1_STATUS_EVENT                         (0xFF << 0)
#define STMR_PROG_INT1_STATUS_EVENT_SHIFT                   0

/* Events of the programmable interrupt 2 */
#define STMR_PROG_INT2_STATUS                               0x40
#define STMR_PROG_INT2_STATUS_EVENT                         (0xFF << 0)
#define STMR_PROG_INT2_STATUS_EVENT_SHIFT                   0

/* Clears events of the programmable interrupt 0: write 1 to clear */
#define STMR_PROG_INT0_CMD                                  0x44
#define STMR_PROG_INT0_CMD_EVENT                            (0xFFFF << 0)
#define STMR_PROG_INT0_CMD_EVENT_SHIFT                      0

/* Clears events of the programmable interrupt 1: write 1 to clear */
#define STMR_PROG_INT1_CMD                                  0x48
#define STMR_PROG_INT1_CMD_EVENT                            (0xFF << 0)
#define STMR_PROG_INT1_CMD_EVENT_SHIFT                      0

/* Clears events of the programmable interrupt 2: write 1 to clear */
#define STMR_PROG_INT2_CMD                                  0x4C
#define STMR_PROG_INT2_CMD_EVENT                            (0xFF << 0)
#define STMR_PROG_INT2_CMD_EVENT_SHIFT                      0

/* Control of the programmable interrupt 0 */
#define STMR_PROG_INT0_CTL                                  0x50
#define STMR_PROG_INT0_CTL_ENABLE                           (0xFFFF << 0)    // Event enable
#define STMR_PROG_INT0_CTL_ENABLE_SHIFT                     0
#define STMR_PROG_INT0_CTL_OFFSET                           (0xFF << 16)     // Advances all events, 256 chips per step
#define STMR_PROG_INT0_CTL_OFFSET_SHIFT                     16
#define STMR_PROG_INT0_CTL_REF_SEL                          (0x7 << 24)      // Counter that the events use
#define STMR_PROG_INT0_CTL_REF_SEL_SHIFT                    24
#define STMR_PROG_INT0_CTL_REF_SEL_C0                       0x0
#define STMR_PROG_INT0_CTL_REF_SEL_C1                       0x1000000
#define STMR_PROG_INT0_CTL_REF_SEL_C2                       0x2000000
#define STMR_PROG_INT0_CTL_REF_SEL_C3                       0x3000000
#define STMR_PROG_INT0_CTL_REF_SEL_REF_COUNT                0x5000000

/* Control of the programmable interrupt 1 */
#define STMR_PROG_INT1_CTL                                  0x54
#define STMR_PROG_INT1_CTL_ENABLE                           (0xFF << 0)      // Event enable
#define STMR_PROG_INT1_CTL_ENABLE_SHIFT                     0
#define STMR_PROG_INT1_CTL_OFFSET                           (0xFF << 16)     // Advances all events, 256 chips per step
#define STMR_PROG_INT1_CTL_OFFSET_SHIFT                     16
#define STMR_PROG_INT1_CTL_REF_SEL                          (0x7 << 24)      // Counter that the events use
#define STMR_PROG_INT1_CTL_REF_SEL_SHIFT                    24
#define STMR_PROG_INT1_CTL_REF_SEL_C0                       0x0
#define STMR_PROG_INT1_CTL_REF_SEL_C1                       0x1000000
#define STMR_PROG_INT1_CTL_REF_SEL_C2                       0x2000000
#define STMR_PROG_INT1_CTL_REF_SEL_C3                       0x3000000
#define STMR_PROG_INT1_CTL_REF_SEL_REF_COUNT                0x5000000

/* Control of the programmable interrupt 2 */
#define STMR_PROG_INT2_CTL                                  0x58
#define STMR_PROG_INT2_CTL_ENABLE                           (0xFF << 0)      // Event enable
#define STMR_PROG_INT2_CTL_ENABLE_SHIFT                     0
#define STMR_PROG_INT2_CTL_OFFSET                           (0xFF << 16)     // Advances all events, 256 chips per step
#define STMR_PROG_INT2_CTL_OFFSET_SHIFT                     16
#define STMR_PROG_INT2_CTL_REF_SEL                          (1 << 24)        // 1 selects the frame reference counter instead of the transmit time
#define STMR_PROG_INT2_CTL_REF_SEL_SHIFT                    24

/* Event of the programmable interrupt 0 */
#define STMR_PROG_INT0_EVENT0                               0x5C
#define STMR_PROG_INT0_EVENT1                               0x60
#define STMR_PROG_INT0_EVENT2                               0x64
#define STMR_PROG_INT0_EVENT3                               0x68
#define STMR_PROG_INT0_EVENT4                               0x6C
#define STMR_PROG_INT0_EVENT5                               0x70
#define STMR_PROG_INT0_EVENT6                               0x74
#define STMR_PROG_INT0_EVENT7                               0x78
#define STMR_PROG_INT0_EVENT8                               0x7C
#define STMR_PROG_INT0_EVENT9                               0x80
#define STMR_PROG_INT0_EVENT10                              0x84
#define STMR_PROG_INT0_EVENT11                              0x88
#define STMR_PROG_INT0_EVENT12                              0x8C
#define STMR_PROG_INT0_EVENT13                              0x90
#define STMR_PROG_INT0_EVENT14                              0x94
#define STMR_PROG_INT0_EVENT15                              0x98
#define STMR_PROG_INT0_EVENT_TIME                           (0xFF << 8)      // Time in the frame, 256 chips per step
#define STMR_PROG_INT0_EVENT_TIME_SHIFT                     8

/* Event of the programmable interrupt 1 */
#define STMR_PROG_INT1_EVENT0                               0x9C
#define STMR_PROG_INT1_EVENT1                               0xA0
#define STMR_PROG_INT1_EVENT2                               0xA4
#define STMR_PROG_INT1_EVENT3                               0xA8
#define STMR_PROG_INT1_EVENT4                               0xAC
#define STMR_PROG_INT1_EVENT5                               0xB0
#define STMR_PROG_INT1_EVENT6                               0xB4
#define STMR_PROG_INT1_EVENT7                               0xB8
#define STMR_PROG_INT1_EVENT_TIME                           (0xFF << 8)      // Time in the frame, 256 chips per step
#define STMR_PROG_INT1_EVENT_TIME_SHIFT                     8

/* Event of the programmable interrupt 2 */
#define STMR_PROG_INT2_EVENT0                               0xBC
#define STMR_PROG_INT2_EVENT1                               0xC0
#define STMR_PROG_INT2_EVENT2                               0xC4
#define STMR_PROG_INT2_EVENT3                               0xC8
#define STMR_PROG_INT2_EVENT4                               0xCC
#define STMR_PROG_INT2_EVENT5                               0xD0
#define STMR_PROG_INT2_EVENT6                               0xD4
#define STMR_PROG_INT2_EVENT7                               0xD8
#define STMR_PROG_INT2_EVENT_TIME                           (0xFF << 8)      // Time in the frame, 256 chips per step
#define STMR_PROG_INT2_EVENT_TIME_SHIFT                     8

/* Time of the GSM core at the last start of a transmit frame */
#define STMR_GSM_COUNT                                      0xE4
#define STMR_GSM_COUNT_PRESCALE_TIME                        (0xF << 0)       // Clocks in the quarter symbol
#define STMR_GSM_COUNT_PRESCALE_TIME_SHIFT                  0
#define STMR_GSM_COUNT_QSYMBOL                              (0x3FFF << 4)    // Quarter symbol in the frame
#define STMR_GSM_COUNT_QSYMBOL_SHIFT                        4
#define STMR_GSM_COUNT_ODD_FRAME                            (1 << 18)        // Odd frame
#define STMR_GSM_COUNT_ODD_FRAME_SHIFT                      18

/* Clock of the module */
#define STMR_CLK_ENA                                        0xEC
#define STMR_CLK_ENA_EN                                     (1 << 0)         // Enables the clock
#define STMR_CLK_ENA_EN_SHIFT                               0

extern const DebugRegs qcom_stmr_debug_regs;
