#pragma once

#include "qemu/bitops.h"
#include "qemu/debug-regs.h"

// S1D19XXX
// Epson S1D19000 series TFT LCD controller, 240x320
/* No operation */
#define S1D19XXX_NOP                        0x00

/* Software reset */
#define S1D19XXX_SWRESET                    0x01

/* Read display ID */
#define S1D19XXX_RDDIDIF                    0x04

/* Read display status */
#define S1D19XXX_RDDST                      0x09

/* Sleep in */
#define S1D19XXX_SLPIN                      0x10

/* Sleep out */
#define S1D19XXX_SLPOUT                     0x11

/* Partial display mode on */
#define S1D19XXX_PTLON                      0x12

/* Normal display mode on */
#define S1D19XXX_NORON                      0x13

/* Gamma curve select */
#define S1D19XXX_GAMSET                     0x26

/* Display off */
#define S1D19XXX_DISOFF                     0x28

/* Display on */
#define S1D19XXX_DISON                      0x29

/* Column address set */
#define S1D19XXX_CASET                      0x2A

/* Page address set */
#define S1D19XXX_PASET                      0x2B

/* Video memory write */
#define S1D19XXX_RAMWR                      0x2C

/* Color lookup table: 32 red, 64 green and 32 blue values */
#define S1D19XXX_RGBSET                     0x2D

/* Video memory read */
#define S1D19XXX_RAMRD                      0x2E

/* Partial area */
#define S1D19XXX_PTLAR                      0x30

/* Tearing-effect output off */
#define S1D19XXX_TEOFF                      0x34

/* Tearing-effect output on */
#define S1D19XXX_TEON                       0x35
#define S1D19XXX_TEON_MODE                  BIT(0)                   // Output mode
#define S1D19XXX_TEON_MODE_SHIFT            0
#define S1D19XXX_TEON_MODE_FRAME            0x0
#define S1D19XXX_TEON_MODE_FRAME_AND_LINE   0x1

/* Memory access control */
#define S1D19XXX_MADCTL                     0x36
#define S1D19XXX_MADCTL_B0                  BIT(0)                   // Turns the picture upside down
#define S1D19XXX_MADCTL_B0_SHIFT            0
#define S1D19XXX_MADCTL_BGR                 BIT(3)                   // RGB order of the source output
#define S1D19XXX_MADCTL_BGR_SHIFT           3
#define S1D19XXX_MADCTL_B4                  BIT(4)                   // Direction of the refresh, the picture stays the same
#define S1D19XXX_MADCTL_B4_SHIFT            4
#define S1D19XXX_MADCTL_VERTICAL            BIT(5)                   // Column addresses run in vertical direction, page addresses in horizontal direction
#define S1D19XXX_MADCTL_VERTICAL_SHIFT      5
#define S1D19XXX_MADCTL_RIGHT_TO_LEFT       BIT(6)                   // Horizontal address 0 is at the right edge
#define S1D19XXX_MADCTL_RIGHT_TO_LEFT_SHIFT 6
#define S1D19XXX_MADCTL_BOTTOM_TO_TOP       BIT(7)                   // Vertical address 0 is at the bottom edge
#define S1D19XXX_MADCTL_BOTTOM_TO_TOP_SHIFT 7

/* Interface pixel format */
#define S1D19XXX_COLMOD                     0x3A
#define S1D19XXX_COLMOD_FORMAT              MAKE_64BIT_MASK(0, 3)    // Color mode
#define S1D19XXX_COLMOD_FORMAT_SHIFT        0
#define S1D19XXX_COLMOD_FORMAT_444          0x3
#define S1D19XXX_COLMOD_FORMAT_565          0x5
#define S1D19XXX_COLMOD_FORMAT_666          0x6
#define S1D19XXX_COLMOD_FORMAT_888          0x7

/* Display control: clocks per line, lines per frame and visible lines come first */
#define S1D19XXX_DISCTL                     0xB0

/* Interface mode select */
#define S1D19XXX_IFMOD                      0xC2

#define S1D19XXX_UNKC6                      0xC6

#define S1D19XXX_UNKC7                      0xC7

/* Gamma curves, 32 parameters each */
#define S1D19XXX_GCPSET(n)                  (0xF0 + ((n) * 0x1))

extern const DebugRegs s1d19xxx_debug_regs;
