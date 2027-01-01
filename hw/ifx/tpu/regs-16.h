#pragma once

#include "qemu/debug-regs.h"
#include "hw/ifx/mod16-regs.h"

// TPU [MOD_NUM=00AF, MOD_REV=01, MOD_32BIT=00]
// TPU [MOD_NUM=0021, MOD_REV=02, MOD_32BIT=00]
// TPU [MOD_NUM=0021, MOD_REV=03, MOD_32BIT=00]
// Time processing unit: GSM timer and RF control
#define TPU_IO_SIZE                     0x00000800
#define TPU_RFRAM_BASE                  0x80
#define TPU_RFRAM0                      TPU_RFRAM_BASE
#define TPU_RFRAM(n)                    (TPU_RFRAM_BASE + ((n) * 0x2))

#define TPU_RAM_BASE                    0x400
#define TPU_RAM0                        TPU_RAM_BASE
#define TPU_RAM(n)                      (TPU_RAM_BASE + ((n) * 0x2))

/* Module identification */
#define TPU_ID                          0x08

/* RF control 1 */
#define TPU_RFCON1                      0x10
#define TPU_RFCON1_STBSEL               (0xF << 0)                       // Active level of the strobes RFSTR0-3, 1 = high
#define TPU_RFCON1_STBSEL_SHIFT         0
#define TPU_RFCON1_RFISSCP              (1 << 8)                         // Clock polarity of the RF interface
#define TPU_RFCON1_RFISSCP_SHIFT        8
#define TPU_RFCON1_RFISSCP_IDLE_LOW     0x0
#define TPU_RFCON1_RFISSCP_IDLE_HIGH    0x100
#define TPU_RFCON1_RAMTYPE              (1 << 9)                         // Partitioning of the RF RAM
#define TPU_RFCON1_RAMTYPE_SHIFT        9
#define TPU_RFCON1_RAMTYPE_1            0x0
#define TPU_RFCON1_RAMTYPE_2            0x200

/* RF control 2 */
#define TPU_RFCON2                      0x14
#define TPU_RFCON2_SSCBM                (0xF << 0)                       // Telegram length minus 1
#define TPU_RFCON2_SSCBM_SHIFT          0
#define TPU_RFCON2_SSCHB                (1 << 4)                         // Heading bit
#define TPU_RFCON2_SSCHB_SHIFT          4
#define TPU_RFCON2_SSCHB_LSB            0x0
#define TPU_RFCON2_SSCHB_MSB            0x10
#define TPU_RFCON2_SSCPB                (1 << 5)                         // Clock phase
#define TPU_RFCON2_SSCPB_SHIFT          5
#define TPU_RFCON2_SSCSB                (0x7 << 8)                       // Strobe
#define TPU_RFCON2_SSCSB_SHIFT          8
#define TPU_RFCON2_SSCSB_RFSTR0         0x0
#define TPU_RFCON2_SSCSB_RFSTR1         0x100
#define TPU_RFCON2_SSCSB_RFSTR2         0x200
#define TPU_RFCON2_SSCSB_RFSTR3         0x300
#define TPU_RFCON2_SSCFB                (1 << 13)                        // Clock frequency
#define TPU_RFCON2_SSCFB_SHIFT          13
#define TPU_RFCON2_SSCFB_6_50MHZ        0x0
#define TPU_RFCON2_SSCFB_3_25MHZ        0x2000
#define TPU_RFCON2_SSCEN                (1 << 15)                        // RF SSC enable
#define TPU_RFCON2_SSCEN_SHIFT          15

/* RF SSC transmit buffer */
#define TPU_RFSSCTB                     0x18

/* Timer correction */
#define TPU_TCOR                        0x1C
#define TPU_TCOR_TCOR                   (0x7FFF << 0)                    // Correction value
#define TPU_TCOR_TCOR_SHIFT             0
#define TPU_TCOR_CTRL                   (1 << 15)                        // Correction control
#define TPU_TCOR_CTRL_SHIFT             15

/* Timer overflow value */
#define TPU_TOVF                        0x20
#define TPU_TOVF_TOVF                   (0x7FFF << 0)                    // Overflow value
#define TPU_TOVF_TOVF_SHIFT             0

/* Timer interrupt 1 */
#define TPU_TINT1                       0x24
#define TPU_TINT1_TINT                  (0x7FFF << 0)                    // Counter value of the interrupt
#define TPU_TINT1_TINT_SHIFT            0

/* Timer interrupt 2 */
#define TPU_TINT2                       0x28
#define TPU_TINT2_TINT                  (0x7FFF << 0)                    // Counter value of the interrupt
#define TPU_TINT2_TINT_SHIFT            0

/* Timer offset */
#define TPU_TOFFSET                     0x2C
#define TPU_TOFFSET_TCOFF               (0x7FFF << 0)                    // Offset value
#define TPU_TOFFSET_TCOFF_SHIFT         0
#define TPU_TOFFSET_CTRL                (1 << 15)                        // Take the offset over after the next counter overflow instead of at once
#define TPU_TOFFSET_CTRL_SHIFT          15

/* Frame skip */
#define TPU_TFSKIP                      0x30
#define TPU_TFSKIP_SKIPN                (1 << 0)                         // Skip the next counter reset
#define TPU_TFSKIP_SKIPN_SHIFT          0
#define TPU_TFSKIP_SKIPC                (1 << 1)                         // Skip the current counter reset
#define TPU_TFSKIP_SKIPC_SHIFT          1

/* Counter latch */
#define TPU_TCLT                        0x34
#define TPU_TCLT_TCLT                   (0x7FFF << 0)                    // Counter value
#define TPU_TCLT_TCLT_SHIFT             0

/* Current timing event address */
#define TPU_TCEAP                       0x38
#define TPU_TCEAP_TCEAP                 (0x1FF << 0)                     // Address in the timer RAM
#define TPU_TCEAP_TCEAP_SHIFT           0

/* Top address of the timing events */
#define TPU_TEAPT                       0x3C
#define TPU_TEAPT_TEAPT                 (0x1FF << 0)                     // Address in the timer RAM
#define TPU_TEAPT_TEAPT_SHIFT           0

/* Bottom address of the timing events */
#define TPU_TEAPB                       0x40
#define TPU_TEAPB_TEAPB                 (0x1FF << 0)                     // Address in the timer RAM
#define TPU_TEAPB_TEAPB_SHIFT           0

/* Time group enable, bottom part */
#define TPU_TGERB                       0x44

/* Time group enable, top part */
#define TPU_TGERT                       0x46

/* Timer parameters */
#define TPU_TPARA                       0x48
#define TPU_TPARA_TINI                  (1 << 0)                         // Timer initialization
#define TPU_TPARA_TINI_SHIFT            0
#define TPU_TPARA_FDIS                  (1 << 1)                         // Fade-out unit disable
#define TPU_TPARA_FDIS_SHIFT            1

/* Fade-out 1 */
#define TPU_TFADE1                      0x4C

/* Fade-out 2 */
#define TPU_TFADE2                      0x4E
#define TPU_TFADE2_TFADE                (0xFF << 0)                      // Fade-out value
#define TPU_TFADE2_TFADE_SHIFT          0

/* GSM clock divider numerator, low part */
#define TPU_GSMCLK1B                    0x54

/* GSM clock divider numerator, high part */
#define TPU_GSMCLK1T                    0x56
#define TPU_GSMCLK1T_K                  (0x3FFF << 0)                    // Bits 16-29
#define TPU_GSMCLK1T_K_SHIFT            0

/* GSM clock divider denominator, low part */
#define TPU_GSMCLK2B                    0x58

/* GSM clock divider denominator, high part */
#define TPU_GSMCLK2T                    0x5A
#define TPU_GSMCLK2T_L                  (0x3FFF << 0)                    // Bits 16-29
#define TPU_GSMCLK2T_L_SHIFT            0

/* GSM clock divider control */
#define TPU_GSMCLK3                     0x5C
#define TPU_GSMCLK3_LOAD                (1 << 0)                         // Load K and L
#define TPU_GSMCLK3_LOAD_SHIFT          0
#define TPU_GSMCLK3_INIT                (1 << 1)                         // Initialize K and L
#define TPU_GSMCLK3_INIT_SHIFT          1

extern const DebugRegs ifx_tpu_16_debug_regs;
