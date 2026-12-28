#pragma once

#include "qemu/debug-regs.h"

// ADIE
// Analog registers behind the SBI: audio codec and housekeeping ADC
#define ADIE_IO_SIZE                                0x00000083
#define ADIE_CODEC_A0                               0x00
#define ADIE_CODEC_A1                               0x01
#define ADIE_CODEC_A2                               0x02
#define ADIE_CODEC_A3                               0x03
#define ADIE_CODEC_A4                               0x04
#define ADIE_CODEC_A5                               0x05
#define ADIE_CODEC_A6                               0x06
#define ADIE_CODEC_A7                               0x07
#define ADIE_CODEC_A8                               0x08
#define ADIE_CODEC_A9                               0x09
#define ADIE_CODEC_A10                              0x0A
#define ADIE_CODEC_A11                              0x0B
#define ADIE_CODEC_A12                              0x0C
#define ADIE_CODEC_A13                              0x0D
#define ADIE_CODEC_A14                              0x0E
#define ADIE_CODEC_A15                              0x0F
#define ADIE_CODEC_A16                              0x10
#define ADIE_CODEC_A17                              0x11
#define ADIE_CODEC_A18                              0x12
#define ADIE_CODEC_A19                              0x13
#define ADIE_CODEC_A20                              0x14
#define ADIE_CODEC_A21                              0x15
#define ADIE_CODEC_A22                              0x16
#define ADIE_CODEC_A23                              0x17
#define ADIE_CODEC_A24                              0x18
#define ADIE_CODEC_A25                              0x19
#define ADIE_CODEC_A26                              0x1A
#define ADIE_CODEC_A27                              0x1B
#define ADIE_CODEC_A28                              0x1C
#define ADIE_CODEC_A29                              0x1D
#define ADIE_CODEC_A30                              0x1E
#define ADIE_CODEC_A31                              0x1F
#define ADIE_CODEC_A32                              0x20
#define ADIE_CODEC_A33                              0x21
#define ADIE_CODEC_A34                              0x22
#define ADIE_CODEC_A35                              0x23
#define ADIE_CODEC_A36                              0x24
#define ADIE_CODEC_A37                              0x25
#define ADIE_CODEC_A38                              0x26
#define ADIE_CODEC_A39                              0x27
#define ADIE_CODEC_A40                              0x28
#define ADIE_CODEC_A41                              0x29
#define ADIE_CODEC_A42                              0x2A
#define ADIE_CODEC_A43                              0x2B
#define ADIE_CODEC_A44                              0x2C
#define ADIE_CODEC_A45                              0x2D
#define ADIE_CODEC_A46                              0x2E
#define ADIE_CODEC_A47                              0x2F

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

#define ADIE_CODEC_B0                               0x35
#define ADIE_CODEC_B1                               0x36
#define ADIE_CODEC_B2                               0x37
#define ADIE_CODEC_B3                               0x38
#define ADIE_CODEC_B4                               0x39
#define ADIE_CODEC_B5                               0x3A
#define ADIE_CODEC_B6                               0x3B
#define ADIE_CODEC_B7                               0x3C
#define ADIE_CODEC_B8                               0x3D
#define ADIE_CODEC_B9                               0x3E
#define ADIE_CODEC_B10                              0x3F
#define ADIE_CODEC_B11                              0x40
#define ADIE_CODEC_B12                              0x41
#define ADIE_CODEC_B13                              0x42
#define ADIE_CODEC_B14                              0x43
#define ADIE_CODEC_B15                              0x44
#define ADIE_CODEC_B16                              0x45
#define ADIE_CODEC_B17                              0x46
#define ADIE_CODEC_B18                              0x47
#define ADIE_CODEC_B19                              0x48
#define ADIE_CODEC_B20                              0x49
#define ADIE_CODEC_B21                              0x4A
#define ADIE_CODEC_B22                              0x4B
#define ADIE_CODEC_B23                              0x4C
#define ADIE_CODEC_B24                              0x4D
#define ADIE_CODEC_B25                              0x4E
#define ADIE_CODEC_B26                              0x4F
#define ADIE_CODEC_B27                              0x50
#define ADIE_CODEC_B28                              0x51
#define ADIE_CODEC_B29                              0x52
#define ADIE_CODEC_B30                              0x53
#define ADIE_CODEC_B31                              0x54
#define ADIE_CODEC_B32                              0x55
#define ADIE_CODEC_B33                              0x56
#define ADIE_CODEC_B34                              0x57
#define ADIE_CODEC_B35                              0x58
#define ADIE_CODEC_B36                              0x59
#define ADIE_CODEC_B37                              0x5A
#define ADIE_CODEC_B38                              0x5B
#define ADIE_CODEC_B39                              0x5C
#define ADIE_CODEC_B40                              0x5D
#define ADIE_CODEC_B41                              0x5E
#define ADIE_CODEC_B42                              0x5F
#define ADIE_CODEC_B43                              0x60
#define ADIE_CODEC_B44                              0x61
#define ADIE_CODEC_B45                              0x62
#define ADIE_CODEC_B46                              0x63
#define ADIE_CODEC_B47                              0x64
#define ADIE_CODEC_B48                              0x65
#define ADIE_CODEC_B49                              0x66
#define ADIE_CODEC_B50                              0x67
#define ADIE_CODEC_B51                              0x68
#define ADIE_CODEC_B52                              0x69
#define ADIE_CODEC_B53                              0x6A
#define ADIE_CODEC_B54                              0x6B
#define ADIE_CODEC_B55                              0x6C
#define ADIE_CODEC_B56                              0x6D
#define ADIE_CODEC_B57                              0x6E
#define ADIE_CODEC_B58                              0x6F
#define ADIE_CODEC_B59                              0x70
#define ADIE_CODEC_B60                              0x71
#define ADIE_CODEC_B61                              0x72
#define ADIE_CODEC_B62                              0x73
#define ADIE_CODEC_B63                              0x74
#define ADIE_CODEC_B64                              0x75
#define ADIE_CODEC_B65                              0x76
#define ADIE_CODEC_B66                              0x77
#define ADIE_CODEC_B67                              0x78
#define ADIE_CODEC_B68                              0x79
#define ADIE_CODEC_B69                              0x7A
#define ADIE_CODEC_B70                              0x7B
#define ADIE_CODEC_B71                              0x7C
#define ADIE_CODEC_B72                              0x7D
#define ADIE_CODEC_B73                              0x7E
#define ADIE_CODEC_B74                              0x7F

extern const DebugRegs qcom_adie_debug_regs;
