#pragma once

#include "qemu/debug-regs.h"

// EBU
// External bus controller
#define EBU_IO_SIZE                     0x00010000
/* Address windows 1-4 */
#define EBU_ADDRSEL1_0                  0xFE18
#define EBU_ADDRSEL1_1                  0xFE1A
#define EBU_ADDRSEL1_2                  0xFE1C
#define EBU_ADDRSEL1_3                  0xFE1E
#define EBU_ADDRSEL1__RGSZ              (0xF << 0)       // Size of the window
#define EBU_ADDRSEL1__RGSZ_SHIFT        0
#define EBU_ADDRSEL1__RGSAD             (0xFFF << 4)     // Start address of the window
#define EBU_ADDRSEL1__RGSAD_SHIFT       4

/* Bus control outside of the windows */
#define EBU_BUSCON0                     0xFF0C
#define EBU_BUSCON0_MCTC                (0xF << 0)       // Memory cycle time: 15 minus the number of the wait states
#define EBU_BUSCON0_MCTC_SHIFT          0
#define EBU_BUSCON0_RWDC                (1 << 4)         // No read/write delay
#define EBU_BUSCON0_RWDC_SHIFT          4
#define EBU_BUSCON0_MTTC                (1 << 5)         // No tristate wait state
#define EBU_BUSCON0_MTTC_SHIFT          5
#define EBU_BUSCON0_BTYP                (0x3 << 6)       // Bus type
#define EBU_BUSCON0_BTYP_SHIFT          6
#define EBU_BUSCON0_BTYP_DEMUX_8BIT     0x0
#define EBU_BUSCON0_BTYP_DEMUX_16BIT    0x80
#define EBU_BUSCON0_EWEN                (1 << 8)         // Early write
#define EBU_BUSCON0_EWEN_SHIFT          8
#define EBU_BUSCON0_ALECTL              (1 << 9)         // Lengthened ALE
#define EBU_BUSCON0_ALECTL_SHIFT        9
#define EBU_BUSCON0_BUSACT              (1 << 10)        // Bus active
#define EBU_BUSCON0_BUSACT_SHIFT        10
#define EBU_BUSCON0_BSWC                (1 << 11)        // Tristate wait state between two windows
#define EBU_BUSCON0_BSWC_SHIFT          11
#define EBU_BUSCON0_RDYEN               (1 << 12)        // READY input enable
#define EBU_BUSCON0_RDYEN_SHIFT         12
#define EBU_BUSCON0_CSREN               (1 << 14)        // Read chip select enable
#define EBU_BUSCON0_CSREN_SHIFT         14
#define EBU_BUSCON0_CSWEN               (1 << 15)        // Write chip select enable
#define EBU_BUSCON0_CSWEN_SHIFT         15

/* Bus control of the windows 1-4 */
#define EBU_BUSCON1_0                   0xFF14
#define EBU_BUSCON1_1                   0xFF16
#define EBU_BUSCON1_2                   0xFF18
#define EBU_BUSCON1_3                   0xFF1A
#define EBU_BUSCON1__MCTC               (0xF << 0)       // Memory cycle time: 15 minus the number of the wait states
#define EBU_BUSCON1__MCTC_SHIFT         0
#define EBU_BUSCON1__RWDC               (1 << 4)         // No read/write delay
#define EBU_BUSCON1__RWDC_SHIFT         4
#define EBU_BUSCON1__MTTC               (1 << 5)         // No tristate wait state
#define EBU_BUSCON1__MTTC_SHIFT         5
#define EBU_BUSCON1__BTYP               (0x3 << 6)       // Bus type
#define EBU_BUSCON1__BTYP_SHIFT         6
#define EBU_BUSCON1__BTYP_DEMUX_8BIT    0x0
#define EBU_BUSCON1__BTYP_DEMUX_16BIT   0x80
#define EBU_BUSCON1__EWEN               (1 << 8)         // Early write
#define EBU_BUSCON1__EWEN_SHIFT         8
#define EBU_BUSCON1__ALECTL             (1 << 9)         // Lengthened ALE
#define EBU_BUSCON1__ALECTL_SHIFT       9
#define EBU_BUSCON1__BUSACT             (1 << 10)        // Bus active
#define EBU_BUSCON1__BUSACT_SHIFT       10
#define EBU_BUSCON1__BSWC               (1 << 11)        // Tristate wait state between two windows
#define EBU_BUSCON1__BSWC_SHIFT         11
#define EBU_BUSCON1__RDYEN              (1 << 12)        // READY input enable
#define EBU_BUSCON1__RDYEN_SHIFT        12
#define EBU_BUSCON1__CSREN              (1 << 14)        // Read chip select enable
#define EBU_BUSCON1__CSREN_SHIFT        14
#define EBU_BUSCON1__CSWEN              (1 << 15)        // Write chip select enable
#define EBU_BUSCON1__CSWEN_SHIFT        15

extern const DebugRegs c166_ebu_debug_regs;
