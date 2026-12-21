#pragma once

#include "qemu/debug-regs.h"
#include "hw/ifx/mod-regs.h"

// TPU [MOD_NUM=F021, MOD_REV=00, MOD_32BIT=C0]
// TPU [MOD_NUM=F021, MOD_REV=12, MOD_32BIT=C0]
// Time Processing Unit
#define TPU_IO_SIZE                                 0x00100000
#define TPU_RAM_BASE                                0x1000
#define TPU_RAM0                                    TPU_RAM_BASE
#define TPU_RAM(n)                                  (TPU_RAM_BASE + ((n) * 0x4))

/* Clock Control Register */
#define TPU_CLC                                     0x00

/* Module Identifier Register */
#define TPU_ID                                      0x08

/* RF Control Register 1 */
#define TPU_RFCON1                                  0x10
#define TPU_RFCON1_STBSEL                           (0xF << 0)                       // Strobe Select. For each bit STBSEL[i]
#define TPU_RFCON1_STBSEL_SHIFT                     0
#define TPU_RFCON1_STBSEL_ACTIVE_LOW                0x0
#define TPU_RFCON1_STBSEL_ACTIVE_HIGH               0x1
#define TPU_RFCON1_RFISSCP                          (1 << 8)                         // SSC Clock Polarity of RF Interface
#define TPU_RFCON1_RFISSCP_SHIFT                    8
#define TPU_RFCON1_RFISSCP_IDLE_LOW_LEADING_RISE    0x0
#define TPU_RFCON1_RFISSCP_IDLE_HIGH_LEADING_FALL   0x100
#define TPU_RFCON1_RAMTYPE                          (1 << 9)                         // RF Control Unit RAM Partitioning Type
#define TPU_RFCON1_RAMTYPE_SHIFT                    9
#define TPU_RFCON1_RAMTYPE_1                        0x0
#define TPU_RFCON1_RAMTYPE_2                        0x200

/* RF Control Register 2 */
#define TPU_RFCON2                                  0x14
#define TPU_RFCON2_SSCBM                            (0xF << 0)                       // RF SSC Unit Telegram Length Control (telegram length = SSCBM + 1 bits)
#define TPU_RFCON2_SSCBM_SHIFT                      0
#define TPU_RFCON2_SSCBM_2                          0x1
#define TPU_RFCON2_SSCBM_3                          0x2
#define TPU_RFCON2_SSCBM_4                          0x3
#define TPU_RFCON2_SSCBM_5                          0x4
#define TPU_RFCON2_SSCBM_6                          0x5
#define TPU_RFCON2_SSCBM_7                          0x6
#define TPU_RFCON2_SSCBM_8                          0x7
#define TPU_RFCON2_SSCBM_9                          0x8
#define TPU_RFCON2_SSCBM_10                         0x9
#define TPU_RFCON2_SSCBM_11                         0xA
#define TPU_RFCON2_SSCBM_12                         0xB
#define TPU_RFCON2_SSCBM_13                         0xC
#define TPU_RFCON2_SSCBM_14                         0xD
#define TPU_RFCON2_SSCBM_15                         0xE
#define TPU_RFCON2_SSCBM_16                         0xF
#define TPU_RFCON2_SSCHB                            (1 << 4)                         // RF SSC Unit Heading Control
#define TPU_RFCON2_SSCHB_SHIFT                      4
#define TPU_RFCON2_SSCHB_LSB                        0x0
#define TPU_RFCON2_SSCHB_MSB                        0x10
#define TPU_RFCON2_SSCPB                            (1 << 5)                         // RF SSC Unit Clock Phase Control
#define TPU_RFCON2_SSCPB_SHIFT                      5
#define TPU_RFCON2_SSCPB_LEADING_EDGE               0x0
#define TPU_RFCON2_SSCPB_TRAILING_EDGE              0x20
#define TPU_RFCON2_SSCSB                            (0x7 << 8)                       // RF SSC Unit Strobe Select (select active RFSTR[i] during transmission)
#define TPU_RFCON2_SSCSB_SHIFT                      8
#define TPU_RFCON2_SSCSB_RFSTR0                     0x0
#define TPU_RFCON2_SSCSB_RFSTR1                     0x100
#define TPU_RFCON2_SSCSB_RFSTR2                     0x200
#define TPU_RFCON2_SSCSB_RFSTR3                     0x300
#define TPU_RFCON2_SSCFB                            (1 << 13)                        // RF SSC Unit Clock Frequency
#define TPU_RFCON2_SSCFB_SHIFT                      13
#define TPU_RFCON2_SSCFB_6_50MHZ                    0x0
#define TPU_RFCON2_SSCFB_3_25MHZ                    0x2000
#define TPU_RFCON2_SSCEN                            (1 << 15)                        // RF SSC Unit Enable
#define TPU_RFCON2_SSCEN_SHIFT                      15

/* RF SSC Trasmit Buffer */
#define TPU_RFSSCTB                                 0x18
#define TPU_RFSSCTB_VALUE                           (0xFFFF << 0)
#define TPU_RFSSCTB_VALUE_SHIFT                     0

/* RTDMA Counter Correction Register */
#define TPU_CORRECTION                              0x1C
#define TPU_CORRECTION_VALUE                        (0x7FFF << 0)
#define TPU_CORRECTION_VALUE_SHIFT                  0
#define TPU_CORRECTION_CTRL                         (1 << 15)
#define TPU_CORRECTION_CTRL_SHIFT                   15

/* RTDMA Counter Overflow Register */
#define TPU_OVERFLOW                                0x20
#define TPU_OVERFLOW_VALUE                          (0x7FFF << 0)
#define TPU_OVERFLOW_VALUE_SHIFT                    0

/* RTDMA Timer Interrupt Register */
#define TPU_INT0                                    0x24
#define TPU_INT1                                    0x28
#define TPU_INT_VALUE                               (0x7FFF << 0)
#define TPU_INT_VALUE_SHIFT                         0

/* RTDMA Counter Offset Register */
#define TPU_OFFSET                                  0x2C
#define TPU_OFFSET_VALUE                            (0x7FFF << 0)
#define TPU_OFFSET_VALUE_SHIFT                      0
#define TPU_OFFSET_CTRL                             (1 << 15)
#define TPU_OFFSET_CTRL_SHIFT                       15

/* RTDMA Frame Skip Register */
#define TPU_SKIP                                    0x30
#define TPU_SKIP_SKIPN                              (1 << 0)                         // Skip next CTDMA counter reset
#define TPU_SKIP_SKIPN_SHIFT                        0
#define TPU_SKIP_SKIPC                              (1 << 1)                         // Skip current CTDMA counter reset
#define TPU_SKIP_SKIPC_SHIFT                        1

/* Counter Latch Register */
#define TPU_COUNTER                                 0x34
#define TPU_COUNTER_VALUE                           (0x7FFF << 0)
#define TPU_COUNTER_VALUE_SHIFT                     0

/* Current Timer Event Address Pointer */
#define TPU_CEAP                                    0x38
#define TPU_CEAP_VALUE                              (0x1FF << 0)
#define TPU_CEAP_VALUE_SHIFT                        0

/* Timer Event Top Address Pointer */
#define TPU_EAPT                                    0x3C
#define TPU_EAPT_VALUE                              (0x1FF << 0)
#define TPU_EAPT_VALUE_SHIFT                        0

/* Timer Event Bottom Address Pointer */
#define TPU_EAPB                                    0x40
#define TPU_EAPB_VALUE                              (0x1FF << 0)
#define TPU_EAPB_VALUE_SHIFT                        0

/* Time Group Enable Register */
#define TPU_TGER                                    0x44

/* Timer Parameter Register */
#define TPU_PARAM                                   0x5C
#define TPU_PARAM_TINI                              (1 << 0)                         // Timer Init
#define TPU_PARAM_TINI_SHIFT                        0
#define TPU_PARAM_FDIS                              (1 << 1)                         // Fade Out Unit Disable
#define TPU_PARAM_FDIS_SHIFT                        1

/* Timer Fade Out Regiser */
#define TPU_FADE                                    0x60

/* GSM System Interface Clock Control Register 1 */
#define TPU_GSMCLK1                                 0x68
#define TPU_GSMCLK1_K                               (0x3FFFFFFF << 0)                // Numerator of the fractional divider
#define TPU_GSMCLK1_K_SHIFT                         0

/* GSM System Interface Clock Control Register 1 */
#define TPU_GSMCLK2                                 0x6C
#define TPU_GSMCLK2_L                               (0x3FFFFFFF << 0)                // Denominator of the fractional divider
#define TPU_GSMCLK2_L_SHIFT                         0

/* GSM System Interface Clock Control Register 1 */
#define TPU_GSMCLK3                                 0x70
#define TPU_GSMCLK3_LOAD                            (1 << 0)                         // Load K and L value
#define TPU_GSMCLK3_LOAD_SHIFT                      0
#define TPU_GSMCLK3_INIT                            (1 << 1)                         // Init K and L value
#define TPU_GSMCLK3_INIT_SHIFT                      1

#define TPU_UNK                                     0xD8

/* Service Routing Control Register */
#define TPU_RFSSC_SRC                               0xE0

/* Service Routing Control Register */
#define TPU_GP_SRC0                                 0xE4
#define TPU_GP_SRC1                                 0xE8
#define TPU_GP_SRC2                                 0xEC
#define TPU_GP_SRC3                                 0xF0
#define TPU_GP_SRC4                                 0xF4

/* Service Routing Control Register */
#define TPU_SRC0                                    0xF8
#define TPU_SRC1                                    0xFC

extern const DebugRegs ifx_tpu_debug_regs;
