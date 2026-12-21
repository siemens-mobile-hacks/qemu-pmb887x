#pragma once

#include "qemu/debug-regs.h"
#include "hw/ifx/mod-regs.h"

// ADC [MOD_NUM=F024, MOD_REV=10, MOD_32BIT=C0]
// ADC [MOD_NUM=F024, MOD_REV=21, MOD_32BIT=C0]
// Measurement Interface and Analog Control
#define ADC_IO_SIZE                     0x00100000
/* Clock Control Register */
#define ADC_CLC                         0x00

/* Module Identifier Register */
#define ADC_ID                          0x08

/* Analog Control Register */
#define ADC_ANA_CTRL                    0x14
#define ADC_ANA_CTRL_RXREF_PU           (1 << 0)         // RX Local Reference Buffer Switch
#define ADC_ANA_CTRL_RXREF_PU_SHIFT     0
#define ADC_ANA_CTRL_BG_PWUP            (1 << 1)         // Band-Gap Power Control
#define ADC_ANA_CTRL_BG_PWUP_SHIFT      1
#define ADC_ANA_CTRL_PA_OFF1            (1 << 2)         // PAOUT1 Analog Offset Correction
#define ADC_ANA_CTRL_PA_OFF1_SHIFT      2
#define ADC_ANA_CTRL_PA_OFF1_NONE       0x0
#define ADC_ANA_CTRL_PA_OFF1_MINUS_50MV 0x4
#define ADC_ANA_CTRL_TX_DIS             (1 << 4)         // Disable Analog Part of Modulator Unit
#define ADC_ANA_CTRL_TX_DIS_SHIFT       4
#define ADC_ANA_CTRL_TXREF_PU           (1 << 8)         // TX Local Reference Buffer Switch
#define ADC_ANA_CTRL_TXREF_PU_SHIFT     8
#define ADC_ANA_CTRL_PAOPM1             (1 << 14)        // PAOUT1 Output Buffer Operation Mode
#define ADC_ANA_CTRL_PAOPM1_SHIFT       14
#define ADC_ANA_CTRL_PAOPM1_STANDARD    0x0
#define ADC_ANA_CTRL_PAOPM1_ENHANCED    0x4000
#define ADC_ANA_CTRL_PA_CAL1            (0x3F << 16)     // PAOUT1 Digital Offset Correction
#define ADC_ANA_CTRL_PA_CAL1_SHIFT      16
#define ADC_ANA_CTRL_TREF               (0xFU << 28)     // Common Mode Voltage for Baseband TX Path
#define ADC_ANA_CTRL_TREF_SHIFT         28
#define ADC_ANA_CTRL_TREF_0_955V        0x0
#define ADC_ANA_CTRL_TREF_1_010V        0x10000000
#define ADC_ANA_CTRL_TREF_1_065V        0x20000000
#define ADC_ANA_CTRL_TREF_1_120V        0x30000000
#define ADC_ANA_CTRL_TREF_1_175V        0x40000000
#define ADC_ANA_CTRL_TREF_1_230V        0x50000000
#define ADC_ANA_CTRL_TREF_1_285V        0x60000000
#define ADC_ANA_CTRL_TREF_1_340V        0x70000000
#define ADC_ANA_CTRL_TREF_0_900V        0xF0000000

/* Measurement Control Register */
#define ADC_CTRL                        0x18
#define ADC_CTRL_MX                     (0x3F << 0)      // Measurement mode
#define ADC_CTRL_MX_SHIFT               0
#define ADC_CTRL_MX_OFF                 0x0
#define ADC_CTRL_MX_M0                  0x1
#define ADC_CTRL_MX_M1                  0x2
#define ADC_CTRL_MX_M2                  0x3
#define ADC_CTRL_MX_M7                  0x8
#define ADC_CTRL_MX_M8                  0x9
#define ADC_CTRL_MX_M9                  0xA
#define ADC_CTRL_MX_M10                 0xB
#define ADC_CTRL_MX_M0_M9_A             0xC
#define ADC_CTRL_MX_M1_M9_A             0xD
#define ADC_CTRL_MX_M2_M9_A             0xE
#define ADC_CTRL_MX_M8_M7_A             0x13
#define ADC_CTRL_MX_M1_M8_A             0x14
#define ADC_CTRL_MX_M2_M7_A             0x15
#define ADC_CTRL_MX_M0_M9_B             0x18
#define ADC_CTRL_MX_M1_M9_B             0x19
#define ADC_CTRL_MX_M2_M9_B             0x1A
#define ADC_CTRL_MX_M1_M8_B             0x1D
#define ADC_CTRL_MX_M8_M7_B             0x20
#define ADC_CTRL_MX_M2_M7_B             0x21
#define ADC_CTRL_INV                    (1 << 6)         // Inversion of Pre-Amplifier Input
#define ADC_CTRL_INV_SHIFT              6
#define ADC_CTRL_CSEL                   (1 << 11)        // Fast Settling of Pre-Amplifier
#define ADC_CTRL_CSEL_SHIFT             11
#define ADC_CTRL_TC                     (0x7 << 12)      // Current Source for Current Measurement Mode
#define ADC_CTRL_TC_SHIFT               12
#define ADC_CTRL_TC_OFF                 0x0
#define ADC_CTRL_TC_I_30                0x1000
#define ADC_CTRL_TC_I_60                0x2000
#define ADC_CTRL_TC_I_90                0x3000
#define ADC_CTRL_TC_I_120               0x4000
#define ADC_CTRL_TC_I_150               0x5000
#define ADC_CTRL_TC_I_180               0x6000
#define ADC_CTRL_TC_I_210               0x7000
#define ADC_CTRL_FREQ                   (0x7 << 16)      // ADC Sampling Rate Control
#define ADC_CTRL_FREQ_SHIFT             16
#define ADC_CTRL_FREQ_SINGLE_SHOT       0x0
#define ADC_CTRL_FREQ_DIV_640           0x10000
#define ADC_CTRL_FREQ_DIV_320           0x20000
#define ADC_CTRL_FREQ_DIV_160           0x30000
#define ADC_CTRL_FREQ_DIV_80            0x40000
#define ADC_CTRL_FREQ_DIV_40            0x50000
#define ADC_CTRL_FREQ_DIV_20            0x60000
#define ADC_CTRL_FREQ_DIV_15            0x70000
#define ADC_CTRL_BUFSIZE                (0x7 << 19)      // Size of Output Buffer
#define ADC_CTRL_BUFSIZE_SHIFT          19
#define ADC_CTRL_BUFSIZE_1              0x0
#define ADC_CTRL_BUFSIZE_2              0x80000
#define ADC_CTRL_BUFSIZE_3              0x100000
#define ADC_CTRL_BUFSIZE_4              0x180000
#define ADC_CTRL_BUFSIZE_5              0x200000
#define ADC_CTRL_BUFSIZE_6              0x280000
#define ADC_CTRL_BUFSIZE_7              0x300000
#define ADC_CTRL_BUFSIZE_8              0x380000
#define ADC_CTRL_MXREF                  (0xF << 22)      // Reference Measurement Mode
#define ADC_CTRL_MXREF_SHIFT            22
#define ADC_CTRL_MXREF_OFF              0x0
#define ADC_CTRL_MXREF_M0               0x400000
#define ADC_CTRL_MXREF_M1               0x800000
#define ADC_CTRL_MXREF_M2               0xC00000
#define ADC_CTRL_MXREF_M7               0x2000000
#define ADC_CTRL_MXREF_M8               0x2400000
#define ADC_CTRL_MXREF_M9               0x2800000
#define ADC_CTRL_MXREF_M10              0x2C00000
#define ADC_CTRL_MXREF_M0_M9_A          0x3000000
#define ADC_CTRL_MXREF_M1_M9_A          0x3400000
#define ADC_CTRL_MXREF_M2_M9_A          0x3800000
#define ADC_CTRL_ENSTOP                 (1 << 27)        // Circular Output Buffer Disable
#define ADC_CTRL_ENSTOP_SHIFT           27
#define ADC_CTRL_ENTRIG                 (1 << 28)        // Triggered Mode Enable
#define ADC_CTRL_ENTRIG_SHIFT           28
#define ADC_CTRL_ADCON                  (1 << 29)        // ADC Power Save Control
#define ADC_CTRL_ADCON_SHIFT            29
#define ADC_CTRL_START                  (1U << 31)       // Start Conversion
#define ADC_CTRL_START_SHIFT            31

/* Measurement Status Register */
#define ADC_STAT                        0x1C
#define ADC_STAT_WPTR                   (0x7 << 0)       // Write Pointer – Index of latest valid MEAS_DATAx written
#define ADC_STAT_WPTR_SHIFT             0
#define ADC_STAT_BUSY                   (1 << 30)        // ADC Busy Flag
#define ADC_STAT_BUSY_SHIFT             30
#define ADC_STAT_READY                  (1U << 31)       // Data Ready Flag
#define ADC_STAT_READY_SHIFT            31

/* Measurement Data Register */
#define ADC_DATA0                       0x20
#define ADC_DATA1                       0x24
#define ADC_DATA2                       0x28
#define ADC_DATA3                       0x2C
#define ADC_DATA4                       0x30
#define ADC_DATA5                       0x34
#define ADC_DATA6                       0x38
#define ADC_DATA7                       0x3C

/* Measurement Peripheral Clock Control Register */
#define ADC_CLK                         0x40
#define ADC_CLK_K                       (0xFF << 0)      // Numerator of Fractional Divider
#define ADC_CLK_K_SHIFT                 0
#define ADC_CLK_L                       (0xFF << 8)      // Denominator of Fractional Divider
#define ADC_CLK_L_SHIFT                 8

/* Service Routing Control Register */
#define ADC_SRC0                        0xF0
#define ADC_SRC1                        0xF4

extern const DebugRegs ifx_adc_debug_regs;
