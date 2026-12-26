#pragma once

#include "qemu/debug-regs.h"

// PORT
// Ports P0-P8 of the C167 (C167CR User's Manual) with the function selection of the E-GOLD
#define PORT_IO_SIZE    0x00010000
/* Port P0 direction, low byte */
#define PORT_DP0L       0xF100

/* Port P0 direction, high byte */
#define PORT_DP0H       0xF102

/* Port P1 direction, low byte */
#define PORT_DP1L       0xF104

/* Port P1 direction, high byte */
#define PORT_DP1H       0xF106

/* Port P3 function selection, bit 0 */
#define PORT_P3ALT0     0xF124

/* Port P3 function selection, bit 1 */
#define PORT_P3ALT1     0xF126

/* Port P7 function selection, bit 0 */
#define PORT_P7ALT0     0xF130

/* Port P7 function selection, bit 1 */
#define PORT_P7ALT1     0xF132

/* Port P8 function selection, bit 0 */
#define PORT_P8ALT0     0xF134

/* Port P8 function selection, bit 1 */
#define PORT_P8ALT1     0xF136

/* Port P0 data, low byte */
#define PORT_P0L        0xFF00

/* Port P0 data, high byte */
#define PORT_P0H        0xFF02

/* Port P1 data, low byte */
#define PORT_P1L        0xFF04

/* Port P1 data, high byte */
#define PORT_P1H        0xFF06

/* Port P5 data */
#define PORT_P5         0xFFA2

/* Port P2 data */
#define PORT_P2         0xFFC0

/* Port P2 direction */
#define PORT_DP2        0xFFC2

/* Port P3 data */
#define PORT_P3         0xFFC4

/* Port P3 direction */
#define PORT_DP3        0xFFC6

/* Port P4 data */
#define PORT_P4         0xFFC8

/* Port P4 direction */
#define PORT_DP4        0xFFCA

/* Port P6 data */
#define PORT_P6         0xFFCC

/* Port P6 direction */
#define PORT_DP6        0xFFCE

/* Port P7 data */
#define PORT_P7         0xFFD0

/* Port P7 direction */
#define PORT_DP7        0xFFD2

/* Port P8 data */
#define PORT_P8         0xFFD4

/* Port P8 direction */
#define PORT_DP8        0xFFD6

extern const DebugRegs c166_port_debug_regs;
