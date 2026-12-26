#pragma once

#include "qemu/debug-regs.h"

// PORT
// Ports P0-P8 (C167CR User's Manual) with function selection
#define PORT_IO_SIZE    0x00001000
/* Port P0 direction, low byte */
#define PORT_DP0L       0x00

/* Port P0 direction, high byte */
#define PORT_DP0H       0x02

/* Port P1 direction, low byte */
#define PORT_DP1L       0x04

/* Port P1 direction, high byte */
#define PORT_DP1H       0x06

/* Port P3 function selection, bit 0 */
#define PORT_P3ALT0     0x24

/* Port P3 function selection, bit 1 */
#define PORT_P3ALT1     0x26

/* Port P7 function selection, bit 0 */
#define PORT_P7ALT0     0x30

/* Port P7 function selection, bit 1 */
#define PORT_P7ALT1     0x32

/* Port P8 function selection, bit 0 */
#define PORT_P8ALT0     0x34

/* Port P8 function selection, bit 1 */
#define PORT_P8ALT1     0x36

/* Port P0 data, low byte */
#define PORT_P0L        0xE00

/* Port P0 data, high byte */
#define PORT_P0H        0xE02

/* Port P1 data, low byte */
#define PORT_P1L        0xE04

/* Port P1 data, high byte */
#define PORT_P1H        0xE06

/* Port P5 data */
#define PORT_P5         0xEA2

/* Port P2 data */
#define PORT_P2         0xEC0

/* Port P2 direction */
#define PORT_DP2        0xEC2

/* Port P3 data */
#define PORT_P3         0xEC4

/* Port P3 direction */
#define PORT_DP3        0xEC6

/* Port P4 data */
#define PORT_P4         0xEC8

/* Port P4 direction */
#define PORT_DP4        0xECA

/* Port P6 data */
#define PORT_P6         0xECC

/* Port P6 direction */
#define PORT_DP6        0xECE

/* Port P7 data */
#define PORT_P7         0xED0

/* Port P7 direction */
#define PORT_DP7        0xED2

/* Port P8 data */
#define PORT_P8         0xED4

/* Port P8 direction */
#define PORT_DP8        0xED6

extern const DebugRegs c166_port_debug_regs;
