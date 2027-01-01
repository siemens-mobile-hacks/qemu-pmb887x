#pragma once

#include "qemu/debug-regs.h"

// ADIE
// Analog registers behind the SBI: audio codec and housekeeping ADC
#define ADIE_IO_SIZE                                0x00000083
#define ADIE_CODEC_UNK_A0                           0x00
#define ADIE_CODEC_UNK_A1                           0x01
#define ADIE_CODEC_UNK_A2                           0x02
#define ADIE_CODEC_UNK_A3                           0x03
#define ADIE_CODEC_UNK_A4                           0x04
#define ADIE_CODEC_UNK_A5                           0x05
#define ADIE_CODEC_UNK_A6                           0x06
#define ADIE_CODEC_UNK_A7                           0x07
#define ADIE_CODEC_UNK_A8                           0x08
#define ADIE_CODEC_UNK_A9                           0x09
#define ADIE_CODEC_UNK_A10                          0x0A
#define ADIE_CODEC_UNK_A11                          0x0B
#define ADIE_CODEC_UNK_A12                          0x0C
#define ADIE_CODEC_UNK_A13                          0x0D
#define ADIE_CODEC_UNK_A14                          0x0E
#define ADIE_CODEC_UNK_A15                          0x0F
#define ADIE_CODEC_UNK_A16                          0x10
#define ADIE_CODEC_UNK_A17                          0x11
#define ADIE_CODEC_UNK_A18                          0x12
#define ADIE_CODEC_UNK_A19                          0x13
#define ADIE_CODEC_UNK_A20                          0x14
#define ADIE_CODEC_UNK_A21                          0x15
#define ADIE_CODEC_UNK_A22                          0x16
#define ADIE_CODEC_UNK_A23                          0x17
#define ADIE_CODEC_UNK_A24                          0x18
#define ADIE_CODEC_UNK_A25                          0x19
#define ADIE_CODEC_UNK_A26                          0x1A
#define ADIE_CODEC_UNK_A27                          0x1B
#define ADIE_CODEC_UNK_A28                          0x1C
#define ADIE_CODEC_UNK_A29                          0x1D
#define ADIE_CODEC_UNK_A30                          0x1E
#define ADIE_CODEC_UNK_A31                          0x1F
#define ADIE_CODEC_UNK_A32                          0x20
#define ADIE_CODEC_UNK_A33                          0x21
#define ADIE_CODEC_UNK_A34                          0x22

/* Microphone input */
#define ADIE_CODEC_C1                               0x23
#define ADIE_CODEC_C1_UNK0                          (1 << 0)     // Set for the devices that only play
#define ADIE_CODEC_C1_UNK0_SHIFT                    0
#define ADIE_CODEC_C1_MICSEL                        (0x7 << 1)   // Microphone input
#define ADIE_CODEC_C1_MICSEL_SHIFT                  1
#define ADIE_CODEC_C1_MICSEL_NONE                   0x0
#define ADIE_CODEC_C1_MICSEL_MIC2                   0x4
#define ADIE_CODEC_C1_MICSEL_MIC1                   0x8
#define ADIE_CODEC_C1_MIC_AMP1_GAIN                 (0x7 << 4)   // Gain of the first microphone amplifier (the order of the values is inferred)
#define ADIE_CODEC_C1_MIC_AMP1_GAIN_SHIFT           4
#define ADIE_CODEC_C1_MIC_AMP1_GAIN_MINUS_2DB       0x0
#define ADIE_CODEC_C1_MIC_AMP1_GAIN_PLUS_6DB        0x10
#define ADIE_CODEC_C1_MIC_AMP1_GAIN_PLUS_8DB        0x20
#define ADIE_CODEC_C1_MIC_AMP1_GAIN_PLUS_16DB       0x40

#define ADIE_CODEC_UNK_B0                           0x24
#define ADIE_CODEC_UNK_B1                           0x25
#define ADIE_CODEC_UNK_B2                           0x26
#define ADIE_CODEC_UNK_B3                           0x27

/* Output of the receive path */
#define ADIE_CODEC_OUTPUT                           0x28
#define ADIE_CODEC_OUTPUT_AUXO                      (0x7 << 3)   // Mode of the auxiliary output, with 0 the sound goes to the earphone amplifier
#define ADIE_CODEC_OUTPUT_AUXO_SHIFT                3
#define ADIE_CODEC_OUTPUT_AUXO_OFF                  0x0
#define ADIE_CODEC_OUTPUT_AUXO_HEADSET_MONO         0x8
#define ADIE_CODEC_OUTPUT_AUXO_MONO                 0x10
#define ADIE_CODEC_OUTPUT_AUXO_STEREO               0x20
#define ADIE_CODEC_OUTPUT_UNK6                      (1 << 6)     // Always 1
#define ADIE_CODEC_OUTPUT_UNK6_SHIFT                6
#define ADIE_CODEC_OUTPUT_UNK7                      (1 << 7)     // Set together with HEADSET_MONO
#define ADIE_CODEC_OUTPUT_UNK7_SHIFT                7

#define ADIE_CODEC_UNK_C0                           0x29
#define ADIE_CODEC_UNK_C1                           0x2A
#define ADIE_CODEC_UNK_C2                           0x2B
#define ADIE_CODEC_UNK_C3                           0x2C
#define ADIE_CODEC_UNK_C4                           0x2D
#define ADIE_CODEC_UNK_C5                           0x2E
#define ADIE_CODEC_UNK_C6                           0x2F

/* Input and reference of the HKADC */
#define ADIE_HKADC_CONFIG                           0x30
#define ADIE_HKADC_CONFIG_CHANNEL                   (0x7 << 1)   // Input: 0 to 5 are HKAIN0 to HKAIN5, 7 is the internal reference of 1.826 V
#define ADIE_HKADC_CONFIG_CHANNEL_SHIFT             1
#define ADIE_HKADC_CONFIG_VREF                      (0x7 << 4)   // Reference voltage, the values 4 to 7 are VDD_A
#define ADIE_HKADC_CONFIG_VREF_SHIFT                4
#define ADIE_HKADC_CONFIG_VREF_1V826                0x0
#define ADIE_HKADC_CONFIG_VREF_1V217                0x10
#define ADIE_HKADC_CONFIG_VREF_0V609                0x20
#define ADIE_HKADC_CONFIG_VREF_VDD_A                0x40

/* Setup of the HKADC */
#define ADIE_HKADC_SETUP                            0x31
#define ADIE_HKADC_SETUP_RESET                      (1 << 0)     // Pulsed at the initialization and after an error (inferred)
#define ADIE_HKADC_SETUP_RESET_SHIFT                0
#define ADIE_HKADC_SETUP_CONVERT_ON_CONFIG_WR       (1 << 1)     // A write of HKADC_CONFIG starts a conversion (inferred)
#define ADIE_HKADC_SETUP_CONVERT_ON_CONFIG_WR_SHIFT 1
#define ADIE_HKADC_SETUP_UNK2                       (1 << 2)     // Set by the boot firmware, cleared by AMSS
#define ADIE_HKADC_SETUP_UNK2_SHIFT                 2
#define ADIE_HKADC_SETUP_UNK4                       (1 << 4)     // Always 1
#define ADIE_HKADC_SETUP_UNK4_SHIFT                 4
#define ADIE_HKADC_SETUP_CLK_DIV                    (0x3 << 5)   // Divider of the ADC clock from HKADC_CLK_CTL (codes inferred from the MSM6280)
#define ADIE_HKADC_SETUP_CLK_DIV_SHIFT              5
#define ADIE_HKADC_SETUP_CLK_DIV_2                  0x0
#define ADIE_HKADC_SETUP_CLK_DIV_4                  0x20
#define ADIE_HKADC_SETUP_CLK_DIV_8                  0x40
#define ADIE_HKADC_SETUP_CLK_DIV_16                 0x60

/* A write starts a conversion */
#define ADIE_HKADC_CONV_START                       0x32

/* Result of the last conversion */
#define ADIE_HKADC_DATA                             0x33

/* Status of the HKADC */
#define ADIE_HKADC_STATUS                           0x34
#define ADIE_HKADC_STATUS_EOC                       (1 << 0)     // The conversion is complete
#define ADIE_HKADC_STATUS_EOC_SHIFT                 0

#define ADIE_CODEC_UNK_D0                           0x35
#define ADIE_CODEC_UNK_D1                           0x36
#define ADIE_CODEC_UNK_D2                           0x37
#define ADIE_CODEC_UNK_D3                           0x38
#define ADIE_CODEC_UNK_D4                           0x39
#define ADIE_CODEC_UNK_D5                           0x3A
#define ADIE_CODEC_UNK_D6                           0x3B
#define ADIE_CODEC_UNK_D7                           0x3C
#define ADIE_CODEC_UNK_D8                           0x3D
#define ADIE_CODEC_UNK_D9                           0x3E
#define ADIE_CODEC_UNK_D10                          0x3F
#define ADIE_CODEC_UNK_D11                          0x40
#define ADIE_CODEC_UNK_D12                          0x41
#define ADIE_CODEC_UNK_D13                          0x42
#define ADIE_CODEC_UNK_D14                          0x43
#define ADIE_CODEC_UNK_D15                          0x44
#define ADIE_CODEC_UNK_D16                          0x45
#define ADIE_CODEC_UNK_D17                          0x46
#define ADIE_CODEC_UNK_D18                          0x47
#define ADIE_CODEC_UNK_D19                          0x48
#define ADIE_CODEC_UNK_D20                          0x49
#define ADIE_CODEC_UNK_D21                          0x4A
#define ADIE_CODEC_UNK_D22                          0x4B
#define ADIE_CODEC_UNK_D23                          0x4C
#define ADIE_CODEC_UNK_D24                          0x4D
#define ADIE_CODEC_UNK_D25                          0x4E
#define ADIE_CODEC_UNK_D26                          0x4F
#define ADIE_CODEC_UNK_D27                          0x50
#define ADIE_CODEC_UNK_D28                          0x51
#define ADIE_CODEC_UNK_D29                          0x52
#define ADIE_CODEC_UNK_D30                          0x53
#define ADIE_CODEC_UNK_D31                          0x54
#define ADIE_CODEC_UNK_D32                          0x55
#define ADIE_CODEC_UNK_D33                          0x56
#define ADIE_CODEC_UNK_D34                          0x57
#define ADIE_CODEC_UNK_D35                          0x58
#define ADIE_CODEC_UNK_D36                          0x59
#define ADIE_CODEC_UNK_D37                          0x5A
#define ADIE_CODEC_UNK_D38                          0x5B
#define ADIE_CODEC_UNK_D39                          0x5C
#define ADIE_CODEC_UNK_D40                          0x5D
#define ADIE_CODEC_UNK_D41                          0x5E
#define ADIE_CODEC_UNK_D42                          0x5F
#define ADIE_CODEC_UNK_D43                          0x60
#define ADIE_CODEC_UNK_D44                          0x61
#define ADIE_CODEC_UNK_D45                          0x62
#define ADIE_CODEC_UNK_D46                          0x63
#define ADIE_CODEC_UNK_D47                          0x64
#define ADIE_CODEC_UNK_D48                          0x65
#define ADIE_CODEC_UNK_D49                          0x66
#define ADIE_CODEC_UNK_D50                          0x67
#define ADIE_CODEC_UNK_D51                          0x68
#define ADIE_CODEC_UNK_D52                          0x69
#define ADIE_CODEC_UNK_D53                          0x6A
#define ADIE_CODEC_UNK_D54                          0x6B
#define ADIE_CODEC_UNK_D55                          0x6C
#define ADIE_CODEC_UNK_D56                          0x6D
#define ADIE_CODEC_UNK_D57                          0x6E
#define ADIE_CODEC_UNK_D58                          0x6F
#define ADIE_CODEC_UNK_D59                          0x70
#define ADIE_CODEC_UNK_D60                          0x71
#define ADIE_CODEC_UNK_D61                          0x72
#define ADIE_CODEC_UNK_D62                          0x73
#define ADIE_CODEC_UNK_D63                          0x74
#define ADIE_CODEC_UNK_D64                          0x75
#define ADIE_CODEC_UNK_D65                          0x76
#define ADIE_CODEC_UNK_D66                          0x77
#define ADIE_CODEC_UNK_D67                          0x78
#define ADIE_CODEC_UNK_D68                          0x79
#define ADIE_CODEC_UNK_D69                          0x7A
#define ADIE_CODEC_UNK_D70                          0x7B
#define ADIE_CODEC_UNK_D71                          0x7C
#define ADIE_CODEC_UNK_D72                          0x7D
#define ADIE_CODEC_UNK_D73                          0x7E
#define ADIE_CODEC_UNK_D74                          0x7F

extern const DebugRegs qcom_adie_debug_regs;
