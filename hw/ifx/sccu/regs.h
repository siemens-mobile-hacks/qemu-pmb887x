#pragma once

#include "qemu/debug-regs.h"
#include "hw/ifx/mod-regs.h"

// SCCU
// Standby Clock Control Unit
#define SCCU_IO_SIZE                    0x00100000
/* Standby Power Control Register */
#define SCCU_SPCR                       0x10
#define SCCU_SPCR_DPDN                  (1 << 0)         // VDD DSP Supply Domain Reset in Standby Mode
#define SCCU_SPCR_DPDN_SHIFT            0
#define SCCU_SPCR_APDN                  (1 << 1)         // Analog Supply Domain Reset in Standby Mode
#define SCCU_SPCR_APDN_SHIFT            1
#define SCCU_SPCR_DROFF                 (1 << 5)         // Force DSP ROM Off Immediately
#define SCCU_SPCR_DROFF_SHIFT           5
#define SCCU_SPCR_DREN                  (1 << 6)         // Enable DSP ROM Power-Off When VCXO and Shaper Power Are Off
#define SCCU_SPCR_DREN_SHIFT            6

/* Sleep Duration Value Register */
#define SCCU_TDMINI                     0x14
#define SCCU_TDMINI_TDMAIN              (0x1FFF << 0)    // Duration (-1) of the Sleep Time in TDMA Frames
#define SCCU_TDMINI_TDMAIN_SHIFT        0

/* Sleep Duration Status Register */
#define SCCU_TDMOUT                     0x18
#define SCCU_TDMOUT_TDMAOUT             (0x1FFF << 0)    // Number of Frames Minus 1 During Which the GSM Timer Remained Frozen
#define SCCU_TDMOUT_TDMAOUT_SHIFT       0

/* Sleep Control Register */
#define SCCU_SLPCTRL                    0x1C
#define SCCU_SLPCTRL_REFEN              (1 << 0)         // Reference Enable
#define SCCU_SLPCTRL_REFEN_SHIFT        0
#define SCCU_SLPCTRL_SLPEN              (1 << 1)         // Sleep Enable
#define SCCU_SLPCTRL_SLPEN_SHIFT        1
#define SCCU_SLPCTRL_SLPRST             (1 << 2)         // Reset Sleep Counter
#define SCCU_SLPCTRL_SLPRST_SHIFT       2
#define SCCU_SLPCTRL_SLPSTP             (1 << 3)         // Sleep Stop
#define SCCU_SLPCTRL_SLPSTP_SHIFT       3
#define SCCU_SLPCTRL_REFERR             (1 << 4)         // Reference Error Flag
#define SCCU_SLPCTRL_REFERR_SHIFT       4
#define SCCU_SLPCTRL_HWACTDI            (1 << 5)         // Sleep Start Activation Disable
#define SCCU_SLPCTRL_HWACTDI_SHIFT      5

/* Standby Clock Reference Input Register */
#define SCCU_REFIN                      0x20
#define SCCU_REFIN_REFIN                (0x1FFF << 0)    // MCU-Controlled Reference Value (1 LSB = 1.043 ppm)
#define SCCU_REFIN_REFIN_SHIFT          0

/* Reference Calibration Output Values Register */
#define SCCU_REF                        0x24
#define SCCU_REF_REFOUT                 (0x1FFF << 0)    // Fine Reference Frequency Measurement (1 LSB = 1.043 ppm)
#define SCCU_REF_REFOUT_SHIFT           0
#define SCCU_REF_REFPOS                 (0x1FFF << 16)   // Coarse Slow Crystal Frequency Measurement (1 LSB = 1/8 TDMA Frame)
#define SCCU_REF_REFPOS_SHIFT           16

/* Xtal Oscillator Number Register */
#define SCCU_NQTZ                       0x28
#define SCCU_NQTZ_NQTZ                  (0xFF << 0)      // Number of Slow Xtal Oscillator Periods in One TDMA Frame
#define SCCU_NQTZ_NQTZ_SHIFT            0

/* Switch Control Register */
#define SCCU_SCCTRL                     0x2C
#define SCCU_SCCTRL_UCSLP               (1 << 0)         // Sleep Command
#define SCCU_SCCTRL_UCSLP_SHIFT         0
#define SCCU_SCCTRL_UCWUP               (1 << 1)         // Wakeup Command
#define SCCU_SCCTRL_UCWUP_SHIFT         1
#define SCCU_SCCTRL_SSCRST              (1 << 2)         // Reset Command
#define SCCU_SCCTRL_SSCRST_SHIFT        2

/* Wakeup Timing Register */
#define SCCU_WAIT                       0x30
#define SCCU_WAIT_WAIT                  (0x3F << 0)      // VCXO Wait Loop Duration
#define SCCU_WAIT_WAIT_SHIFT            0
#define SCCU_WAIT_PREWUP                (0x3 << 16)      // Pre-Wakeup Time in TDMA Frames Minus 1
#define SCCU_WAIT_PREWUP_SHIFT          16

/* Hardware Wakeup Control Register */
#define SCCU_HWWAKEUP                   0x34
#define SCCU_HWWAKEUP_RTC_EN            (1 << 8)         // Enable Sleep Mode Termination by RTC Block
#define SCCU_HWWAKEUP_RTC_EN_SHIFT      8
#define SCCU_HWWAKEUP_KPD_EN            (1 << 9)         // Enable Sleep Mode Termination by Keypad
#define SCCU_HWWAKEUP_KPD_EN_SHIFT      9
#define SCCU_HWWAKEUP_SIM_EN            (1 << 10)        // Enable Sleep Mode Termination by SIM Card Insertion/Removal
#define SCCU_HWWAKEUP_SIM_EN_SHIFT      10
#define SCCU_HWWAKEUP_EXT_EN            (1 << 12)        // Enable Wakeup by CAPCOM or External Interrupt Pins
#define SCCU_HWWAKEUP_EXT_EN_SHIFT      12
#define SCCU_HWWAKEUP_ICU_EN            (1 << 16)        // Enable Wakeup by an Interrupt Request to the CPU
#define SCCU_HWWAKEUP_ICU_EN_SHIFT      16

/* Clock Status Register */
#define SCCU_SCCUCLKSTA                 0x40
#define SCCU_SCCUCLKSTA_CPUCLK          (1 << 0)         // Status of the MCU Clock
#define SCCU_SCCUCLKSTA_CPUCLK_SHIFT    0
#define SCCU_SCCUCLKSTA_GSMCLK          (1 << 1)         // Status of the System Interface Clock
#define SCCU_SCCUCLKSTA_GSMCLK_SHIFT    1

/* State Machine Status Register */
#define SCCU_SCCUMSTA                   0x44
#define SCCU_SCCUMSTA_UC_ON             (1 << 0)         // SCCU State Machine Is in μC On State (S1)
#define SCCU_SCCUMSTA_UC_ON_SHIFT       0
#define SCCU_SCCUMSTA_UC_OFF            (1 << 1)         // SCCU State Machine Is in μC Off State (S2)
#define SCCU_SCCUMSTA_UC_OFF_SHIFT      1
#define SCCU_SCCUMSTA_TCXO_OFF          (1 << 2)         // SCCU State Machine Is in TCXO Off State (S3)
#define SCCU_SCCUMSTA_TCXO_OFF_SHIFT    2
#define SCCU_SCCUMSTA_TCXO_ON           (1 << 3)         // SCCU State Machine Is in TCXO On State (S4)
#define SCCU_SCCUMSTA_TCXO_ON_SHIFT     3
#define SCCU_SCCUMSTA_SHAP_ON           (1 << 4)         // SCCU State Machine Is in Shaper On State (S5)
#define SCCU_SCCUMSTA_SHAP_ON_SHIFT     4

/* GSM Sleep Timer Wakeup Service Request Register */
#define SCCU_WAKE_SRC                   0xA0

/* Hardware Wakeup Service Request Register, set when a HWWAKEUP source ends the sleep */
#define SCCU_HWWUP_SRC                  0xA8

extern const DebugRegs ifx_sccu_debug_regs;
