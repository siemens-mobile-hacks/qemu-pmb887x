#pragma once

#include "qemu/bitops.h"
#include "qemu/debug-regs.h"

// D0950
// Siemens power supply and audio ASIC Salzburg (D0950)
#define D0950_I2C_ADDR                          0x31

/* Status, read once at start-up */
#define D0950_STATUS                            0x00

/* Interrupt status 1 */
#define D0950_INT_STATUS1                       0x01
#define D0950_INT_STATUS1_UNK0                  BIT(0)                   // Ends in charge state 2
#define D0950_INT_STATUS1_UNK0_SHIFT            0
#define D0950_INT_STATUS1_UNK2                  BIT(2)                   // Fatal event
#define D0950_INT_STATUS1_UNK2_SHIFT            2
#define D0950_INT_STATUS1_MEASURE_DONE          BIT(3)                   // Result is ready in MEASURE
#define D0950_INT_STATUS1_MEASURE_DONE_SHIFT    3

/* Interrupt status 2 */
#define D0950_INT_STATUS2                       0x02
#define D0950_INT_STATUS2_UNK1                  BIT(1)                   // Stops charging, fatal event
#define D0950_INT_STATUS2_UNK1_SHIFT            1
#define D0950_INT_STATUS2_UNK2                  BIT(2)                   // Stops charging
#define D0950_INT_STATUS2_UNK2_SHIFT            2
#define D0950_INT_STATUS2_UNK4                  BIT(4)                   // Ends in charge state 3
#define D0950_INT_STATUS2_UNK4_SHIFT            4

/* Written with 0x32 at start-up */
#define D0950_UNK03                             0x03

/* Written with 0x01 at start-up */
#define D0950_UNK04                             0x04

/* Written with 0x95 at start-up */
#define D0950_UNK07                             0x07
#define D0950_UNK07_UNK0                        BIT(0)                   // Set and cleared on its own
#define D0950_UNK07_UNK0_SHIFT                  0

/* Written with 0x08 at start-up */
#define D0950_UNK09                             0x09
#define D0950_UNK09_UNK0                        BIT(0)                   // Set and cleared on its own
#define D0950_UNK09_UNK0_SHIFT                  0

/* Charging and measurement */
#define D0950_CHARGE                            0x0A
#define D0950_CHARGE_CHANNEL                    MAKE_64BIT_MASK(0, 2)    // Measurement channel
#define D0950_CHARGE_CHANNEL_SHIFT              0
#define D0950_CHARGE_CHARGE_EN                  BIT(3)                   // Charging enable
#define D0950_CHARGE_CHARGE_EN_SHIFT            3
#define D0950_CHARGE_UNK4                       BIT(4)                   // Set with every measurement channel
#define D0950_CHARGE_UNK4_SHIFT                 4
#define D0950_CHARGE_MEASURE_START              BIT(7)                   // Start a measurement
#define D0950_CHARGE_MEASURE_START_SHIFT        7

/* Written with 0x80 before a measurement, then holds the result */
#define D0950_MEASURE                           0x0B

/* Audio enables */
#define D0950_AUDIO_CTRL                        0x10
#define D0950_AUDIO_CTRL_UNK4                   BIT(4)                   // Zero in every profile
#define D0950_AUDIO_CTRL_UNK4_SHIFT             4
#define D0950_AUDIO_CTRL_RING_EN                BIT(5)                   // RING_IN input
#define D0950_AUDIO_CTRL_RING_EN_SHIFT          5
#define D0950_AUDIO_CTRL_UNK6                   BIT(6)                   // Strobe that applies UNK17 and UNK1E
#define D0950_AUDIO_CTRL_UNK6_SHIFT             6
#define D0950_AUDIO_CTRL_MONO_EN                BIT(7)                   // Mono amplifier (MONO1, MONO2)
#define D0950_AUDIO_CTRL_MONO_EN_SHIFT          7

/* Audio path enables */
#define D0950_AUDIO_POWER                       0x11
#define D0950_AUDIO_POWER_UNK3                  BIT(3)                   // Zero in every profile
#define D0950_AUDIO_POWER_UNK3_SHIFT            3
#define D0950_AUDIO_POWER_UNK4                  BIT(4)                   // Zero in every profile
#define D0950_AUDIO_POWER_UNK4_SHIFT            4
#define D0950_AUDIO_POWER_UNK5                  BIT(5)                   // Set for AUDI_B
#define D0950_AUDIO_POWER_UNK5_SHIFT            5
#define D0950_AUDIO_POWER_UNK6                  BIT(6)                   // Set for the DAC and for AUDI_C to stereo
#define D0950_AUDIO_POWER_UNK6_SHIFT            6
#define D0950_AUDIO_POWER_UNK7                  BIT(7)                   // Set with stereo output or DAC; switched on and off first
#define D0950_AUDIO_POWER_UNK7_SHIFT            7

/* DAC control */
#define D0950_DAC_CTRL                          0x12
#define D0950_DAC_CTRL_UNK1                     BIT(1)                   // Set together with MIX_13 = 0x03
#define D0950_DAC_CTRL_UNK1_SHIFT               1
#define D0950_DAC_CTRL_RATE                     MAKE_64BIT_MASK(3, 2)    // Sample rate range
#define D0950_DAC_CTRL_RATE_SHIFT               3
#define D0950_DAC_CTRL_RATE_FROM_22050          0x0
#define D0950_DAC_CTRL_RATE_16000               0x8
#define D0950_DAC_CTRL_RATE_UP_TO_12000         0x10
#define D0950_DAC_CTRL_DAC_EN                   BIT(7)                   // DAC enable
#define D0950_DAC_CTRL_DAC_EN_SHIFT             7

/* Mixer: 0x03 DAC to mono, 0x05 AUDI_C to mono */
#define D0950_MIX_13                            0x13
#define D0950_MIX_13_MONO                       BIT(0)                   // Route to the mono amplifier
#define D0950_MIX_13_MONO_SHIFT                 0
#define D0950_MIX_13_UNK1                       BIT(1)                   // Set for the DAC
#define D0950_MIX_13_UNK1_SHIFT                 1
#define D0950_MIX_13_UNK2                       BIT(2)                   // Set for AUDI_C
#define D0950_MIX_13_UNK2_SHIFT                 2

/* Mixer: 0x03 AUDI_B to mono, 0x18 AUDI_B to stereo */
#define D0950_MIX_14                            0x14
#define D0950_MIX_14_MONO                       BIT(0)                   // Route to the mono amplifier
#define D0950_MIX_14_MONO_SHIFT                 0
#define D0950_MIX_14_UNK1                       BIT(1)                   // Always set together with MONO
#define D0950_MIX_14_UNK1_SHIFT                 1
#define D0950_MIX_14_STEREO                     BIT(3)                   // Route to the stereo amplifier
#define D0950_MIX_14_STEREO_SHIFT               3
#define D0950_MIX_14_UNK4                       BIT(4)                   // Always set together with STEREO
#define D0950_MIX_14_UNK4_SHIFT                 4

/* Mixer: DAC or analog source, see UNK16 bit 4 */
#define D0950_MIX_15                            0x15
#define D0950_MIX_15_MONO                       BIT(0)                   // Route to the mono amplifier
#define D0950_MIX_15_MONO_SHIFT                 0
#define D0950_MIX_15_UNK1                       BIT(1)                   // Mono variant, seen with an analog source
#define D0950_MIX_15_UNK1_SHIFT                 1
#define D0950_MIX_15_UNK2                       BIT(2)                   // Mono variant, seen with the DAC
#define D0950_MIX_15_UNK2_SHIFT                 2
#define D0950_MIX_15_STEREO                     BIT(3)                   // Route to the stereo amplifier
#define D0950_MIX_15_STEREO_SHIFT               3
#define D0950_MIX_15_UNK4                       BIT(4)                   // Stereo variant
#define D0950_MIX_15_UNK4_SHIFT                 4
#define D0950_MIX_15_UNK7                       BIT(7)                   // Stereo variant, always with UNK16 bit 7
#define D0950_MIX_15_UNK7_SHIFT                 7

/* Output configuration, taken as 0x10 after reset */
#define D0950_UNK16                             0x16
#define D0950_UNK16_UNK4                        BIT(4)                   // Set in every DAC mode
#define D0950_UNK16_UNK4_SHIFT                  4
#define D0950_UNK16_UNK5                        BIT(5)                   // Set for AUDI_C to mono
#define D0950_UNK16_UNK5_SHIFT                  5
#define D0950_UNK16_UNK7                        BIT(7)                   // Set with MIX_15 = 0x05, 0x88 or 0x8D
#define D0950_UNK16_UNK7_SHIFT                  7

/* Applied by AUDIO_CTRL bit 6 together with UNK1E */
#define D0950_UNK17                             0x17

/* DAC configuration, 0x72 or 0x7A in every DAC mode */
#define D0950_UNK18                             0x18
#define D0950_UNK18_UNK1                        BIT(1)
#define D0950_UNK18_UNK1_SHIFT                  1
#define D0950_UNK18_UNK3                        BIT(3)
#define D0950_UNK18_UNK3_SHIFT                  3
#define D0950_UNK18_UNK4                        BIT(4)
#define D0950_UNK18_UNK4_SHIFT                  4
#define D0950_UNK18_UNK5                        BIT(5)
#define D0950_UNK18_UNK5_SHIFT                  5
#define D0950_UNK18_UNK6                        BIT(6)
#define D0950_UNK18_UNK6_SHIFT                  6

/* Mono volume */
#define D0950_VOLUME_MONO1                      0x1A
#define D0950_VOLUME_MONO1_ATT                  MAKE_64BIT_MASK(0, 6)    // Attenuation, 0x0E is 0 dB, about 1.5 dB per step
#define D0950_VOLUME_MONO1_ATT_SHIFT            0
#define D0950_VOLUME_MONO1_UNK7                 BIT(7)                   // Set in every nonzero value
#define D0950_VOLUME_MONO1_UNK7_SHIFT           7

/* Second mono volume, 0x00 in every profile, 0xB9 for mute */
#define D0950_VOLUME_MONO2                      0x1B
#define D0950_VOLUME_MONO2_ATT                  MAKE_64BIT_MASK(0, 6)    // Attenuation
#define D0950_VOLUME_MONO2_ATT_SHIFT            0
#define D0950_VOLUME_MONO2_UNK7                 BIT(7)
#define D0950_VOLUME_MONO2_UNK7_SHIFT           7

/* Stereo volume */
#define D0950_VOLUME_STEREO1                    0x1C
#define D0950_VOLUME_STEREO1_ATT                MAKE_64BIT_MASK(0, 6)    // Attenuation, 0x0E is 0 dB, about 1.5 dB per step
#define D0950_VOLUME_STEREO1_ATT_SHIFT          0
#define D0950_VOLUME_STEREO1_UNK7               BIT(7)                   // Set in every nonzero value
#define D0950_VOLUME_STEREO1_UNK7_SHIFT         7

/* Second stereo volume, 0x00 in every profile, 0xB9 for mute */
#define D0950_VOLUME_STEREO2                    0x1D
#define D0950_VOLUME_STEREO2_ATT                MAKE_64BIT_MASK(0, 6)    // Attenuation
#define D0950_VOLUME_STEREO2_ATT_SHIFT          0
#define D0950_VOLUME_STEREO2_UNK7               BIT(7)
#define D0950_VOLUME_STEREO2_UNK7_SHIFT         7

/* Applied by AUDIO_CTRL bit 6 together with UNK17 */
#define D0950_UNK1E                             0x1E
#define D0950_UNK1E_VALUE                       MAKE_64BIT_MASK(0, 6)
#define D0950_UNK1E_VALUE_SHIFT                 0

/* RING_IN volume */
#define D0950_VOLUME_RING                       0x1F
#define D0950_VOLUME_RING_ATT                   MAKE_64BIT_MASK(0, 6)    // Attenuation, 0x39 after a tone
#define D0950_VOLUME_RING_ATT_SHIFT             0

extern const DebugRegs d0950_debug_regs;
