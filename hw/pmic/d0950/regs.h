#pragma once

#include "qemu/bitops.h"
#include "qemu/debug-regs.h"

// D0950
// Siemens power supply and audio ASIC Salzburg (D0950)
#define D0950_I2C_ADDR                              0x31

/* Device identification and revision, 0x91 on the C60 */
#define D0950_IDENTIFICATION                        0x00
#define D0950_IDENTIFICATION_MODEL                  MAKE_64BIT_MASK(0, 3)    // Base model code
#define D0950_IDENTIFICATION_MODEL_SHIFT            0
#define D0950_IDENTIFICATION_REVISION               MAKE_64BIT_MASK(3, 4)    // Hardware revision code
#define D0950_IDENTIFICATION_REVISION_SHIFT         3
#define D0950_IDENTIFICATION_VENDOR                 BIT(7)                   // Silicon vendor
#define D0950_IDENTIFICATION_VENDOR_SHIFT           7
#define D0950_IDENTIFICATION_VENDOR_DIALOG          0x80

/* First interrupt-status byte */
#define D0950_IRQ_STATUS_1                          0x01
#define D0950_IRQ_STATUS_1_CHARGER                  BIT(0)                   // Charger input above 6.4 V
#define D0950_IRQ_STATUS_1_CHARGER_SHIFT            0
#define D0950_IRQ_STATUS_1_OVER_TEMP                BIT(2)                   // ASIC overtemperature
#define D0950_IRQ_STATUS_1_OVER_TEMP_SHIFT          2
#define D0950_IRQ_STATUS_1_CHARGE_MEASURED          BIT(3)                   // CHARGE_STATUS measurement complete
#define D0950_IRQ_STATUS_1_CHARGE_MEASURED_SHIFT    3

/* Second interrupt-status byte */
#define D0950_IRQ_STATUS_2                          0x02
#define D0950_IRQ_STATUS_2_SUPPLY_SHORT             BIT(1)                   // Supply short circuit
#define D0950_IRQ_STATUS_2_SUPPLY_SHORT_SHIFT       1
#define D0950_IRQ_STATUS_2_UNEXP_CHARGE             BIT(2)                   // Unexpected charging
#define D0950_IRQ_STATUS_2_UNEXP_CHARGE_SHIFT       2
#define D0950_IRQ_STATUS_2_USB_PRESENT              BIT(4)                   // Charger input in the USB range, 3.6 to 5.4 V
#define D0950_IRQ_STATUS_2_USB_PRESENT_SHIFT        4

/* First interrupt-mask byte */
#define D0950_IRQ_MASK_1                            0x03
#define D0950_IRQ_MASK_1_VALUE                      MAKE_64BIT_MASK(0, 6)    // Interrupt mask bits, 1 disables the source
#define D0950_IRQ_MASK_1_VALUE_SHIFT                0

/* Second interrupt-mask byte */
#define D0950_IRQ_MASK_2                            0x04
#define D0950_IRQ_MASK_2_VALUE                      MAKE_64BIT_MASK(0, 5)    // Interrupt mask bits, 1 disables the source
#define D0950_IRQ_MASK_2_VALUE_SHIFT                0

/* Reset value 0x95 */
#define D0950_UNK07                                 0x07
#define D0950_UNK07_AUDIO_OFF                       BIT(0)                   // Audio power-down
#define D0950_UNK07_AUDIO_OFF_SHIFT                 0

/* Reset value 0x08 */
#define D0950_UNK09                                 0x09
#define D0950_UNK09_UNK0                            BIT(0)                   // Cleared after audio start
#define D0950_UNK09_UNK0_SHIFT                      0

/* Battery-charger control */
#define D0950_CHARGE_CONTROL                        0x0A
#define D0950_CHARGE_CONTROL_CURRENT                MAKE_64BIT_MASK(0, 2)    // Charge current
#define D0950_CHARGE_CONTROL_CURRENT_SHIFT          0
#define D0950_CHARGE_CONTROL_ACCESSORY_EN           BIT(3)                   // Feed the accessory from the battery
#define D0950_CHARGE_CONTROL_ACCESSORY_EN_SHIFT     3
#define D0950_CHARGE_CONTROL_UNK4                   BIT(4)                   // Set together with CURRENT
#define D0950_CHARGE_CONTROL_UNK4_SHIFT             4
#define D0950_CHARGE_CONTROL_CURRENT_EN             BIT(7)                   // Enable programmed charge current
#define D0950_CHARGE_CONTROL_CURRENT_EN_SHIFT       7

/* Charge-current measurement */
#define D0950_CHARGE_STATUS                         0x0B
#define D0950_CHARGE_STATUS_CURRENT                 MAKE_64BIT_MASK(0, 7)    // Raw current
#define D0950_CHARGE_STATUS_CURRENT_SHIFT           0
#define D0950_CHARGE_STATUS_START                   BIT(7)                   // Start, reads 1 for the 164 ms of the measurement
#define D0950_CHARGE_STATUS_START_SHIFT             7

/* Audio enables */
#define D0950_AUDIO_CTRL                            0x10
#define D0950_AUDIO_CTRL_UNK4                       BIT(4)
#define D0950_AUDIO_CTRL_UNK4_SHIFT                 4
#define D0950_AUDIO_CTRL_RING_EN                    BIT(5)                   // RING_IN input
#define D0950_AUDIO_CTRL_RING_EN_SHIFT              5
#define D0950_AUDIO_CTRL_UNK6                       BIT(6)                   // Apply UNK17 and UNK1E
#define D0950_AUDIO_CTRL_UNK6_SHIFT                 6
#define D0950_AUDIO_CTRL_MONO_EN                    BIT(7)                   // Mono amplifier (MONO1, MONO2)
#define D0950_AUDIO_CTRL_MONO_EN_SHIFT              7

/* Audio path enables */
#define D0950_AUDIO_POWER                           0x11
#define D0950_AUDIO_POWER_UNK3                      BIT(3)
#define D0950_AUDIO_POWER_UNK3_SHIFT                3
#define D0950_AUDIO_POWER_UNK4                      BIT(4)
#define D0950_AUDIO_POWER_UNK4_SHIFT                4
#define D0950_AUDIO_POWER_UNK5                      BIT(5)                   // Set for AUDI_B
#define D0950_AUDIO_POWER_UNK5_SHIFT                5
#define D0950_AUDIO_POWER_UNK6                      BIT(6)                   // Set for the DAC and for AUDI_C to stereo
#define D0950_AUDIO_POWER_UNK6_SHIFT                6
#define D0950_AUDIO_POWER_UNK7                      BIT(7)                   // Set for stereo or the DAC
#define D0950_AUDIO_POWER_UNK7_SHIFT                7

/* DAC control */
#define D0950_DAC_CTRL                              0x12
#define D0950_DAC_CTRL_UNK1                         BIT(1)                   // Set for the DAC to mono
#define D0950_DAC_CTRL_UNK1_SHIFT                   1
#define D0950_DAC_CTRL_RATE                         MAKE_64BIT_MASK(3, 2)    // Sample rate range
#define D0950_DAC_CTRL_RATE_SHIFT                   3
#define D0950_DAC_CTRL_RATE_FROM_22050              0x0
#define D0950_DAC_CTRL_RATE_16000                   0x8
#define D0950_DAC_CTRL_RATE_UP_TO_12000             0x10
#define D0950_DAC_CTRL_DAC_EN                       BIT(7)                   // DAC enable
#define D0950_DAC_CTRL_DAC_EN_SHIFT                 7

/* Mixer: 0x03 DAC to mono, 0x05 AUDI_C to mono */
#define D0950_MIX_13                                0x13
#define D0950_MIX_13_MONO                           BIT(0)                   // Route to the mono amplifier
#define D0950_MIX_13_MONO_SHIFT                     0
#define D0950_MIX_13_UNK1                           BIT(1)                   // Set for the DAC
#define D0950_MIX_13_UNK1_SHIFT                     1
#define D0950_MIX_13_UNK2                           BIT(2)                   // Set for AUDI_C
#define D0950_MIX_13_UNK2_SHIFT                     2

/* Mixer: 0x03 AUDI_B to mono, 0x18 AUDI_B to stereo */
#define D0950_MIX_14                                0x14
#define D0950_MIX_14_MONO                           BIT(0)                   // Route to the mono amplifier
#define D0950_MIX_14_MONO_SHIFT                     0
#define D0950_MIX_14_UNK1                           BIT(1)                   // Set together with MONO
#define D0950_MIX_14_UNK1_SHIFT                     1
#define D0950_MIX_14_STEREO                         BIT(3)                   // Route to the stereo amplifier
#define D0950_MIX_14_STEREO_SHIFT                   3
#define D0950_MIX_14_UNK4                           BIT(4)                   // Set together with STEREO
#define D0950_MIX_14_UNK4_SHIFT                     4

/* Mixer: DAC or analog source, see UNK16.UNK4 */
#define D0950_MIX_15                                0x15
#define D0950_MIX_15_MONO                           BIT(0)                   // Route to the mono amplifier
#define D0950_MIX_15_MONO_SHIFT                     0
#define D0950_MIX_15_UNK1                           BIT(1)                   // Mono, used with an analog source
#define D0950_MIX_15_UNK1_SHIFT                     1
#define D0950_MIX_15_UNK2                           BIT(2)                   // Mono, used with the DAC
#define D0950_MIX_15_UNK2_SHIFT                     2
#define D0950_MIX_15_STEREO                         BIT(3)                   // Route to the stereo amplifier
#define D0950_MIX_15_STEREO_SHIFT                   3
#define D0950_MIX_15_UNK4                           BIT(4)                   // Stereo
#define D0950_MIX_15_UNK4_SHIFT                     4
#define D0950_MIX_15_UNK7                           BIT(7)                   // Stereo, set together with UNK16.UNK7
#define D0950_MIX_15_UNK7_SHIFT                     7

/* Output configuration, reset value 0x10 */
#define D0950_UNK16                                 0x16
#define D0950_UNK16_UNK4                            BIT(4)                   // Set in every DAC mode
#define D0950_UNK16_UNK4_SHIFT                      4
#define D0950_UNK16_UNK5                            BIT(5)                   // Set for AUDI_C to mono
#define D0950_UNK16_UNK5_SHIFT                      5
#define D0950_UNK16_UNK7                            BIT(7)                   // Set with MIX_15 = 0x05, 0x88 or 0x8D
#define D0950_UNK16_UNK7_SHIFT                      7

/* Applied by AUDIO_CTRL.UNK6 */
#define D0950_UNK17                                 0x17

/* DAC configuration, 0x72 or 0x7A */
#define D0950_UNK18                                 0x18
#define D0950_UNK18_UNK1                            BIT(1)
#define D0950_UNK18_UNK1_SHIFT                      1
#define D0950_UNK18_UNK3                            BIT(3)
#define D0950_UNK18_UNK3_SHIFT                      3
#define D0950_UNK18_UNK4                            BIT(4)
#define D0950_UNK18_UNK4_SHIFT                      4
#define D0950_UNK18_UNK5                            BIT(5)
#define D0950_UNK18_UNK5_SHIFT                      5
#define D0950_UNK18_UNK6                            BIT(6)
#define D0950_UNK18_UNK6_SHIFT                      6

/* Mono volume */
#define D0950_VOLUME_MONO1                          0x1A
#define D0950_VOLUME_MONO1_ATT                      MAKE_64BIT_MASK(0, 6)    // Attenuation in 1.5 dB steps, 0x0E is 0 dB, 0x39 mutes
#define D0950_VOLUME_MONO1_ATT_SHIFT                0
#define D0950_VOLUME_MONO1_UNK7                     BIT(7)                   // Set in every value but 0
#define D0950_VOLUME_MONO1_UNK7_SHIFT               7

/* Second mono volume */
#define D0950_VOLUME_MONO2                          0x1B
#define D0950_VOLUME_MONO2_ATT                      MAKE_64BIT_MASK(0, 6)    // Attenuation
#define D0950_VOLUME_MONO2_ATT_SHIFT                0
#define D0950_VOLUME_MONO2_UNK7                     BIT(7)
#define D0950_VOLUME_MONO2_UNK7_SHIFT               7

/* Stereo volume */
#define D0950_VOLUME_STEREO1                        0x1C
#define D0950_VOLUME_STEREO1_ATT                    MAKE_64BIT_MASK(0, 6)    // Attenuation in 1.5 dB steps, 0x0E is 0 dB, 0x39 mutes
#define D0950_VOLUME_STEREO1_ATT_SHIFT              0
#define D0950_VOLUME_STEREO1_UNK7                   BIT(7)                   // Set in every value but 0
#define D0950_VOLUME_STEREO1_UNK7_SHIFT             7

/* Second stereo volume */
#define D0950_VOLUME_STEREO2                        0x1D
#define D0950_VOLUME_STEREO2_ATT                    MAKE_64BIT_MASK(0, 6)    // Attenuation
#define D0950_VOLUME_STEREO2_ATT_SHIFT              0
#define D0950_VOLUME_STEREO2_UNK7                   BIT(7)
#define D0950_VOLUME_STEREO2_UNK7_SHIFT             7

/* Applied by AUDIO_CTRL.UNK6 */
#define D0950_UNK1E                                 0x1E
#define D0950_UNK1E_VALUE                           MAKE_64BIT_MASK(0, 6)
#define D0950_UNK1E_VALUE_SHIFT                     0

/* RING_IN volume */
#define D0950_VOLUME_RING                           0x1F
#define D0950_VOLUME_RING_ATT                       MAKE_64BIT_MASK(0, 6)    // Attenuation
#define D0950_VOLUME_RING_ATT_SHIFT                 0

extern const DebugRegs d0950_debug_regs;
