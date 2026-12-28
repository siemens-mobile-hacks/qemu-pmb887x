#pragma once

#include "qemu/bitops.h"
#include "qemu/debug-regs.h"

// PM6650
// Qualcomm PM6650 power management IC
/* Writing 0 resets the chip */
#define PM6650_RESET                                    0x00

/* Chip identification */
#define PM6650_ID                                       0x01
#define PM6650_ID_SLAVE_ID                              MAKE_64BIT_MASK(0, 6)    // Slave address, 0x38
#define PM6650_ID_SLAVE_ID_SHIFT                        0

/* Chip revision */
#define PM6650_REVISION                                 0x02
#define PM6650_REVISION_REVISION                        MAKE_64BIT_MASK(0, 4)    // 4 is revision E; 5 and 6 are F and G; 7 and above are J and later (inferred)
#define PM6650_REVISION_REVISION_SHIFT                  0

/* Modes of three buck converters; which field belongs to which buck is not known */
#define PM6650_SMPS_MODE                                0x03
#define PM6650_SMPS_MODE_MODE_A                         MAKE_64BIT_MASK(2, 2)
#define PM6650_SMPS_MODE_MODE_A_SHIFT                   2
#define PM6650_SMPS_MODE_MODE_A_PWM                     0x0
#define PM6650_SMPS_MODE_MODE_A_TCXO_EN                 0x4
#define PM6650_SMPS_MODE_MODE_A_AUTOMATIC               0x8
#define PM6650_SMPS_MODE_MODE_A_PBM                     0xC
#define PM6650_SMPS_MODE_MODE_B                         MAKE_64BIT_MASK(4, 2)
#define PM6650_SMPS_MODE_MODE_B_SHIFT                   4
#define PM6650_SMPS_MODE_MODE_C                         MAKE_64BIT_MASK(6, 2)
#define PM6650_SMPS_MODE_MODE_C_SHIFT                   6

/* Buck converter PA */
#define PM6650_VREG_PA                                  0x04
#define PM6650_VREG_PA_VOLTAGE                          MAKE_64BIT_MASK(0, 5)    // Voltage code
#define PM6650_VREG_PA_VOLTAGE_SHIFT                    0
#define PM6650_VREG_PA_FINE                             BIT(5)                   // Voltage scale of 25 mV steps
#define PM6650_VREG_PA_FINE_SHIFT                       5
#define PM6650_VREG_PA_LOW_POWER                        BIT(6)                   // Low power mode
#define PM6650_VREG_PA_LOW_POWER_SHIFT                  6

/* Buck converter MSME */
#define PM6650_VREG_MSME                                0x05
#define PM6650_VREG_MSME_VOLTAGE                        MAKE_64BIT_MASK(0, 5)    // Voltage code
#define PM6650_VREG_MSME_VOLTAGE_SHIFT                  0
#define PM6650_VREG_MSME_FINE                           BIT(5)                   // Voltage scale of 25 mV steps
#define PM6650_VREG_MSME_FINE_SHIFT                     5
#define PM6650_VREG_MSME_LOW_POWER                      BIT(6)                   // Low power mode
#define PM6650_VREG_MSME_LOW_POWER_SHIFT                6

/* Buck converter MSMC */
#define PM6650_VREG_MSMC                                0x06
#define PM6650_VREG_MSMC_VOLTAGE                        MAKE_64BIT_MASK(0, 5)    // Voltage code
#define PM6650_VREG_MSMC_VOLTAGE_SHIFT                  0
#define PM6650_VREG_MSMC_FINE                           BIT(5)                   // Voltage scale of 25 mV steps
#define PM6650_VREG_MSMC_FINE_SHIFT                     5
#define PM6650_VREG_MSMC_LOW_POWER                      BIT(6)                   // Low power mode
#define PM6650_VREG_MSMC_LOW_POWER_SHIFT                6

/* Boost converter +5V */
#define PM6650_VREG_5V                                  0x08
#define PM6650_VREG_5V_VOLTAGE                          MAKE_64BIT_MASK(0, 5)    // 3000 mV + 100 mV * code
#define PM6650_VREG_5V_VOLTAGE_SHIFT                    0
#define PM6650_VREG_5V_MODE                             BIT(6)                   // Converter mode
#define PM6650_VREG_5V_MODE_SHIFT                       6
#define PM6650_VREG_5V_MODE_AUTOMATIC                   0x0
#define PM6650_VREG_5V_MODE_PBM                         0x40

/* Linear regulator MSMP, always on */
#define PM6650_VREG_MSMP                                0x09
#define PM6650_VREG_MSMP_VOLTAGE                        MAKE_64BIT_MASK(0, 5)    // Voltage code
#define PM6650_VREG_MSMP_VOLTAGE_SHIFT                  0
#define PM6650_VREG_MSMP_PULLDOWN                       BIT(5)                   // Discharge resistor
#define PM6650_VREG_MSMP_PULLDOWN_SHIFT                 5
#define PM6650_VREG_MSMP_LOW_POWER                      BIT(6)                   // Low power mode
#define PM6650_VREG_MSMP_LOW_POWER_SHIFT                6

/* Linear regulator MSMA, always on */
#define PM6650_VREG_MSMA                                0x0A
#define PM6650_VREG_MSMA_VOLTAGE                        MAKE_64BIT_MASK(0, 5)    // Voltage code
#define PM6650_VREG_MSMA_VOLTAGE_SHIFT                  0
#define PM6650_VREG_MSMA_PULLDOWN                       BIT(5)                   // Discharge resistor
#define PM6650_VREG_MSMA_PULLDOWN_SHIFT                 5
#define PM6650_VREG_MSMA_LOW_POWER                      BIT(6)                   // Low power mode
#define PM6650_VREG_MSMA_LOW_POWER_SHIFT                6

/* Linear regulator WLAN */
#define PM6650_VREG_WLAN                                0x0B
#define PM6650_VREG_WLAN_VOLTAGE                        MAKE_64BIT_MASK(0, 5)    // Voltage code
#define PM6650_VREG_WLAN_VOLTAGE_SHIFT                  0
#define PM6650_VREG_WLAN_PULLDOWN                       BIT(5)                   // Discharge resistor
#define PM6650_VREG_WLAN_PULLDOWN_SHIFT                 5
#define PM6650_VREG_WLAN_LOW_POWER                      BIT(6)                   // Low power mode
#define PM6650_VREG_WLAN_LOW_POWER_SHIFT                6

/* Linear regulator RFRX2 */
#define PM6650_VREG_RFRX2                               0x0C
#define PM6650_VREG_RFRX2_VOLTAGE                       MAKE_64BIT_MASK(0, 5)    // Voltage code
#define PM6650_VREG_RFRX2_VOLTAGE_SHIFT                 0
#define PM6650_VREG_RFRX2_PULLDOWN                      BIT(5)                   // Discharge resistor
#define PM6650_VREG_RFRX2_PULLDOWN_SHIFT                5
#define PM6650_VREG_RFRX2_LOW_POWER                     BIT(6)                   // Low power mode
#define PM6650_VREG_RFRX2_LOW_POWER_SHIFT               6

/* Linear regulator RFRX1 */
#define PM6650_VREG_RFRX1                               0x0D
#define PM6650_VREG_RFRX1_VOLTAGE                       MAKE_64BIT_MASK(0, 5)    // Voltage code
#define PM6650_VREG_RFRX1_VOLTAGE_SHIFT                 0
#define PM6650_VREG_RFRX1_PULLDOWN                      BIT(5)                   // Discharge resistor
#define PM6650_VREG_RFRX1_PULLDOWN_SHIFT                5
#define PM6650_VREG_RFRX1_LOW_POWER                     BIT(6)                   // Low power mode
#define PM6650_VREG_RFRX1_LOW_POWER_SHIFT               6

/* Linear regulator RFTX */
#define PM6650_VREG_RFTX                                0x0E
#define PM6650_VREG_RFTX_VOLTAGE                        MAKE_64BIT_MASK(0, 5)    // Voltage code
#define PM6650_VREG_RFTX_VOLTAGE_SHIFT                  0
#define PM6650_VREG_RFTX_PULLDOWN                       BIT(5)                   // Discharge resistor
#define PM6650_VREG_RFTX_PULLDOWN_SHIFT                 5
#define PM6650_VREG_RFTX_LOW_POWER                      BIT(6)                   // Low power mode
#define PM6650_VREG_RFTX_LOW_POWER_SHIFT                6

/* Linear regulator SYNT */
#define PM6650_VREG_SYNT                                0x0F
#define PM6650_VREG_SYNT_VOLTAGE                        MAKE_64BIT_MASK(0, 5)    // Voltage code
#define PM6650_VREG_SYNT_VOLTAGE_SHIFT                  0
#define PM6650_VREG_SYNT_LOW_POWER                      BIT(6)                   // Low power mode
#define PM6650_VREG_SYNT_LOW_POWER_SHIFT                6

/* Linear regulator TCXO */
#define PM6650_VREG_TCXO                                0x10
#define PM6650_VREG_TCXO_VOLTAGE                        MAKE_64BIT_MASK(0, 5)    // Voltage code
#define PM6650_VREG_TCXO_VOLTAGE_SHIFT                  0
#define PM6650_VREG_TCXO_LOW_POWER                      BIT(6)                   // Low power mode
#define PM6650_VREG_TCXO_LOW_POWER_SHIFT                6

/* Linear regulator USB */
#define PM6650_VREG_USB                                 0x11
#define PM6650_VREG_USB_VOLTAGE                         MAKE_64BIT_MASK(0, 5)    // 3000 mV + 100 mV * code
#define PM6650_VREG_USB_VOLTAGE_SHIFT                   0
#define PM6650_VREG_USB_LOW_POWER                       BIT(6)                   // Low power mode
#define PM6650_VREG_USB_LOW_POWER_SHIFT                 6

/* Linear regulator MMC */
#define PM6650_VREG_MMC                                 0x12
#define PM6650_VREG_MMC_VOLTAGE                         MAKE_64BIT_MASK(0, 5)    // Voltage code
#define PM6650_VREG_MMC_VOLTAGE_SHIFT                   0
#define PM6650_VREG_MMC_PULLDOWN                        BIT(5)                   // Discharge resistor
#define PM6650_VREG_MMC_PULLDOWN_SHIFT                  5
#define PM6650_VREG_MMC_LOW_POWER                       BIT(6)                   // Low power mode
#define PM6650_VREG_MMC_LOW_POWER_SHIFT                 6

/* Linear regulator RUIM */
#define PM6650_VREG_RUIM                                0x13
#define PM6650_VREG_RUIM_VOLTAGE                        MAKE_64BIT_MASK(0, 5)    // Voltage code
#define PM6650_VREG_RUIM_VOLTAGE_SHIFT                  0
#define PM6650_VREG_RUIM_PULLDOWN                       BIT(5)                   // Discharge resistor
#define PM6650_VREG_RUIM_PULLDOWN_SHIFT                 5
#define PM6650_VREG_RUIM_LOW_POWER                      BIT(6)                   // Low power mode
#define PM6650_VREG_RUIM_LOW_POWER_SHIFT                6

/* Regulator enables */
#define PM6650_VREG_ENABLE_1                            0x18
#define PM6650_VREG_ENABLE_1_MSME                       BIT(3)
#define PM6650_VREG_ENABLE_1_MSME_SHIFT                 3
#define PM6650_VREG_ENABLE_1_MSMC                       BIT(5)
#define PM6650_VREG_ENABLE_1_MSMC_SHIFT                 5

/* Regulator enables */
#define PM6650_VREG_ENABLE_2                            0x19
#define PM6650_VREG_ENABLE_2_RUIM                       BIT(4)
#define PM6650_VREG_ENABLE_2_RUIM_SHIFT                 4
#define PM6650_VREG_ENABLE_2_MMC                        BIT(5)
#define PM6650_VREG_ENABLE_2_MMC_SHIFT                  5
#define PM6650_VREG_ENABLE_2_5V                         BIT(6)
#define PM6650_VREG_ENABLE_2_5V_SHIFT                   6
#define PM6650_VREG_ENABLE_2_USB                        BIT(7)
#define PM6650_VREG_ENABLE_2_USB_SHIFT                  7

/* Regulator enables */
#define PM6650_VREG_ENABLE_3                            0x1A
#define PM6650_VREG_ENABLE_3_PA                         BIT(1)
#define PM6650_VREG_ENABLE_3_PA_SHIFT                   1
#define PM6650_VREG_ENABLE_3_TCXO                       BIT(2)
#define PM6650_VREG_ENABLE_3_TCXO_SHIFT                 2
#define PM6650_VREG_ENABLE_3_SYNT                       BIT(3)
#define PM6650_VREG_ENABLE_3_SYNT_SHIFT                 3
#define PM6650_VREG_ENABLE_3_WLAN                       BIT(4)
#define PM6650_VREG_ENABLE_3_WLAN_SHIFT                 4
#define PM6650_VREG_ENABLE_3_RFTX                       BIT(5)
#define PM6650_VREG_ENABLE_3_RFTX_SHIFT                 5
#define PM6650_VREG_ENABLE_3_RFRX2                      BIT(6)
#define PM6650_VREG_ENABLE_3_RFRX2_SHIFT                6
#define PM6650_VREG_ENABLE_3_RFRX1                      BIT(7)
#define PM6650_VREG_ENABLE_3_RFRX1_SHIFT                7

#define PM6650_UNK1B                                    0x1B

/* Power key and watchdog reset */
#define PM6650_POWER_KEY                                0x1C
#define PM6650_POWER_KEY_DEBOUNCE                       MAKE_64BIT_MASK(0, 3)    // Debounce time of the power key
#define PM6650_POWER_KEY_DEBOUNCE_SHIFT                 0
#define PM6650_POWER_KEY_DEBOUNCE_0MS                   0x0
#define PM6650_POWER_KEY_DEBOUNCE_1MS                   0x1
#define PM6650_POWER_KEY_DEBOUNCE_2MS                   0x2
#define PM6650_POWER_KEY_DEBOUNCE_4MS                   0x3
#define PM6650_POWER_KEY_DEBOUNCE_8MS                   0x4
#define PM6650_POWER_KEY_DEBOUNCE_16MS                  0x5
#define PM6650_POWER_KEY_DEBOUNCE_32MS                  0x6
#define PM6650_POWER_KEY_DEBOUNCE_64MS                  0x7
#define PM6650_POWER_KEY_WDOG_RESET_EN                  BIT(3)                   // PS_HOLD low resets the phone instead of switching it off
#define PM6650_POWER_KEY_WDOG_RESET_EN_SHIFT            3
#define PM6650_POWER_KEY_UNK4                           BIT(4)                   // The driver clears it at start
#define PM6650_POWER_KEY_UNK4_SHIFT                     4
#define PM6650_POWER_KEY_CABLE_PULLUP_1                 BIT(5)                   // Pull-up of the cable power-on pin CBL1PWR_N
#define PM6650_POWER_KEY_CABLE_PULLUP_1_SHIFT           5
#define PM6650_POWER_KEY_CABLE_PULLUP_0                 BIT(6)                   // Pull-up of the cable power-on pin CBL0PWR_N
#define PM6650_POWER_KEY_CABLE_PULLUP_0_SHIFT           6
#define PM6650_POWER_KEY_UNK7                           BIT(7)                   // Pull resistor of the power key (inferred)
#define PM6650_POWER_KEY_UNK7_SHIFT                     7

/* Analog multiplexer: AMUX_OUT = (input * prescaler - offset) * gain */
#define PM6650_AMUX                                     0x1D
#define PM6650_AMUX_SCALE                               MAKE_64BIT_MASK(0, 4)    // Offset and gain
#define PM6650_AMUX_SCALE_SHIFT                         0
#define PM6650_AMUX_SCALE_OFFSET_0_GAIN_1               0x0
#define PM6650_AMUX_SCALE_OFFSET_0_GAIN_1_25            0x1
#define PM6650_AMUX_SCALE_OFFSET_0_GAIN_1_667           0x2
#define PM6650_AMUX_SCALE_OFFSET_0_GAIN_2_5             0x3
#define PM6650_AMUX_SCALE_OFFSET_0_GAIN_5               0x4
#define PM6650_AMUX_SCALE_OFFSET_0V5_GAIN_1_25          0x5
#define PM6650_AMUX_SCALE_OFFSET_0V5_GAIN_1_667         0x6
#define PM6650_AMUX_SCALE_OFFSET_0V5_GAIN_2_5           0x7
#define PM6650_AMUX_SCALE_OFFSET_0V5_GAIN_5             0x8
#define PM6650_AMUX_SCALE_OFFSET_1V_GAIN_1_667          0x9
#define PM6650_AMUX_SCALE_OFFSET_1V_GAIN_2_5            0xA
#define PM6650_AMUX_SCALE_OFFSET_1V_GAIN_5              0xB
#define PM6650_AMUX_SCALE_OFFSET_1V5_GAIN_2_5           0xC
#define PM6650_AMUX_SCALE_OFFSET_1V5_GAIN_5             0xD
#define PM6650_AMUX_SCALE_OFFSET_2V_GAIN_5              0xE
#define PM6650_AMUX_SCALE_BYPASS                        0xF
#define PM6650_AMUX_INPUT                               MAKE_64BIT_MASK(4, 4)    // Input
#define PM6650_AMUX_INPUT_SHIFT                         4
#define PM6650_AMUX_INPUT_VCOIN                         0x0
#define PM6650_AMUX_INPUT_VBAT                          0x10
#define PM6650_AMUX_INPUT_VCHG                          0x20
#define PM6650_AMUX_INPUT_ISNS                          0x30
#define PM6650_AMUX_INPUT_VDD                           0x40
#define PM6650_AMUX_INPUT_MPP_A                         0x50
#define PM6650_AMUX_INPUT_MPP_B                         0x60
#define PM6650_AMUX_INPUT_MPP_C                         0x70
#define PM6650_AMUX_INPUT_MPP_D                         0x80
#define PM6650_AMUX_INPUT_MPP_E                         0x90
#define PM6650_AMUX_INPUT_USB_VBUS                      0xA0
#define PM6650_AMUX_INPUT_DIE_TEMP                      0xB0
#define PM6650_AMUX_INPUT_VREF_HALF                     0xC0
#define PM6650_AMUX_INPUT_VREF                          0xD0
#define PM6650_AMUX_INPUT_OFF                           0xF0

/* Charging transistors and trickle charging */
#define PM6650_CHARGER                                  0x1E
#define PM6650_CHARGER_VCP_EN                           BIT(0)                   // Protection against a VDD voltage drop
#define PM6650_CHARGER_VCP_EN_SHIFT                     0
#define PM6650_CHARGER_CHARGER_FET_OFF                  BIT(1)                   // Switch the transistor of the wall charger off
#define PM6650_CHARGER_CHARGER_FET_OFF_SHIFT            1
#define PM6650_CHARGER_USB_FET_OFF                      BIT(2)                   // Switch the transistor of the USB charger off
#define PM6650_CHARGER_USB_FET_OFF_SHIFT                2
#define PM6650_CHARGER_BATTERY_FET_ON                   BIT(3)                   // Switch the battery transistor on
#define PM6650_CHARGER_BATTERY_FET_ON_SHIFT             3
#define PM6650_CHARGER_TRICKLE_CURRENT                  MAKE_64BIT_MASK(5, 3)    // Trickle charging current
#define PM6650_CHARGER_TRICKLE_CURRENT_SHIFT            5
#define PM6650_CHARGER_TRICKLE_CURRENT_OFF              0x0
#define PM6650_CHARGER_TRICKLE_CURRENT_20MA             0x20
#define PM6650_CHARGER_TRICKLE_CURRENT_30MA             0x40
#define PM6650_CHARGER_TRICKLE_CURRENT_40MA             0x60
#define PM6650_CHARGER_TRICKLE_CURRENT_50MA             0x80
#define PM6650_CHARGER_TRICKLE_CURRENT_60MA             0xA0
#define PM6650_CHARGER_TRICKLE_CURRENT_70MA             0xC0
#define PM6650_CHARGER_TRICKLE_CURRENT_80MA             0xE0

/* Limits of the wall charger */
#define PM6650_CHARGER_LIMIT                            0x1F
#define PM6650_CHARGER_LIMIT_IMAXSEL                    MAKE_64BIT_MASK(0, 5)    // Current limit code, 0.1 A to 2 A with a sense resistor of 0.1 Ohm
#define PM6650_CHARGER_LIMIT_IMAXSEL_SHIFT              0
#define PM6650_CHARGER_LIMIT_PMAXSEL                    MAKE_64BIT_MASK(5, 3)    // Power limit
#define PM6650_CHARGER_LIMIT_PMAXSEL_SHIFT              5
#define PM6650_CHARGER_LIMIT_PMAXSEL_OFF                0x0
#define PM6650_CHARGER_LIMIT_PMAXSEL_400MW              0x20
#define PM6650_CHARGER_LIMIT_PMAXSEL_500MW              0x40
#define PM6650_CHARGER_LIMIT_PMAXSEL_600MW              0x60
#define PM6650_CHARGER_LIMIT_PMAXSEL_750MW              0x80
#define PM6650_CHARGER_LIMIT_PMAXSEL_1000MW             0xA0
#define PM6650_CHARGER_LIMIT_PMAXSEL_1500MW             0xC0
#define PM6650_CHARGER_LIMIT_PMAXSEL_2000MW             0xE0

/* Limits of charging from USB */
#define PM6650_USB_CHARGER_LIMIT                        0x20
#define PM6650_USB_CHARGER_LIMIT_IMAXSEL                MAKE_64BIT_MASK(0, 5)    // Current limit code
#define PM6650_USB_CHARGER_LIMIT_IMAXSEL_SHIFT          0
#define PM6650_USB_CHARGER_LIMIT_PMAXSEL                MAKE_64BIT_MASK(5, 3)    // Power limit code
#define PM6650_USB_CHARGER_LIMIT_PMAXSEL_SHIFT          5

/* Charging voltages */
#define PM6650_CHARGER_VOLTAGE                          0x21
#define PM6650_CHARGER_VOLTAGE_VMAXSEL                  MAKE_64BIT_MASK(0, 4)    // Voltage limit, 4000 mV + 25 mV * code
#define PM6650_CHARGER_VOLTAGE_VMAXSEL_SHIFT            0
#define PM6650_CHARGER_VOLTAGE_VBATDET                  MAKE_64BIT_MASK(4, 4)    // Battery voltage that restarts pulse charging, 4000 mV + 25 mV * code
#define PM6650_CHARGER_VOLTAGE_VBATDET_SHIFT            4

/* Pulse charging */
#define PM6650_PULSE_CHARGER                            0x22
#define PM6650_PULSE_CHARGER_T_DONE                     MAKE_64BIT_MASK(0, 2)    // Number of T_ON and T_OFF periods that ends the charging
#define PM6650_PULSE_CHARGER_T_DONE_SHIFT               0
#define PM6650_PULSE_CHARGER_T_DONE_16                  0x0
#define PM6650_PULSE_CHARGER_T_DONE_32                  0x1
#define PM6650_PULSE_CHARGER_T_DONE_64                  0x2
#define PM6650_PULSE_CHARGER_T_DONE_128                 0x3
#define PM6650_PULSE_CHARGER_T_OFF                      MAKE_64BIT_MASK(2, 2)    // Time off
#define PM6650_PULSE_CHARGER_T_OFF_SHIFT                2
#define PM6650_PULSE_CHARGER_T_OFF_62MS5                0x0
#define PM6650_PULSE_CHARGER_T_OFF_125MS                0x4
#define PM6650_PULSE_CHARGER_T_OFF_250MS                0x8
#define PM6650_PULSE_CHARGER_T_OFF_500MS                0xC
#define PM6650_PULSE_CHARGER_T_ON                       MAKE_64BIT_MASK(4, 2)    // Time on
#define PM6650_PULSE_CHARGER_T_ON_SHIFT                 4
#define PM6650_PULSE_CHARGER_T_ON_62MS5                 0x0
#define PM6650_PULSE_CHARGER_T_ON_125MS                 0x10
#define PM6650_PULSE_CHARGER_T_ON_250MS                 0x20
#define PM6650_PULSE_CHARGER_T_ON_500MS                 0x30
#define PM6650_PULSE_CHARGER_FET                        BIT(6)                   // Transistor that pulses, the charging or the battery one; which value is which is not known
#define PM6650_PULSE_CHARGER_FET_SHIFT                  6
#define PM6650_PULSE_CHARGER_EN                         BIT(7)                   // Enable pulse charging
#define PM6650_PULSE_CHARGER_EN_SHIFT                   7

/* Battery voltage thresholds */
#define PM6650_BATTERY_ALARM                            0x23
#define PM6650_BATTERY_ALARM_LOW                        MAKE_64BIT_MASK(0, 4)    // Lower threshold, 2800 mV + 100 mV * code
#define PM6650_BATTERY_ALARM_LOW_SHIFT                  0
#define PM6650_BATTERY_ALARM_HIGH                       MAKE_64BIT_MASK(4, 4)    // Upper threshold, 2800 mV + 100 mV * code
#define PM6650_BATTERY_ALARM_HIGH_SHIFT                 4

/* Battery voltage alarm */
#define PM6650_BATTERY_ALARM_CTRL                       0x24
#define PM6650_BATTERY_ALARM_CTRL_STATUS_0              BIT(0)                   // State of a threshold
#define PM6650_BATTERY_ALARM_CTRL_STATUS_0_SHIFT        0
#define PM6650_BATTERY_ALARM_CTRL_STATUS_1              BIT(1)                   // State of the other threshold
#define PM6650_BATTERY_ALARM_CTRL_STATUS_1_SHIFT        1
#define PM6650_BATTERY_ALARM_CTRL_DELAY                 MAKE_64BIT_MASK(4, 3)    // Time a threshold must be crossed, 0.122 ms * 2^code
#define PM6650_BATTERY_ALARM_CTRL_DELAY_SHIFT           4
#define PM6650_BATTERY_ALARM_CTRL_EN                    BIT(7)                   // Enable the alarm
#define PM6650_BATTERY_ALARM_CTRL_EN_SHIFT              7

/* Real-time clock control */
#define PM6650_RTC_CTRL                                 0x25
#define PM6650_RTC_CTRL_ALARM_STATUS                    BIT(2)                   // The alarm time was reached; write 1 to clear (inferred)
#define PM6650_RTC_CTRL_ALARM_STATUS_SHIFT              2
#define PM6650_RTC_CTRL_COMMAND                         MAKE_64BIT_MASK(3, 4)    // Transfer between RTC_DATA and the clock; the driver clears bit 6 afterwards
#define PM6650_RTC_CTRL_COMMAND_SHIFT                   3
#define PM6650_RTC_CTRL_COMMAND_WRITE_TIME              0x40
#define PM6650_RTC_CTRL_COMMAND_WRITE_ALARM             0x48
#define PM6650_RTC_CTRL_COMMAND_READ_TIME               0x60
#define PM6650_RTC_CTRL_COMMAND_READ_ALARM              0x68
#define PM6650_RTC_CTRL_EN                              BIT(7)                   // The clock runs
#define PM6650_RTC_CTRL_EN_SHIFT                        7

/* Seconds, 0 is the most significant byte */
#define PM6650_RTC_DATA(n)                              (0x26 + ((n) * 0x1))

/* Real-time clock adjustment */
#define PM6650_RTC_ADJUST                               0x2A
#define PM6650_RTC_ADJUST_VALUE                         MAKE_64BIT_MASK(0, 7)
#define PM6650_RTC_ADJUST_VALUE_SHIFT                   0

/* Restart after a sudden momentary power loss */
#define PM6650_SMPL                                     0x2B
#define PM6650_SMPL_TIME                                MAKE_64BIT_MASK(0, 2)    // Longest power loss
#define PM6650_SMPL_TIME_SHIFT                          0
#define PM6650_SMPL_TIME_500MS                          0x0
#define PM6650_SMPL_TIME_1000MS                         0x1
#define PM6650_SMPL_TIME_1500MS                         0x2
#define PM6650_SMPL_TIME_2000MS                         0x3
#define PM6650_SMPL_EN                                  BIT(2)                   // Enable the restart
#define PM6650_SMPL_EN_SHIFT                            2
#define PM6650_SMPL_XTAL_OFF                            BIT(7)                   // Writing 0 starts the 32 kHz crystal oscillator; the effect of 1 is inferred
#define PM6650_SMPL_XTAL_OFF_SHIFT                      7

/* TCXO warm-up time */
#define PM6650_TCXO_WARMUP                              0x2C
#define PM6650_TCXO_WARMUP_TIME_LO                      MAKE_64BIT_MASK(0, 8)    // Bits 0 to 7 of the time in cycles of 32 kHz, minus 2
#define PM6650_TCXO_WARMUP_TIME_LO_SHIFT                0

/* TCXO warm-up time and control */
#define PM6650_TCXO_CTRL                                0x2D
#define PM6650_TCXO_CTRL_MODE                           BIT(0)                   // Control of the TCXO
#define PM6650_TCXO_CTRL_MODE_SHIFT                     0
#define PM6650_TCXO_CTRL_MODE_MANUAL                    0x0
#define PM6650_TCXO_CTRL_MODE_AUTOMATIC                 0x1
#define PM6650_TCXO_CTRL_POLARITY                       BIT(1)                   // Polarity of TCXO_EN (inferred)
#define PM6650_TCXO_CTRL_POLARITY_SHIFT                 1
#define PM6650_TCXO_CTRL_FORCE_TCXO_EN                  BIT(2)                   // Take TCXO_EN as active
#define PM6650_TCXO_CTRL_FORCE_TCXO_EN_SHIFT            2
#define PM6650_TCXO_CTRL_BUFFER_EN                      BIT(3)                   // Enable the TCXO buffer
#define PM6650_TCXO_CTRL_BUFFER_EN_SHIFT                3
#define PM6650_TCXO_CTRL_TIME_HI                        MAKE_64BIT_MASK(4, 3)    // Bits 8 to 10 of the time
#define PM6650_TCXO_CTRL_TIME_HI_SHIFT                  4

/* Clock of the switched converters */
#define PM6650_SMPS_CLOCK                               0x2E
#define PM6650_SMPS_CLOCK_DIVIDER                       MAKE_64BIT_MASK(0, 4)    // TCXO divider, 2 * (code + 1)
#define PM6650_SMPS_CLOCK_DIVIDER_SHIFT                 0
#define PM6650_SMPS_CLOCK_SOURCE                        BIT(6)                   // Clock source
#define PM6650_SMPS_CLOCK_SOURCE_SHIFT                  6
#define PM6650_SMPS_CLOCK_SOURCE_TCXO                   0x0
#define PM6650_SMPS_CLOCK_SOURCE_RC                     0x40

/* Backup battery charging */
#define PM6650_COIN_CHARGER                             0x2F
#define PM6650_COIN_CHARGER_VOLTAGE                     MAKE_64BIT_MASK(0, 2)    // Charging voltage
#define PM6650_COIN_CHARGER_VOLTAGE_SHIFT               0
#define PM6650_COIN_CHARGER_VOLTAGE_OFF                 0x0
#define PM6650_COIN_CHARGER_VOLTAGE_3V2                 0x1
#define PM6650_COIN_CHARGER_VOLTAGE_3V1                 0x2
#define PM6650_COIN_CHARGER_VOLTAGE_3V                  0x3
#define PM6650_COIN_CHARGER_RESISTOR                    MAKE_64BIT_MASK(2, 2)    // Series resistor
#define PM6650_COIN_CHARGER_RESISTOR_SHIFT              2
#define PM6650_COIN_CHARGER_RESISTOR_2100OHM            0x0
#define PM6650_COIN_CHARGER_RESISTOR_1700OHM            0x4
#define PM6650_COIN_CHARGER_RESISTOR_1200OHM            0x8
#define PM6650_COIN_CHARGER_RESISTOR_800OHM             0xC

/* Interrupt status registers with an interrupt that is not masked (inferred) */
#define PM6650_IRQ_SUMMARY                              0x30
#define PM6650_IRQ_SUMMARY_STATUS_1                     BIT(1)
#define PM6650_IRQ_SUMMARY_STATUS_1_SHIFT               1
#define PM6650_IRQ_SUMMARY_STATUS_2                     BIT(2)
#define PM6650_IRQ_SUMMARY_STATUS_2_SHIFT               2
#define PM6650_IRQ_SUMMARY_STATUS_3                     BIT(3)
#define PM6650_IRQ_SUMMARY_STATUS_3_SHIFT               3
#define PM6650_IRQ_SUMMARY_STATUS_4                     BIT(4)
#define PM6650_IRQ_SUMMARY_STATUS_4_SHIFT               4
#define PM6650_IRQ_SUMMARY_STATUS_5                     BIT(5)
#define PM6650_IRQ_SUMMARY_STATUS_5_SHIFT               5
#define PM6650_IRQ_SUMMARY_STATUS_6                     BIT(6)
#define PM6650_IRQ_SUMMARY_STATUS_6_SHIFT               6
#define PM6650_IRQ_SUMMARY_STATUS_7                     BIT(7)
#define PM6650_IRQ_SUMMARY_STATUS_7_SHIFT               7

/* Latched interrupts: charger; write 1 to clear */
#define PM6650_IRQ_STATUS_1                             0x31
#define PM6650_IRQ_STATUS_1_VCP                         BIT(0)
#define PM6650_IRQ_STATUS_1_VCP_SHIFT                   0
#define PM6650_IRQ_STATUS_1_PULSE_CHG_DONE              BIT(1)
#define PM6650_IRQ_STATUS_1_PULSE_CHG_DONE_SHIFT        1
#define PM6650_IRQ_STATUS_1_CHG_P_LIMITING              BIT(2)
#define PM6650_IRQ_STATUS_1_CHG_P_LIMITING_SHIFT        2
#define PM6650_IRQ_STATUS_1_CHG_I_LIMITING              BIT(3)
#define PM6650_IRQ_STATUS_1_CHG_I_LIMITING_SHIFT        3
#define PM6650_IRQ_STATUS_1_INVALID_USB                 BIT(4)
#define PM6650_IRQ_STATUS_1_INVALID_USB_SHIFT           4
#define PM6650_IRQ_STATUS_1_VALID_USB                   BIT(5)
#define PM6650_IRQ_STATUS_1_VALID_USB_SHIFT             5
#define PM6650_IRQ_STATUS_1_INVALID_CHG                 BIT(6)
#define PM6650_IRQ_STATUS_1_INVALID_CHG_SHIFT           6
#define PM6650_IRQ_STATUS_1_VALID_CHG                   BIT(7)
#define PM6650_IRQ_STATUS_1_VALID_CHG_SHIFT             7

/* Latched interrupts: power-on; write 1 to clear */
#define PM6650_IRQ_STATUS_2                             0x32
#define PM6650_IRQ_STATUS_2_KPD_PWRON_EVENT             BIT(0)
#define PM6650_IRQ_STATUS_2_KPD_PWRON_EVENT_SHIFT       0
#define PM6650_IRQ_STATUS_2_WDOG_TOUT                   BIT(1)
#define PM6650_IRQ_STATUS_2_WDOG_TOUT_SHIFT             1
#define PM6650_IRQ_STATUS_2_OVER_TEMP                   BIT(2)
#define PM6650_IRQ_STATUS_2_OVER_TEMP_SHIFT             2
#define PM6650_IRQ_STATUS_2_CABLE_IN                    BIT(3)
#define PM6650_IRQ_STATUS_2_CABLE_IN_SHIFT              3
#define PM6650_IRQ_STATUS_2_SMPL                        BIT(4)
#define PM6650_IRQ_STATUS_2_SMPL_SHIFT                  4
#define PM6650_IRQ_STATUS_2_PWR_RST                     BIT(5)
#define PM6650_IRQ_STATUS_2_PWR_RST_SHIFT               5
#define PM6650_IRQ_STATUS_2_OSC_HALT                    BIT(6)
#define PM6650_IRQ_STATUS_2_OSC_HALT_SHIFT              6
#define PM6650_IRQ_STATUS_2_RTC_ALRM                    BIT(7)
#define PM6650_IRQ_STATUS_2_RTC_ALRM_SHIFT              7

/* Latched interrupts: battery and power key; write 1 to clear */
#define PM6650_IRQ_STATUS_3                             0x33
#define PM6650_IRQ_STATUS_3_KPD_PWR_KEY_OFF             BIT(2)
#define PM6650_IRQ_STATUS_3_KPD_PWR_KEY_OFF_SHIFT       2
#define PM6650_IRQ_STATUS_3_KPD_PWR_KEY_ON              BIT(3)
#define PM6650_IRQ_STATUS_3_KPD_PWR_KEY_ON_SHIFT        3
#define PM6650_IRQ_STATUS_3_BAT_FET_ON                  BIT(4)
#define PM6650_IRQ_STATUS_3_BAT_FET_ON_SHIFT            4
#define PM6650_IRQ_STATUS_3_VBAT_DET                    BIT(5)
#define PM6650_IRQ_STATUS_3_VBAT_DET_SHIFT              5
#define PM6650_IRQ_STATUS_3_BAT_STAT_CHANGED            BIT(6)
#define PM6650_IRQ_STATUS_3_BAT_STAT_CHANGED_SHIFT      6
#define PM6650_IRQ_STATUS_3_T_STAT_CHANGED              BIT(7)
#define PM6650_IRQ_STATUS_3_T_STAT_CHANGED_SHIFT        7

/* Latched interrupts: MPP1 to MPP8; write 1 to clear */
#define PM6650_IRQ_STATUS_4                             0x34
#define PM6650_IRQ_STATUS_4_MPP1                        BIT(0)
#define PM6650_IRQ_STATUS_4_MPP1_SHIFT                  0
#define PM6650_IRQ_STATUS_4_MPP2                        BIT(1)
#define PM6650_IRQ_STATUS_4_MPP2_SHIFT                  1
#define PM6650_IRQ_STATUS_4_MPP3                        BIT(2)
#define PM6650_IRQ_STATUS_4_MPP3_SHIFT                  2
#define PM6650_IRQ_STATUS_4_MPP4                        BIT(3)
#define PM6650_IRQ_STATUS_4_MPP4_SHIFT                  3
#define PM6650_IRQ_STATUS_4_MPP5                        BIT(4)
#define PM6650_IRQ_STATUS_4_MPP5_SHIFT                  4
#define PM6650_IRQ_STATUS_4_MPP6                        BIT(5)
#define PM6650_IRQ_STATUS_4_MPP6_SHIFT                  5
#define PM6650_IRQ_STATUS_4_MPP7                        BIT(6)
#define PM6650_IRQ_STATUS_4_MPP7_SHIFT                  6
#define PM6650_IRQ_STATUS_4_MPP8                        BIT(7)
#define PM6650_IRQ_STATUS_4_MPP8_SHIFT                  7

/* Latched interrupts: MPP9 to MPP12; write 1 to clear */
#define PM6650_IRQ_STATUS_5                             0x35
#define PM6650_IRQ_STATUS_5_MPP9                        BIT(0)
#define PM6650_IRQ_STATUS_5_MPP9_SHIFT                  0
#define PM6650_IRQ_STATUS_5_MPP10                       BIT(1)
#define PM6650_IRQ_STATUS_5_MPP10_SHIFT                 1
#define PM6650_IRQ_STATUS_5_MPP11                       BIT(2)
#define PM6650_IRQ_STATUS_5_MPP11_SHIFT                 2
#define PM6650_IRQ_STATUS_5_MPP12                       BIT(3)
#define PM6650_IRQ_STATUS_5_MPP12_SHIFT                 3

/* Latched interrupts: USB, rising edge; write 1 to clear */
#define PM6650_IRQ_STATUS_6                             0x36
#define PM6650_IRQ_STATUS_6_CARKIT_INT                  BIT(0)
#define PM6650_IRQ_STATUS_6_CARKIT_INT_SHIFT            0
#define PM6650_IRQ_STATUS_6_BOFF_AON                    BIT(1)
#define PM6650_IRQ_STATUS_6_BOFF_AON_SHIFT              1
#define PM6650_IRQ_STATUS_6_ID_FLOATING                 BIT(2)
#define PM6650_IRQ_STATUS_6_ID_FLOATING_SHIFT           2
#define PM6650_IRQ_STATUS_6_D_MINUS_HI                  BIT(3)
#define PM6650_IRQ_STATUS_6_D_MINUS_HI_SHIFT            3
#define PM6650_IRQ_STATUS_6_ID_GND                      BIT(4)
#define PM6650_IRQ_STATUS_6_ID_GND_SHIFT                4
#define PM6650_IRQ_STATUS_6_D_PLUS_HI                   BIT(5)
#define PM6650_IRQ_STATUS_6_D_PLUS_HI_SHIFT             5
#define PM6650_IRQ_STATUS_6_SN_VALID                    BIT(6)
#define PM6650_IRQ_STATUS_6_SN_VALID_SHIFT              6
#define PM6650_IRQ_STATUS_6_BUS_VALID                   BIT(7)
#define PM6650_IRQ_STATUS_6_BUS_VALID_SHIFT             7

/* Latched interrupts: USB, falling edge; write 1 to clear */
#define PM6650_IRQ_STATUS_7                             0x37
#define PM6650_IRQ_STATUS_7_CARKIT_INT                  BIT(0)
#define PM6650_IRQ_STATUS_7_CARKIT_INT_SHIFT            0
#define PM6650_IRQ_STATUS_7_BOFF_AON                    BIT(1)
#define PM6650_IRQ_STATUS_7_BOFF_AON_SHIFT              1
#define PM6650_IRQ_STATUS_7_ID_FLOATING                 BIT(2)
#define PM6650_IRQ_STATUS_7_ID_FLOATING_SHIFT           2
#define PM6650_IRQ_STATUS_7_D_MINUS_HI                  BIT(3)
#define PM6650_IRQ_STATUS_7_D_MINUS_HI_SHIFT            3
#define PM6650_IRQ_STATUS_7_ID_GND                      BIT(4)
#define PM6650_IRQ_STATUS_7_ID_GND_SHIFT                4
#define PM6650_IRQ_STATUS_7_D_PLUS_HI                   BIT(5)
#define PM6650_IRQ_STATUS_7_D_PLUS_HI_SHIFT             5
#define PM6650_IRQ_STATUS_7_SN_VALID                    BIT(6)
#define PM6650_IRQ_STATUS_7_SN_VALID_SHIFT              6
#define PM6650_IRQ_STATUS_7_BUS_VALID                   BIT(7)
#define PM6650_IRQ_STATUS_7_BUS_VALID_SHIFT             7

/* Interrupt mask: charger; 1 disables the interrupt */
#define PM6650_IRQ_MASK_1                               0x38
#define PM6650_IRQ_MASK_1_VCP                           BIT(0)
#define PM6650_IRQ_MASK_1_VCP_SHIFT                     0
#define PM6650_IRQ_MASK_1_PULSE_CHG_DONE                BIT(1)
#define PM6650_IRQ_MASK_1_PULSE_CHG_DONE_SHIFT          1
#define PM6650_IRQ_MASK_1_CHG_P_LIMITING                BIT(2)
#define PM6650_IRQ_MASK_1_CHG_P_LIMITING_SHIFT          2
#define PM6650_IRQ_MASK_1_CHG_I_LIMITING                BIT(3)
#define PM6650_IRQ_MASK_1_CHG_I_LIMITING_SHIFT          3
#define PM6650_IRQ_MASK_1_INVALID_USB                   BIT(4)
#define PM6650_IRQ_MASK_1_INVALID_USB_SHIFT             4
#define PM6650_IRQ_MASK_1_VALID_USB                     BIT(5)
#define PM6650_IRQ_MASK_1_VALID_USB_SHIFT               5
#define PM6650_IRQ_MASK_1_INVALID_CHG                   BIT(6)
#define PM6650_IRQ_MASK_1_INVALID_CHG_SHIFT             6
#define PM6650_IRQ_MASK_1_VALID_CHG                     BIT(7)
#define PM6650_IRQ_MASK_1_VALID_CHG_SHIFT               7

/* Interrupt mask: power-on; 1 disables the interrupt */
#define PM6650_IRQ_MASK_2                               0x39
#define PM6650_IRQ_MASK_2_KPD_PWRON_EVENT               BIT(0)
#define PM6650_IRQ_MASK_2_KPD_PWRON_EVENT_SHIFT         0
#define PM6650_IRQ_MASK_2_WDOG_TOUT                     BIT(1)
#define PM6650_IRQ_MASK_2_WDOG_TOUT_SHIFT               1
#define PM6650_IRQ_MASK_2_OVER_TEMP                     BIT(2)
#define PM6650_IRQ_MASK_2_OVER_TEMP_SHIFT               2
#define PM6650_IRQ_MASK_2_CABLE_IN                      BIT(3)
#define PM6650_IRQ_MASK_2_CABLE_IN_SHIFT                3
#define PM6650_IRQ_MASK_2_SMPL                          BIT(4)
#define PM6650_IRQ_MASK_2_SMPL_SHIFT                    4
#define PM6650_IRQ_MASK_2_PWR_RST                       BIT(5)
#define PM6650_IRQ_MASK_2_PWR_RST_SHIFT                 5
#define PM6650_IRQ_MASK_2_OSC_HALT                      BIT(6)
#define PM6650_IRQ_MASK_2_OSC_HALT_SHIFT                6
#define PM6650_IRQ_MASK_2_RTC_ALRM                      BIT(7)
#define PM6650_IRQ_MASK_2_RTC_ALRM_SHIFT                7

/* Interrupt mask: battery and power key; 1 disables the interrupt */
#define PM6650_IRQ_MASK_3                               0x3A
#define PM6650_IRQ_MASK_3_KPD_PWR_KEY_OFF               BIT(2)
#define PM6650_IRQ_MASK_3_KPD_PWR_KEY_OFF_SHIFT         2
#define PM6650_IRQ_MASK_3_KPD_PWR_KEY_ON                BIT(3)
#define PM6650_IRQ_MASK_3_KPD_PWR_KEY_ON_SHIFT          3
#define PM6650_IRQ_MASK_3_BAT_FET_ON                    BIT(4)
#define PM6650_IRQ_MASK_3_BAT_FET_ON_SHIFT              4
#define PM6650_IRQ_MASK_3_VBAT_DET                      BIT(5)
#define PM6650_IRQ_MASK_3_VBAT_DET_SHIFT                5
#define PM6650_IRQ_MASK_3_BAT_STAT_CHANGED              BIT(6)
#define PM6650_IRQ_MASK_3_BAT_STAT_CHANGED_SHIFT        6
#define PM6650_IRQ_MASK_3_T_STAT_CHANGED                BIT(7)
#define PM6650_IRQ_MASK_3_T_STAT_CHANGED_SHIFT          7

/* Interrupt mask: MPP1 to MPP8; 1 disables the interrupt */
#define PM6650_IRQ_MASK_4                               0x3B
#define PM6650_IRQ_MASK_4_MPP1                          BIT(0)
#define PM6650_IRQ_MASK_4_MPP1_SHIFT                    0
#define PM6650_IRQ_MASK_4_MPP2                          BIT(1)
#define PM6650_IRQ_MASK_4_MPP2_SHIFT                    1
#define PM6650_IRQ_MASK_4_MPP3                          BIT(2)
#define PM6650_IRQ_MASK_4_MPP3_SHIFT                    2
#define PM6650_IRQ_MASK_4_MPP4                          BIT(3)
#define PM6650_IRQ_MASK_4_MPP4_SHIFT                    3
#define PM6650_IRQ_MASK_4_MPP5                          BIT(4)
#define PM6650_IRQ_MASK_4_MPP5_SHIFT                    4
#define PM6650_IRQ_MASK_4_MPP6                          BIT(5)
#define PM6650_IRQ_MASK_4_MPP6_SHIFT                    5
#define PM6650_IRQ_MASK_4_MPP7                          BIT(6)
#define PM6650_IRQ_MASK_4_MPP7_SHIFT                    6
#define PM6650_IRQ_MASK_4_MPP8                          BIT(7)
#define PM6650_IRQ_MASK_4_MPP8_SHIFT                    7

/* Interrupt mask: MPP9 to MPP12; 1 disables the interrupt */
#define PM6650_IRQ_MASK_5                               0x3C
#define PM6650_IRQ_MASK_5_MPP9                          BIT(0)
#define PM6650_IRQ_MASK_5_MPP9_SHIFT                    0
#define PM6650_IRQ_MASK_5_MPP10                         BIT(1)
#define PM6650_IRQ_MASK_5_MPP10_SHIFT                   1
#define PM6650_IRQ_MASK_5_MPP11                         BIT(2)
#define PM6650_IRQ_MASK_5_MPP11_SHIFT                   2
#define PM6650_IRQ_MASK_5_MPP12                         BIT(3)
#define PM6650_IRQ_MASK_5_MPP12_SHIFT                   3

/* Interrupt mask: USB, rising edge; 1 disables the interrupt */
#define PM6650_IRQ_MASK_6                               0x3D
#define PM6650_IRQ_MASK_6_CARKIT_INT                    BIT(0)
#define PM6650_IRQ_MASK_6_CARKIT_INT_SHIFT              0
#define PM6650_IRQ_MASK_6_BOFF_AON                      BIT(1)
#define PM6650_IRQ_MASK_6_BOFF_AON_SHIFT                1
#define PM6650_IRQ_MASK_6_ID_FLOATING                   BIT(2)
#define PM6650_IRQ_MASK_6_ID_FLOATING_SHIFT             2
#define PM6650_IRQ_MASK_6_D_MINUS_HI                    BIT(3)
#define PM6650_IRQ_MASK_6_D_MINUS_HI_SHIFT              3
#define PM6650_IRQ_MASK_6_ID_GND                        BIT(4)
#define PM6650_IRQ_MASK_6_ID_GND_SHIFT                  4
#define PM6650_IRQ_MASK_6_D_PLUS_HI                     BIT(5)
#define PM6650_IRQ_MASK_6_D_PLUS_HI_SHIFT               5
#define PM6650_IRQ_MASK_6_SN_VALID                      BIT(6)
#define PM6650_IRQ_MASK_6_SN_VALID_SHIFT                6
#define PM6650_IRQ_MASK_6_BUS_VALID                     BIT(7)
#define PM6650_IRQ_MASK_6_BUS_VALID_SHIFT               7

/* Interrupt mask: USB, falling edge; 1 disables the interrupt */
#define PM6650_IRQ_MASK_7                               0x3E
#define PM6650_IRQ_MASK_7_CARKIT_INT                    BIT(0)
#define PM6650_IRQ_MASK_7_CARKIT_INT_SHIFT              0
#define PM6650_IRQ_MASK_7_BOFF_AON                      BIT(1)
#define PM6650_IRQ_MASK_7_BOFF_AON_SHIFT                1
#define PM6650_IRQ_MASK_7_ID_FLOATING                   BIT(2)
#define PM6650_IRQ_MASK_7_ID_FLOATING_SHIFT             2
#define PM6650_IRQ_MASK_7_D_MINUS_HI                    BIT(3)
#define PM6650_IRQ_MASK_7_D_MINUS_HI_SHIFT              3
#define PM6650_IRQ_MASK_7_ID_GND                        BIT(4)
#define PM6650_IRQ_MASK_7_ID_GND_SHIFT                  4
#define PM6650_IRQ_MASK_7_D_PLUS_HI                     BIT(5)
#define PM6650_IRQ_MASK_7_D_PLUS_HI_SHIFT               5
#define PM6650_IRQ_MASK_7_SN_VALID                      BIT(6)
#define PM6650_IRQ_MASK_7_SN_VALID_SHIFT                6
#define PM6650_IRQ_MASK_7_BUS_VALID                     BIT(7)
#define PM6650_IRQ_MASK_7_BUS_VALID_SHIFT               7

/* Current state: charger */
#define PM6650_IRQ_RT_1                                 0x3F
#define PM6650_IRQ_RT_1_VCP                             BIT(0)
#define PM6650_IRQ_RT_1_VCP_SHIFT                       0
#define PM6650_IRQ_RT_1_PULSE_CHG_DONE                  BIT(1)
#define PM6650_IRQ_RT_1_PULSE_CHG_DONE_SHIFT            1
#define PM6650_IRQ_RT_1_CHG_P_LIMITING                  BIT(2)
#define PM6650_IRQ_RT_1_CHG_P_LIMITING_SHIFT            2
#define PM6650_IRQ_RT_1_CHG_I_LIMITING                  BIT(3)
#define PM6650_IRQ_RT_1_CHG_I_LIMITING_SHIFT            3
#define PM6650_IRQ_RT_1_INVALID_USB                     BIT(4)
#define PM6650_IRQ_RT_1_INVALID_USB_SHIFT               4
#define PM6650_IRQ_RT_1_VALID_USB                       BIT(5)
#define PM6650_IRQ_RT_1_VALID_USB_SHIFT                 5
#define PM6650_IRQ_RT_1_INVALID_CHG                     BIT(6)
#define PM6650_IRQ_RT_1_INVALID_CHG_SHIFT               6
#define PM6650_IRQ_RT_1_VALID_CHG                       BIT(7)
#define PM6650_IRQ_RT_1_VALID_CHG_SHIFT                 7

/* Current state: power-on */
#define PM6650_IRQ_RT_2                                 0x40
#define PM6650_IRQ_RT_2_KPD_PWRON_EVENT                 BIT(0)
#define PM6650_IRQ_RT_2_KPD_PWRON_EVENT_SHIFT           0
#define PM6650_IRQ_RT_2_WDOG_TOUT                       BIT(1)
#define PM6650_IRQ_RT_2_WDOG_TOUT_SHIFT                 1
#define PM6650_IRQ_RT_2_OVER_TEMP                       BIT(2)
#define PM6650_IRQ_RT_2_OVER_TEMP_SHIFT                 2
#define PM6650_IRQ_RT_2_CABLE_IN                        BIT(3)
#define PM6650_IRQ_RT_2_CABLE_IN_SHIFT                  3
#define PM6650_IRQ_RT_2_SMPL                            BIT(4)
#define PM6650_IRQ_RT_2_SMPL_SHIFT                      4
#define PM6650_IRQ_RT_2_PWR_RST                         BIT(5)
#define PM6650_IRQ_RT_2_PWR_RST_SHIFT                   5
#define PM6650_IRQ_RT_2_OSC_HALT                        BIT(6)
#define PM6650_IRQ_RT_2_OSC_HALT_SHIFT                  6
#define PM6650_IRQ_RT_2_RTC_ALRM                        BIT(7)
#define PM6650_IRQ_RT_2_RTC_ALRM_SHIFT                  7

/* Current state: battery and power key */
#define PM6650_IRQ_RT_3                                 0x41
#define PM6650_IRQ_RT_3_KPD_PWR_KEY_OFF                 BIT(2)
#define PM6650_IRQ_RT_3_KPD_PWR_KEY_OFF_SHIFT           2
#define PM6650_IRQ_RT_3_KPD_PWR_KEY_ON                  BIT(3)
#define PM6650_IRQ_RT_3_KPD_PWR_KEY_ON_SHIFT            3
#define PM6650_IRQ_RT_3_BAT_FET_ON                      BIT(4)
#define PM6650_IRQ_RT_3_BAT_FET_ON_SHIFT                4
#define PM6650_IRQ_RT_3_VBAT_DET                        BIT(5)
#define PM6650_IRQ_RT_3_VBAT_DET_SHIFT                  5
#define PM6650_IRQ_RT_3_BAT_STAT_CHANGED                BIT(6)
#define PM6650_IRQ_RT_3_BAT_STAT_CHANGED_SHIFT          6
#define PM6650_IRQ_RT_3_T_STAT_CHANGED                  BIT(7)
#define PM6650_IRQ_RT_3_T_STAT_CHANGED_SHIFT            7

/* Current state: MPP1 to MPP8 */
#define PM6650_IRQ_RT_4                                 0x42
#define PM6650_IRQ_RT_4_MPP1                            BIT(0)
#define PM6650_IRQ_RT_4_MPP1_SHIFT                      0
#define PM6650_IRQ_RT_4_MPP2                            BIT(1)
#define PM6650_IRQ_RT_4_MPP2_SHIFT                      1
#define PM6650_IRQ_RT_4_MPP3                            BIT(2)
#define PM6650_IRQ_RT_4_MPP3_SHIFT                      2
#define PM6650_IRQ_RT_4_MPP4                            BIT(3)
#define PM6650_IRQ_RT_4_MPP4_SHIFT                      3
#define PM6650_IRQ_RT_4_MPP5                            BIT(4)
#define PM6650_IRQ_RT_4_MPP5_SHIFT                      4
#define PM6650_IRQ_RT_4_MPP6                            BIT(5)
#define PM6650_IRQ_RT_4_MPP6_SHIFT                      5
#define PM6650_IRQ_RT_4_MPP7                            BIT(6)
#define PM6650_IRQ_RT_4_MPP7_SHIFT                      6
#define PM6650_IRQ_RT_4_MPP8                            BIT(7)
#define PM6650_IRQ_RT_4_MPP8_SHIFT                      7

/* Current state: MPP9 to MPP12 */
#define PM6650_IRQ_RT_5                                 0x43
#define PM6650_IRQ_RT_5_MPP9                            BIT(0)
#define PM6650_IRQ_RT_5_MPP9_SHIFT                      0
#define PM6650_IRQ_RT_5_MPP10                           BIT(1)
#define PM6650_IRQ_RT_5_MPP10_SHIFT                     1
#define PM6650_IRQ_RT_5_MPP11                           BIT(2)
#define PM6650_IRQ_RT_5_MPP11_SHIFT                     2
#define PM6650_IRQ_RT_5_MPP12                           BIT(3)
#define PM6650_IRQ_RT_5_MPP12_SHIFT                     3

/* Current state: USB */
#define PM6650_IRQ_RT_6                                 0x44
#define PM6650_IRQ_RT_6_CARKIT_INT                      BIT(0)
#define PM6650_IRQ_RT_6_CARKIT_INT_SHIFT                0
#define PM6650_IRQ_RT_6_BOFF_AON                        BIT(1)
#define PM6650_IRQ_RT_6_BOFF_AON_SHIFT                  1
#define PM6650_IRQ_RT_6_ID_FLOATING                     BIT(2)
#define PM6650_IRQ_RT_6_ID_FLOATING_SHIFT               2
#define PM6650_IRQ_RT_6_D_MINUS_HI                      BIT(3)
#define PM6650_IRQ_RT_6_D_MINUS_HI_SHIFT                3
#define PM6650_IRQ_RT_6_ID_GND                          BIT(4)
#define PM6650_IRQ_RT_6_ID_GND_SHIFT                    4
#define PM6650_IRQ_RT_6_D_PLUS_HI                       BIT(5)
#define PM6650_IRQ_RT_6_D_PLUS_HI_SHIFT                 5
#define PM6650_IRQ_RT_6_SN_VALID                        BIT(6)
#define PM6650_IRQ_RT_6_SN_VALID_SHIFT                  6
#define PM6650_IRQ_RT_6_BUS_VALID                       BIT(7)
#define PM6650_IRQ_RT_6_BUS_VALID_SHIFT                 7

/* Backlight drivers */
#define PM6650_LCD_KPD_DRV                              0x48
#define PM6650_LCD_KPD_DRV_LCD_CURRENT                  MAKE_64BIT_MASK(0, 4)    // Display backlight current, 10 mA * code
#define PM6650_LCD_KPD_DRV_LCD_CURRENT_SHIFT            0
#define PM6650_LCD_KPD_DRV_KPD_CURRENT                  MAKE_64BIT_MASK(4, 4)    // Keypad backlight current, 10 mA * code
#define PM6650_LCD_KPD_DRV_KPD_CURRENT_SHIFT            4

/* Camera flash driver */
#define PM6650_FLASH_DRV                                0x49
#define PM6650_FLASH_DRV_MODE                           MAKE_64BIT_MASK(0, 2)    // Control mode
#define PM6650_FLASH_DRV_MODE_SHIFT                     0
#define PM6650_FLASH_DRV_POLARITY                       BIT(2)                   // Polarity of the control input
#define PM6650_FLASH_DRV_POLARITY_SHIFT                 2
#define PM6650_FLASH_DRV_CURRENT                        MAKE_64BIT_MASK(4, 4)    // Current, 20 mA * code
#define PM6650_FLASH_DRV_CURRENT_SHIFT                  4

/* Vibration motor driver */
#define PM6650_VIB_DRV                                  0x4A
#define PM6650_VIB_DRV_MODE                             MAKE_64BIT_MASK(0, 2)    // Control mode
#define PM6650_VIB_DRV_MODE_SHIFT                       0
#define PM6650_VIB_DRV_POLARITY                         BIT(2)                   // Polarity of the control input
#define PM6650_VIB_DRV_POLARITY_SHIFT                   2
#define PM6650_VIB_DRV_VOLTAGE                          MAKE_64BIT_MASK(3, 5)    // Voltage in steps of 100 mV, 0 is off
#define PM6650_VIB_DRV_VOLTAGE_SHIFT                    3

/* Speaker amplifier */
#define PM6650_SPEAKER                                  0x4B
#define PM6650_SPEAKER_DELAY                            BIT(2)                   // Switch-on delay, 10 ms or 100 ms
#define PM6650_SPEAKER_DELAY_SHIFT                      2
#define PM6650_SPEAKER_MUTE                             BIT(3)
#define PM6650_SPEAKER_MUTE_SHIFT                       3
#define PM6650_SPEAKER_EN                               BIT(4)
#define PM6650_SPEAKER_EN_SHIFT                         4
#define PM6650_SPEAKER_GAIN                             MAKE_64BIT_MASK(5, 3)    // -16 dB + 4 dB * code
#define PM6650_SPEAKER_GAIN_SHIFT                       5

/* USB transceiver, 0x0C after power-on */
#define PM6650_USB_XCVR                                 0x4C
#define PM6650_USB_XCVR_UART_TX_INVERT                  BIT(0)                   // Invert the transmit data in the UART mode
#define PM6650_USB_XCVR_UART_TX_INVERT_SHIFT            0
#define PM6650_USB_XCVR_UNK1                            BIT(1)
#define PM6650_USB_XCVR_UNK1_SHIFT                      1
#define PM6650_USB_XCVR_POWER                           MAKE_64BIT_MASK(2, 2)    // Power state
#define PM6650_USB_XCVR_POWER_SHIFT                     2
#define PM6650_USB_XCVR_POWER_ACTIVE                    0x0
#define PM6650_USB_XCVR_POWER_OFF                       0x4
#define PM6650_USB_XCVR_POWER_SUSPENDED                 0x8
#define PM6650_USB_XCVR_UNK6                            BIT(6)                   // The driver sets it together with SPEED for the USB mode
#define PM6650_USB_XCVR_UNK6_SHIFT                      6
#define PM6650_USB_XCVR_SPEED                           BIT(7)                   // USB speed
#define PM6650_USB_XCVR_SPEED_SHIFT                     7
#define PM6650_USB_XCVR_SPEED_LOW                       0x0
#define PM6650_USB_XCVR_SPEED_FULL                      0x80

/* USB OTG resistors and VBUS, 0x30 after power-on */
#define PM6650_USB_OTG                                  0x4D
#define PM6650_USB_OTG_VBUS_CHARGE                      BIT(0)                   // Charge VBUS
#define PM6650_USB_OTG_VBUS_CHARGE_SHIFT                0
#define PM6650_USB_OTG_VBUS_DISCHARGE                   BIT(1)                   // Discharge VBUS
#define PM6650_USB_OTG_VBUS_DISCHARGE_SHIFT             1
#define PM6650_USB_OTG_VBUS_SUPPLY                      BIT(2)                   // Supply VBUS
#define PM6650_USB_OTG_VBUS_SUPPLY_SHIFT                2
#define PM6650_USB_OTG_ID_GROUND                        BIT(3)                   // Connect the ID pin to ground
#define PM6650_USB_OTG_ID_GROUND_SHIFT                  3
#define PM6650_USB_OTG_DM_PULLDOWN                      BIT(4)                   // Pull-down of D-
#define PM6650_USB_OTG_DM_PULLDOWN_SHIFT                4
#define PM6650_USB_OTG_DP_PULLDOWN                      BIT(5)                   // Pull-down of D+
#define PM6650_USB_OTG_DP_PULLDOWN_SHIFT                5
#define PM6650_USB_OTG_DM_PULLUP                        BIT(6)                   // Pull-up of D-
#define PM6650_USB_OTG_DM_PULLUP_SHIFT                  6
#define PM6650_USB_OTG_DP_PULLUP                        BIT(7)                   // Pull-up of D+
#define PM6650_USB_OTG_DP_PULLUP_SHIFT                  7

/* USB car kit audio and supply of the USB transceiver, 0x08 after power-on */
#define PM6650_USB_CARKIT                               0x4E
#define PM6650_USB_CARKIT_UNK0                          BIT(0)
#define PM6650_USB_CARKIT_UNK0_SHIFT                    0
#define PM6650_USB_CARKIT_UNK1                          BIT(1)                   // Cleared by a non-zero first argument of pm_otg_config_usb_mode, set by 0
#define PM6650_USB_CARKIT_UNK1_SHIFT                    1
#define PM6650_USB_CARKIT_XCVR_SUPPLY                   BIT(2)                   // Supply of the USB transceiver
#define PM6650_USB_CARKIT_XCVR_SUPPLY_SHIFT             2
#define PM6650_USB_CARKIT_XCVR_SUPPLY_VREG_5V           0x0
#define PM6650_USB_CARKIT_XCVR_SUPPLY_VBUS              0x4
#define PM6650_USB_CARKIT_UNK3                          BIT(3)
#define PM6650_USB_CARKIT_UNK3_SHIFT                    3
#define PM6650_USB_CARKIT_INT_HYSTERESIS                BIT(4)                   // Hysteresis of the car kit interrupt
#define PM6650_USB_CARKIT_INT_HYSTERESIS_SHIFT          4
#define PM6650_USB_CARKIT_INT_HYSTERESIS_LARGE          0x0
#define PM6650_USB_CARKIT_INT_HYSTERESIS_SMALL          0x10
#define PM6650_USB_CARKIT_AUDIO                         MAKE_64BIT_MASK(5, 3)    // Audio connections of the car kit
#define PM6650_USB_CARKIT_AUDIO_SHIFT                   5
#define PM6650_USB_CARKIT_AUDIO_OFF                     0x0
#define PM6650_USB_CARKIT_AUDIO_MIC                     0x20
#define PM6650_USB_CARKIT_AUDIO_MONO                    0x80
#define PM6650_USB_CARKIT_AUDIO_MONO_MIC                0xA0
#define PM6650_USB_CARKIT_AUDIO_STEREO                  0xC0
#define PM6650_USB_CARKIT_AUDIO_TEST                    0xE0

/* Multipurpose pins, 0 is MPP1 */
#define PM6650_MPP(n)                                   (0x50 + ((n) * 0x1))
#define PM6650_MPP_CTRL                                 MAKE_64BIT_MASK(0, 2)    // Level, source or resistor
#define PM6650_MPP_CTRL_SHIFT                           0
#define PM6650_MPP_LEVEL                                MAKE_64BIT_MASK(2, 3)    // Supply, analog line, voltage or current
#define PM6650_MPP_LEVEL_SHIFT                          2
#define PM6650_MPP_TYPE                                 MAKE_64BIT_MASK(5, 3)    // Pin type
#define PM6650_MPP_TYPE_SHIFT                           5
#define PM6650_MPP_TYPE_DIGITAL_INPUT                   0x0
#define PM6650_MPP_TYPE_DIGITAL_OUTPUT                  0x20
#define PM6650_MPP_TYPE_BIDIRECTIONAL                   0x40
#define PM6650_MPP_TYPE_ANALOG_INPUT                    0x60
#define PM6650_MPP_TYPE_ANALOG_OUTPUT                   0x80
#define PM6650_MPP_TYPE_CURRENT_SINK                    0xA0

/* Buck converter settings (inferred) */
#define PM6650_SMPS_TRIM(n)                             (0x5C + ((n) * 0x1))

/* Commands of the charger; 0xE0 + n trims the VBATDET threshold */
#define PM6650_CHARGER_CMD                              0x75
#define PM6650_CHARGER_CMD_COMMAND                      MAKE_64BIT_MASK(0, 8)
#define PM6650_CHARGER_CMD_COMMAND_SHIFT                0
#define PM6650_CHARGER_CMD_COMMAND_USB_SUSPEND_OFF      0xC0
#define PM6650_CHARGER_CMD_COMMAND_USB_SUSPEND_ON       0xC1

/* The driver writes 0xB0 */
#define PM6650_UNK76                                    0x76

/* The driver writes 0x98 and then 0 */
#define PM6650_UNK79                                    0x79

/* Commands of the power-on logic and the TCXO output */
#define PM6650_POWER_ON_CMD                             0x7A
#define PM6650_POWER_ON_CMD_COMMAND                     MAKE_64BIT_MASK(0, 8)
#define PM6650_POWER_ON_CMD_COMMAND_SHIFT               0
#define PM6650_POWER_ON_CMD_COMMAND_TCXO_DRIVE_LOW      0x0
#define PM6650_POWER_ON_CMD_COMMAND_TCXO_DRIVE_HIGH     0x8
#define PM6650_POWER_ON_CMD_COMMAND_CANCEL_TIMER_ON     0x14
#define PM6650_POWER_ON_CMD_COMMAND_CANCEL_TIMER_OFF    0x15

/* The driver writes it only while CABLE_PWR_ON_UNLOCK.EN is set */
#define PM6650_CABLE_PWR_ON                             0x7C
#define PM6650_CABLE_PWR_ON_DISABLE                     BIT(4)                   // Disable the cable power-on; revisions up to 6 have the inverse polarity
#define PM6650_CABLE_PWR_ON_DISABLE_SHIFT               4
#define PM6650_CABLE_PWR_ON_DISABLE_FOREVER             BIT(7)                   // Set together with DISABLE and cleared after 1 ms: disable it permanently
#define PM6650_CABLE_PWR_ON_DISABLE_FOREVER_SHIFT       7

/* Write access to CABLE_PWR_ON */
#define PM6650_CABLE_PWR_ON_UNLOCK                      0x7F
#define PM6650_CABLE_PWR_ON_UNLOCK_EN                   BIT(6)
#define PM6650_CABLE_PWR_ON_UNLOCK_EN_SHIFT             6

extern const DebugRegs pm6650_debug_regs;
