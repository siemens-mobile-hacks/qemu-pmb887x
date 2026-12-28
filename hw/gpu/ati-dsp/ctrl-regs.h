#pragma once

#include "qemu/debug-regs.h"

// CTRL
// ATI Imageon media DSP interrupt unit and run control (host 0x1000/0x1200, DSP 0x9FFFFF00)
#define CTRL_IO_SIZE                            0x00000020
/* Reads 0 from the host; from the DSP only bit 26 (DSP 0: bit 14) keeps a written value; it neither reflects nor changes GEN_INT_STATUS, INT_STATUS or the doorbell */
#define CTRL_UNK00                              0x00
#define CTRL_UNK00_UNK0                         (0x3FFF << 0)        // Reads 0 after host writes of ones or zeros
#define CTRL_UNK00_UNK0_SHIFT                   0
#define CTRL_UNK00_UNK14                        (1 << 14)            // DSP 0 block: keeps a value written by the DSP; the host reads 0
#define CTRL_UNK00_UNK14_SHIFT                  14
#define CTRL_UNK00_UNK15                        (0x7FF << 15)        // Reads 0 after host writes of ones or zeros
#define CTRL_UNK00_UNK15_SHIFT                  15
#define CTRL_UNK00_UNK26                        (1 << 26)            // DSP 1 block: keeps a value written by the DSP; the host reads 0
#define CTRL_UNK00_UNK26_SHIFT                  26
#define CTRL_UNK00_UNK27                        (0x1FU << 27)        // Reads 0 after host writes of ones or zeros
#define CTRL_UNK00_UNK27_SHIFT                  27

/* No writable bits */
#define CTRL_UNK04                              0x04
#define CTRL_UNK04_UNK0                         (0xFFFFFFFFU << 0)   // No writable bits
#define CTRL_UNK04_UNK0_SHIFT                   0

/* Host interrupt enables; an enabled event latches GEN_INT_STATUS bit 14 (DSP 0) or 26 (DSP 1) */
#define CTRL_INT_ENABLE                         0x08
#define CTRL_INT_ENABLE_UNMAPPED_ACCESS         (1 << 0)             // Latch the host interrupt on INT_STATUS.UNMAPPED_ACCESS
#define CTRL_INT_ENABLE_UNMAPPED_ACCESS_SHIFT   0
#define CTRL_INT_ENABLE_MEMORY_READ             (1 << 1)             // Latch the host interrupt on INT_STATUS.MEMORY_READ
#define CTRL_INT_ENABLE_MEMORY_READ_SHIFT       1
#define CTRL_INT_ENABLE_MEMORY_WRITE            (1 << 2)             // Latch the host interrupt on INT_STATUS.MEMORY_WRITE
#define CTRL_INT_ENABLE_MEMORY_WRITE_SHIFT      2
#define CTRL_INT_ENABLE_UNK3                    (1 << 3)             // Reads 0 after host writes of ones or zeros
#define CTRL_INT_ENABLE_UNK3_SHIFT              3
#define CTRL_INT_ENABLE_DOORBELL                (1 << 4)             // Latch the host interrupt on a non-zero DOORBELL write
#define CTRL_INT_ENABLE_DOORBELL_SHIFT          4
#define CTRL_INT_ENABLE_UNK1C_ZERO              (1 << 5)             // Latch the host interrupt on INT_STATUS.UNK1C_ZERO
#define CTRL_INT_ENABLE_UNK1C_ZERO_SHIFT        5
#define CTRL_INT_ENABLE_UNK6                    (0x3FFFFFFU << 6)    // Reads 0 after host writes of ones or zeros
#define CTRL_INT_ENABLE_UNK6_SHIFT              6

/* Host interrupt status; write 1 to clear, from the host or the DSP */
#define CTRL_INT_STATUS                         0x0C
#define CTRL_INT_STATUS_UNMAPPED_ACCESS         (1 << 0)             // The core accessed an address without a register or memory, for example 0x9FFD0010
#define CTRL_INT_STATUS_UNMAPPED_ACCESS_SHIFT   0
#define CTRL_INT_STATUS_MEMORY_READ             (1 << 1)             // The core fetched or loaded from ATI memory; register accesses do not count
#define CTRL_INT_STATUS_MEMORY_READ_SHIFT       1
#define CTRL_INT_STATUS_MEMORY_WRITE            (1 << 2)             // The core stored to ATI memory; register accesses do not count
#define CTRL_INT_STATUS_MEMORY_WRITE_SHIFT      2
#define CTRL_INT_STATUS_UNK3                    (1 << 3)             // Reads 0 after host writes of ones or zeros
#define CTRL_INT_STATUS_UNK3_SHIFT              3
#define CTRL_INT_STATUS_DOORBELL                (1 << 4)             // A non-zero write to DOORBELL happened
#define CTRL_INT_STATUS_DOORBELL_SHIFT          4
#define CTRL_INT_STATUS_UNK1C_ZERO              (1 << 5)             // Set by UNK1C.UNK8 = 0; stays set until 1 is written with a non-zero UNK8
#define CTRL_INT_STATUS_UNK1C_ZERO_SHIFT        5
#define CTRL_INT_STATUS_UNK6                    (0x3FFFFFFU << 6)    // Reads 0 after host writes of ones or zeros
#define CTRL_INT_STATUS_UNK6_SHIFT              6

/* Software interrupt word; a non-zero write from the DSP or the host stores it and sets INT_STATUS.DOORBELL */
#define CTRL_DOORBELL                           0x10
#define CTRL_DOORBELL_VALUE                     (0xFFFFFFFFU << 0)   // Last value written
#define CTRL_DOORBELL_VALUE_SHIFT               0

/* Core run control */
#define CTRL_RUN                                0x14
#define CTRL_RUN_RUN                            (1 << 0)             // 0 freezes the core, 1 runs it; out of reset with RUN 0 the core waits at the reset vector
#define CTRL_RUN_RUN_SHIFT                      0
#define CTRL_RUN_UNK1                           (1 << 1)             // Writable, no visible effect
#define CTRL_RUN_UNK1_SHIFT                     1
#define CTRL_RUN_HALT                           (1 << 2)             // Stop the core even with RUN set; resumes in place only when RUN was cleared with it, with RUN set a pending bus access never completes and the core hangs until a reset
#define CTRL_RUN_HALT_SHIFT                     2
#define CTRL_RUN_UNK3                           (0x1FFFFFFFU << 3)   // Reads 0 after host writes of ones or zeros
#define CTRL_RUN_UNK3_SHIFT                     3

/* Read-only status; bits 8, 2:0 read 1 */
#define CTRL_UNK18                              0x18
#define CTRL_UNK18_UNK0                         (0x7 << 0)           // Reads 1 after host writes of ones or zeros
#define CTRL_UNK18_UNK0_SHIFT                   0
#define CTRL_UNK18_UNK3                         (0x1F << 3)          // Reads 0 after host writes of ones or zeros
#define CTRL_UNK18_UNK3_SHIFT                   3
#define CTRL_UNK18_UNK8                         (1 << 8)             // Reads 1 after host writes of ones or zeros
#define CTRL_UNK18_UNK8_SHIFT                   8
#define CTRL_UNK18_UNK9                         (0x7F << 9)          // Reads 0 after host writes of ones or zeros
#define CTRL_UNK18_UNK9_SHIFT                   9
#define CTRL_UNK18_RELEASED                     (1 << 16)            // 0 in reset and while RUN.HALT is set, 1 otherwise
#define CTRL_UNK18_RELEASED_SHIFT               16
#define CTRL_UNK18_UNK17                        (0x7 << 17)          // Reads 0 after host writes of ones or zeros
#define CTRL_UNK18_UNK17_SHIFT                  17
#define CTRL_UNK18_UNK20                        (0x7 << 20)          // Counts bus transactions modulo 8, see DEBUG_UNK34.UNK12
#define CTRL_UNK18_UNK20_SHIFT                  20
#define CTRL_UNK18_UNK23                        (0x1FFU << 23)       // Reads 0 after host writes of ones or zeros
#define CTRL_UNK18_UNK23_SHIFT                  23

/* Writable, reset 0xFF0F; doorbells, semaphores and mailbox writes do not change it */
#define CTRL_UNK1C                              0x1C
#define CTRL_UNK1C_UNK0                         (0x1F << 0)          // Writable, function unknown
#define CTRL_UNK1C_UNK0_SHIFT                   0
#define CTRL_UNK1C_UNK5                         (0x7 << 5)           // Reads 0 after host writes of ones or zeros
#define CTRL_UNK1C_UNK5_SHIFT                   5
#define CTRL_UNK1C_UNK8                         (0xFF << 8)          // INT_STATUS.UNK1C_ZERO is set while this field is 0
#define CTRL_UNK1C_UNK8_SHIFT                   8
#define CTRL_UNK1C_UNK16                        (0xFFFFU << 16)      // Reads 0 after host writes of ones or zeros
#define CTRL_UNK1C_UNK16_SHIFT                  16

extern const DebugRegs ati_dsp_ctrl_debug_regs;
