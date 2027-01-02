#pragma once

#include "qemu/debug-regs.h"

// PORT
// Ports P0-P8 (C167CR User's Manual) with function selection
#define PORT_IO_SIZE            0x00001000
/* Port P0 direction, low byte */
#define PORT_DP0L               0x00

/* Port P0 direction, high byte */
#define PORT_DP0H               0x02

/* Port P1 direction, low byte */
#define PORT_DP1L               0x04

/* Port P1 direction, high byte */
#define PORT_DP1H               0x06

/* Port P3 function selection, bit 0 */
#define PORT_P3ALT0             0x24

/* Port P3 function selection, bit 1 */
#define PORT_P3ALT1             0x26

/* Port P4 function selection, bit 0 */
#define PORT_P4ALT0             0x28

/* Port P4 function selection, bit 1 */
#define PORT_P4ALT1             0x2A

/* Port P6 function selection, bit 0 */
#define PORT_P6ALT0             0x2C

/* Port P6 function selection, bit 1 */
#define PORT_P6ALT1             0x2E

/* Port P7 function selection, bit 0 */
#define PORT_P7ALT0             0x30

/* Port P7 function selection, bit 1 */
#define PORT_P7ALT1             0x32

/* Port P8 function selection, bit 0 */
#define PORT_P8ALT0             0x34

/* Port P8 function selection, bit 1 */
#define PORT_P8ALT1             0x36

/* Inputs of the keypad module */
#define PORT_PADIE              0x9A
#define PORT_PADIE_UNK0         (0x1F << 0)
#define PORT_PADIE_UNK0_SHIFT   0
#define PORT_PADIE_KP6          (1 << 5)     // Input KP6
#define PORT_PADIE_KP6_SHIFT    5
#define PORT_PADIE_KP7          (1 << 6)     // Input KP7
#define PORT_PADIE_KP7_SHIFT    6
#define PORT_PADIE_KP8          (1 << 7)     // Input KP8
#define PORT_PADIE_KP8_SHIFT    7
#define PORT_PADIE_KP9          (1 << 8)     // Input KP9
#define PORT_PADIE_KP9_SHIFT    8

/* Open-drain outputs of the pads */
#define PORT_PADOD              0x9C
#define PORT_PADOD_UNK0         (0x1F << 0)
#define PORT_PADOD_UNK0_SHIFT   0
#define PORT_PADOD_UNK5         (1 << 5)     // Probably the open-drain output of SCL of the I2C, not proven
#define PORT_PADOD_UNK5_SHIFT   5
#define PORT_PADOD_SDA          (1 << 6)     // Open-drain output of SDA of the I2C
#define PORT_PADOD_SDA_SHIFT    6

/* Pull-ups of the pads */
#define PORT_PADPU              0x9E
#define PORT_PADPU_KP6          (1 << 0)     // Pull-up of KP6
#define PORT_PADPU_KP6_SHIFT    0
#define PORT_PADPU_KP7          (1 << 1)     // Pull-up of KP7
#define PORT_PADPU_KP7_SHIFT    1
#define PORT_PADPU_KP8          (1 << 2)     // Pull-up of KP8
#define PORT_PADPU_KP8_SHIFT    2
#define PORT_PADPU_KP9          (1 << 3)     // Pull-up of KP9
#define PORT_PADPU_KP9_SHIFT    3
#define PORT_PADPU_P3_10        (1 << 4)     // Pull-up of P3.10
#define PORT_PADPU_P3_10_SHIFT  4

/* Port P0 data, low byte */
#define PORT_P0L                0xE00

/* Port P0 data, high byte */
#define PORT_P0H                0xE02

/* Port P1 data, low byte */
#define PORT_P1L                0xE04

/* Port P1 data, high byte */
#define PORT_P1H                0xE06

/* Port P5 data */
#define PORT_P5                 0xEA2

/* Port P2 data */
#define PORT_P2                 0xEC0

/* Port P2 direction */
#define PORT_DP2                0xEC2

/* Port P3 data */
#define PORT_P3                 0xEC4

/* Port P3 direction */
#define PORT_DP3                0xEC6

/* Port P4 data */
#define PORT_P4                 0xEC8

/* Port P4 direction */
#define PORT_DP4                0xECA

/* Port P6 data */
#define PORT_P6                 0xECC

/* Port P6 direction */
#define PORT_DP6                0xECE

/* Port P7 data */
#define PORT_P7                 0xED0

/* Port P7 direction */
#define PORT_DP7                0xED2

/* Port P8 data */
#define PORT_P8                 0xED4

/* Port P8 direction */
#define PORT_DP8                0xED6

extern const DebugRegs c166_port_debug_regs;
