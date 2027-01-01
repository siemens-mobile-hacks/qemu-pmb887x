#pragma once

#include "qemu/bitops.h"
#include "qemu/debug-regs.h"

// TEA5767HN
// NXP TEA5767HN low-power FM stereo radio
#define TEA5767HN_I2C_ADDR                      0x60

/* Write mode, 1st data byte */
#define TEA5767HN_WRITE_BYTE_1                  0x00
#define TEA5767HN_WRITE_BYTE_1_PLL_13_08        MAKE_64BIT_MASK(0, 6)    // Setting of synthesizer programmable counter for search or preset
#define TEA5767HN_WRITE_BYTE_1_PLL_13_08_SHIFT  0
#define TEA5767HN_WRITE_BYTE_1_SM               BIT(6)                   // Search mode: if SM = 1 then in search mode
#define TEA5767HN_WRITE_BYTE_1_SM_SHIFT         6
#define TEA5767HN_WRITE_BYTE_1_MUTE             BIT(7)                   // If MUTE = 1 then L and R audio are muted
#define TEA5767HN_WRITE_BYTE_1_MUTE_SHIFT       7

/* Write mode, 2nd data byte */
#define TEA5767HN_WRITE_BYTE_2                  0x01
#define TEA5767HN_WRITE_BYTE_2_PLL_07_00        MAKE_64BIT_MASK(0, 8)    // Setting of synthesizer programmable counter for search or preset
#define TEA5767HN_WRITE_BYTE_2_PLL_07_00_SHIFT  0

/* Write mode, 3rd data byte */
#define TEA5767HN_WRITE_BYTE_3                  0x02
#define TEA5767HN_WRITE_BYTE_3_SWP1             BIT(0)                   // Software programmable port 1: if SWP1 = 1 then port 1 is HIGH
#define TEA5767HN_WRITE_BYTE_3_SWP1_SHIFT       0
#define TEA5767HN_WRITE_BYTE_3_ML               BIT(1)                   // Mute Left: if ML = 1 then the left audio channel is muted and forced mono
#define TEA5767HN_WRITE_BYTE_3_ML_SHIFT         1
#define TEA5767HN_WRITE_BYTE_3_MR               BIT(2)                   // Mute Right: if MR = 1 then the right audio channel is muted and forced mono
#define TEA5767HN_WRITE_BYTE_3_MR_SHIFT         2
#define TEA5767HN_WRITE_BYTE_3_MS               BIT(3)                   // Mono to Stereo: if MS = 1 then forced mono; if MS = 0 then stereo ON
#define TEA5767HN_WRITE_BYTE_3_MS_SHIFT         3
#define TEA5767HN_WRITE_BYTE_3_HLSI             BIT(4)                   // High/Low Side Injection: if HLSI = 1 then high side LO injection
#define TEA5767HN_WRITE_BYTE_3_HLSI_SHIFT       4
#define TEA5767HN_WRITE_BYTE_3_SSL              MAKE_64BIT_MASK(5, 2)    // Search Stop Level
#define TEA5767HN_WRITE_BYTE_3_SSL_SHIFT        5
#define TEA5767HN_WRITE_BYTE_3_SSL_NOT_ALLOWED  0x0
#define TEA5767HN_WRITE_BYTE_3_SSL_LOW          0x20
#define TEA5767HN_WRITE_BYTE_3_SSL_MID          0x40
#define TEA5767HN_WRITE_BYTE_3_SSL_HIGH         0x60
#define TEA5767HN_WRITE_BYTE_3_SUD              BIT(7)                   // Search Up/Down: if SUD = 1 then search up; if SUD = 0 then search down
#define TEA5767HN_WRITE_BYTE_3_SUD_SHIFT        7

/* Write mode, 4th data byte */
#define TEA5767HN_WRITE_BYTE_4                  0x03
#define TEA5767HN_WRITE_BYTE_4_SI               BIT(0)                   // Search Indicator: if SI = 1 then pin SWPORT1 is output for the ready flag
#define TEA5767HN_WRITE_BYTE_4_SI_SHIFT         0
#define TEA5767HN_WRITE_BYTE_4_SNC              BIT(1)                   // Stereo Noise Cancelling: if SNC = 1 then stereo noise cancelling is ON
#define TEA5767HN_WRITE_BYTE_4_SNC_SHIFT        1
#define TEA5767HN_WRITE_BYTE_4_HCC              BIT(2)                   // High Cut Control: if HCC = 1 then high cut control is ON
#define TEA5767HN_WRITE_BYTE_4_HCC_SHIFT        2
#define TEA5767HN_WRITE_BYTE_4_SMUTE            BIT(3)                   // Soft Mute: if SMUTE = 1 then soft mute is ON
#define TEA5767HN_WRITE_BYTE_4_SMUTE_SHIFT      3
#define TEA5767HN_WRITE_BYTE_4_XTAL             BIT(4)                   // Clock frequency, see PLLREF
#define TEA5767HN_WRITE_BYTE_4_XTAL_SHIFT       4
#define TEA5767HN_WRITE_BYTE_4_BL               BIT(5)                   // Band Limits: if BL = 1 then Japanese FM band; if BL = 0 then US/Europe FM band
#define TEA5767HN_WRITE_BYTE_4_BL_SHIFT         5
#define TEA5767HN_WRITE_BYTE_4_STBY             BIT(6)                   // Standby: if STBY = 1 then in Standby mode
#define TEA5767HN_WRITE_BYTE_4_STBY_SHIFT       6
#define TEA5767HN_WRITE_BYTE_4_SWP2             BIT(7)                   // Software programmable port 2: if SWP2 = 1 then port 2 is HIGH
#define TEA5767HN_WRITE_BYTE_4_SWP2_SHIFT       7

/* Write mode, 5th data byte */
#define TEA5767HN_WRITE_BYTE_5                  0x04
#define TEA5767HN_WRITE_BYTE_5_DTC              BIT(6)                   // If DTC = 1 then the de-emphasis time constant is 75 us; if DTC = 0 then 50 us
#define TEA5767HN_WRITE_BYTE_5_DTC_SHIFT        6
#define TEA5767HN_WRITE_BYTE_5_PLLREF           BIT(7)                   // If PLLREF = 1 then the 6.5 MHz reference frequency for the PLL is enabled
#define TEA5767HN_WRITE_BYTE_5_PLLREF_SHIFT     7

/* Read mode, 1st data byte */
#define TEA5767HN_READ_BYTE_1                   0x05
#define TEA5767HN_READ_BYTE_1_PLL_13_08         MAKE_64BIT_MASK(0, 6)    // Setting of synthesizer programmable counter after search or preset
#define TEA5767HN_READ_BYTE_1_PLL_13_08_SHIFT   0
#define TEA5767HN_READ_BYTE_1_BLF               BIT(6)                   // Band Limit Flag: if BLF = 1 then the band limit has been reached
#define TEA5767HN_READ_BYTE_1_BLF_SHIFT         6
#define TEA5767HN_READ_BYTE_1_RF                BIT(7)                   // Ready Flag: if RF = 1 then a station has been found or the band limit has been reached
#define TEA5767HN_READ_BYTE_1_RF_SHIFT          7

/* Read mode, 2nd data byte */
#define TEA5767HN_READ_BYTE_2                   0x06
#define TEA5767HN_READ_BYTE_2_PLL_07_00         MAKE_64BIT_MASK(0, 8)    // Setting of synthesizer programmable counter after search or preset
#define TEA5767HN_READ_BYTE_2_PLL_07_00_SHIFT   0

/* Read mode, 3rd data byte */
#define TEA5767HN_READ_BYTE_3                   0x07
#define TEA5767HN_READ_BYTE_3_IF                MAKE_64BIT_MASK(0, 7)    // IF counter result
#define TEA5767HN_READ_BYTE_3_IF_SHIFT          0
#define TEA5767HN_READ_BYTE_3_STEREO            BIT(7)                   // Stereo indication: if STEREO = 1 then stereo reception; if STEREO = 0 then mono reception
#define TEA5767HN_READ_BYTE_3_STEREO_SHIFT      7

/* Read mode, 4th data byte */
#define TEA5767HN_READ_BYTE_4                   0x08
#define TEA5767HN_READ_BYTE_4_CI                MAKE_64BIT_MASK(1, 3)    // Chip Identification: these bits have to be set to logic 0
#define TEA5767HN_READ_BYTE_4_CI_SHIFT          1
#define TEA5767HN_READ_BYTE_4_LEV               MAKE_64BIT_MASK(4, 4)    // Level ADC output
#define TEA5767HN_READ_BYTE_4_LEV_SHIFT         4

/* Read mode, 5th data byte: reserved for future extensions, internally set to logic 0 */
#define TEA5767HN_READ_BYTE_5                   0x09

extern const DebugRegs tea5767hn_debug_regs;
