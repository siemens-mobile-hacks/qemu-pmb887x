#pragma once

#include "qemu/debug-regs.h"

// JTAG
// JTAG identification code (SPRU671 section 16.1, SPRS197 Table 3-51)
#define JTAG_IO_SIZE                            0x00000008
/* Chip identification */
#define JTAG_OMAP32_ID_0                        0x00

/* ID code */
#define JTAG_IDCODE                             0x04
#define JTAG_IDCODE_FIXED_LSB                   (1 << 0)         // Fixed LSB
#define JTAG_IDCODE_FIXED_LSB_SHIFT             0
#define JTAG_IDCODE_MANUFACTURER_IDENTITY       (0x7FF << 1)     // Manufacturer identity
#define JTAG_IDCODE_MANUFACTURER_IDENTITY_SHIFT 1
#define JTAG_IDCODE_MANUFACTURER_IDENTITY_TI    0x2E
#define JTAG_IDCODE_PART_NUMBER                 (0xFFFF << 12)   // Part number
#define JTAG_IDCODE_PART_NUMBER_SHIFT           12
#define JTAG_IDCODE_PART_NUMBER_OMAP5910        0xB470000
#define JTAG_IDCODE_PART_NUMBER_OMAP310         0xB574000
#define JTAG_IDCODE_VERSION_NUMBER              (0xFU << 28)     // Version number
#define JTAG_IDCODE_VERSION_NUMBER_SHIFT        28

extern const DebugRegs ti_jtag_debug_regs;
