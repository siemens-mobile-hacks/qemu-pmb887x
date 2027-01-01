#pragma once

#include "qemu/debug-regs.h"

// XBUS
// X-Bus controller
#define XBUS_IO_SIZE                    0x00000200
/* Address windows 1-6 */
#define XBUS_XADRS1_0                   0x00
#define XBUS_XADRS1_1                   0x02
#define XBUS_XADRS1_2                   0x04
#define XBUS_XADRS1_3                   0x06
#define XBUS_XADRS1_4                   0x08
#define XBUS_XADRS1_5                   0x0A
#define XBUS_XADRS1__RGSZ               (0xF << 0)       // Size of the window
#define XBUS_XADRS1__RGSZ_SHIFT         0
#define XBUS_XADRS1__RGSAD              (0xFFF << 4)     // Start address of the window
#define XBUS_XADRS1__RGSAD_SHIFT        4

/* Bus control of the windows 1-6 */
#define XBUS_XBCON1_0                   0x100
#define XBUS_XBCON1_1                   0x102
#define XBUS_XBCON1_2                   0x104
#define XBUS_XBCON1_3                   0x106
#define XBUS_XBCON1_4                   0x108
#define XBUS_XBCON1_5                   0x10A
#define XBUS_XBCON1__MCTC               (0xF << 0)       // Memory cycle time: 15 minus the number of the wait states
#define XBUS_XBCON1__MCTC_SHIFT         0
#define XBUS_XBCON1__BTYP               (1 << 7)         // Bus type
#define XBUS_XBCON1__BTYP_SHIFT         7
#define XBUS_XBCON1__BTYP_DEMUX_8BIT    0x0
#define XBUS_XBCON1__BTYP_DEMUX_16BIT   0x80
#define XBUS_XBCON1__BUSACT             (1 << 10)        // Bus active
#define XBUS_XBCON1__BUSACT_SHIFT       10
#define XBUS_XBCON1__RDYEN              (1 << 12)        // READY enable
#define XBUS_XBCON1__RDYEN_SHIFT        12

extern const DebugRegs c166_xbus_debug_regs;
