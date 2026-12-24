#pragma once

#include "qemu/bitops.h"
#include "qemu/debug-regs.h"

// L2F50021P00
// Epson L2F50021P00 176x220 MD-TFD LCD module with RGB input and serial command port
/* One parameter; the SX1 driver sends 0x05 */
#define L2F50021P00_UNK07                       0x07

/* Column address set */
#define L2F50021P00_CASET                       0x15
#define L2F50021P00_CASET_END_HIGH              BIT(0)                   // End column bit 8
#define L2F50021P00_CASET_END_HIGH_SHIFT        0
#define L2F50021P00_CASET_END_LOW               MAKE_64BIT_MASK(8, 8)    // End column bits 7-0
#define L2F50021P00_CASET_END_LOW_SHIFT         8
#define L2F50021P00_CASET_START_HIGH            BIT(16)                  // Start column bit 8
#define L2F50021P00_CASET_START_HIGH_SHIFT      16
#define L2F50021P00_CASET_START_LOW             MAKE_64BIT_MASK(24, 8)   // Start column bits 7-0
#define L2F50021P00_CASET_START_LOW_SHIFT       24

/* Four parameters in the CASET format */
#define L2F50021P00_UNK16                       0x16

/* No operation */
#define L2F50021P00_NOP                         0x25

/* Memory write */
#define L2F50021P00_RAMWR                       0x5C

/* Memory read */
#define L2F50021P00_RAMRD                       0x5D

/* EEPROM control enable */
#define L2F50021P00_EPCTIN                      0x61

/* EEPROM control disable */
#define L2F50021P00_EPCTOUT                     0x62

/* Power IC instruction and EVR value for the EEPROM */
#define L2F50021P00_EPSRWR                      0x63
#define L2F50021P00_EPSRWR_EVR                  MAKE_64BIT_MASK(0, 8)    // EVR value
#define L2F50021P00_EPSRWR_EVR_SHIFT            0
#define L2F50021P00_EPSRWR_INSTRUCTION          MAKE_64BIT_MASK(8, 8)    // Power IC instruction
#define L2F50021P00_EPSRWR_INSTRUCTION_SHIFT    8

/* Transfer the instruction and EVR value to the power IC */
#define L2F50021P00_EPMWR                       0x64

/* Read the power IC EEPROM into the EVR value register */
#define L2F50021P00_EPMRD                       0x65

/* Read the power IC register */
#define L2F50021P00_EPSRRD                      0x66

/* Page address set */
#define L2F50021P00_PASET                       0x75
#define L2F50021P00_PASET_END                   MAKE_64BIT_MASK(0, 8)    // End page
#define L2F50021P00_PASET_END_SHIFT             0
#define L2F50021P00_PASET_START                 MAKE_64BIT_MASK(8, 8)    // Start page
#define L2F50021P00_PASET_START_SHIFT           8

/* Four parameters */
#define L2F50021P00_UNK76                       0x76

/* Sleep out */
#define L2F50021P00_SLPOUT                      0x94

/* Sleep in */
#define L2F50021P00_SLPIN                       0x95

/* Normal image */
#define L2F50021P00_DISNOR                      0xA6

/* Inverted image */
#define L2F50021P00_DISINV                      0xA7

/* Partial display in */
#define L2F50021P00_PTLIN                       0xA8
#define L2F50021P00_PTLIN_END_PAGE              MAKE_64BIT_MASK(0, 8)    // End page - 1
#define L2F50021P00_PTLIN_END_PAGE_SHIFT        0
#define L2F50021P00_PTLIN_START_PAGE            MAKE_64BIT_MASK(8, 8)    // Start page - 1
#define L2F50021P00_PTLIN_START_PAGE_SHIFT      8

/* Partial display out */
#define L2F50021P00_PTLOUT                      0xA9

/* Area scroll set */
#define L2F50021P00_ASCSET                      0xAA
#define L2F50021P00_ASCSET_MODE                 MAKE_64BIT_MASK(0, 2)    // Area scroll mode
#define L2F50021P00_ASCSET_MODE_SHIFT           0
#define L2F50021P00_ASCSET_MODE_CENTER          0x0
#define L2F50021P00_ASCSET_MODE_TOP             0x1
#define L2F50021P00_ASCSET_MODE_BOTTOM          0x2
#define L2F50021P00_ASCSET_MODE_FULL            0x3
#define L2F50021P00_ASCSET_SPECIFIED_PAGE       MAKE_64BIT_MASK(8, 8)    // Display pages - bottom fixed pages - 1
#define L2F50021P00_ASCSET_SPECIFIED_PAGE_SHIFT 8
#define L2F50021P00_ASCSET_END_PAGE             MAKE_64BIT_MASK(16, 8)   // Area scroll end page
#define L2F50021P00_ASCSET_END_PAGE_SHIFT       16
#define L2F50021P00_ASCSET_START_PAGE           MAKE_64BIT_MASK(24, 8)   // Area scroll start page
#define L2F50021P00_ASCSET_START_PAGE_SHIFT     24

/* Scroll start page */
#define L2F50021P00_SCSTART                     0xAB
#define L2F50021P00_SCSTART_START_PAGE          MAKE_64BIT_MASK(0, 8)    // Top scroll page
#define L2F50021P00_SCSTART_START_PAGE_SHIFT    0

/* Display off */
#define L2F50021P00_DISOFF                      0xAE

/* Display on */
#define L2F50021P00_DISON                       0xAF

/* Data control: data mode of the MPU interface */
#define L2F50021P00_DATCTL                      0xBC
#define L2F50021P00_DATCTL_MODE_565_8           BIT(0)                   // 565 mode-8
#define L2F50021P00_DATCTL_MODE_565_8_SHIFT     0
#define L2F50021P00_DATCTL_MODE                 MAKE_64BIT_MASK(12, 2)   // Data mode
#define L2F50021P00_DATCTL_MODE_SHIFT           12
#define L2F50021P00_DATCTL_MODE_MODE_666_8      0x0
#define L2F50021P00_DATCTL_MODE_MODE_332_8      0x1000
#define L2F50021P00_DATCTL_MODE_MODE_565_16     0x2000
#define L2F50021P00_DATCTL_MODE_MODE_444_8      0x3000

/* Power IC EVR control: 0x80 then an EVR value, 0x9D up, 0x9C down */
#define L2F50021P00_VOLCTR                      0xC6

/* Display control: grayscale periods, alternation, duty, pages (10 or 11 parameters) */
#define L2F50021P00_DISCTL                      0xCA

/* 64-grayscale control pulse positions (63 pairs of parameters) */
#define L2F50021P00_GCP64                       0xCB

/* 16-grayscale control pulse positions (15 parameters) */
#define L2F50021P00_GCP16                       0xCC

/* Grayscale set */
#define L2F50021P00_GSSET                       0xCD
#define L2F50021P00_GSSET_GRAYSCALE             MAKE_64BIT_MASK(0, 2)    // Number of grayscales
#define L2F50021P00_GSSET_GRAYSCALE_SHIFT       0
#define L2F50021P00_GSSET_GRAYSCALE_GRAY_64     0x0
#define L2F50021P00_GSSET_GRAYSCALE_GRAY_16     0x1
#define L2F50021P00_GSSET_GRAYSCALE_GRAY_2      0x2

extern const DebugRegs l2f50021p00_debug_regs;
