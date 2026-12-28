#pragma once

#include "qemu/debug-regs.h"
#include "hw/ifx16/mod-regs.h"

// SCU [MOD_NUM=0061, MOD_REV=01, MOD_32BIT=00]
// System control unit: reset, protection, external interrupts, clocks and identification
#define SCU_IO_SIZE                     0x00001000
/* Module identification */
#define SCU_ID                          0x0E

/* Redesign tracing */
#define SCU_IDRT                        0x70

/* Identification of the emulator, no register on the chip */
#define SCU_EMU_ID                      0x74
#define SCU_EMU_ID_VALUE                (0xFFFF << 0)
#define SCU_EMU_ID_VALUE_SHIFT          0
#define SCU_EMU_ID_VALUE_QEMU           0x5145

/* Identification of the memory 2 */
#define SCU_IDMEM2                      0x76
#define SCU_IDMEM2_SIZE                 (0xFFF << 0)     // Size
#define SCU_IDMEM2_SIZE_SHIFT           0
#define SCU_IDMEM2_TYPE                 (0xF << 12)      // Type
#define SCU_IDMEM2_TYPE_SHIFT           12
#define SCU_IDMEM2_TYPE_ROMLESS         0x0
#define SCU_IDMEM2_TYPE_MASK_ROM        0x1000
#define SCU_IDMEM2_TYPE_EPROM           0x2000
#define SCU_IDMEM2_TYPE_FLASH           0x3000
#define SCU_IDMEM2_TYPE_OTP             0x4000

/* Identification of the programming voltages */
#define SCU_IDPROG                      0x78

/* Identification of the memory 1 */
#define SCU_IDMEM                       0x7A
#define SCU_IDMEM_SIZE                  (0xFFF << 0)     // Size
#define SCU_IDMEM_SIZE_SHIFT            0
#define SCU_IDMEM_TYPE                  (0xF << 12)      // Type
#define SCU_IDMEM_TYPE_SHIFT            12
#define SCU_IDMEM_TYPE_ROMLESS          0x0
#define SCU_IDMEM_TYPE_MASK_ROM         0x1000
#define SCU_IDMEM_TYPE_EPROM            0x2000
#define SCU_IDMEM_TYPE_FLASH            0x3000
#define SCU_IDMEM_TYPE_OTP              0x4000

/* Identification of the device */
#define SCU_IDCHIP                      0x7C
#define SCU_IDCHIP_REVISION             (0xFF << 0)      // Device revision
#define SCU_IDCHIP_REVISION_SHIFT       0
#define SCU_IDCHIP_CHIPID               (0xFF << 8)      // Device number
#define SCU_IDCHIP_CHIPID_SHIFT         8

/* Identification of the manufacturer */
#define SCU_IDMANUF                     0x7E
#define SCU_IDMANUF_DEPT                (0xF << 0)       // Department
#define SCU_IDMANUF_DEPT_SHIFT          0
#define SCU_IDMANUF_MANUF               (0xFFF << 4)     // Manufacturer
#define SCU_IDMANUF_MANUF_SHIFT         4

/* Security level command */
#define SCU_SCUSLC                      0xC0
#define SCU_SCUSLC_COMMAND              (0xFFFF << 0)    // Command
#define SCU_SCUSLC_COMMAND_SHIFT        0

/* Security level status */
#define SCU_SCUSLS                      0xC2
#define SCU_SCUSLS_PASSWORD             (0xFF << 0)      // Current password
#define SCU_SCUSLS_PASSWORD_SHIFT       0
#define SCU_SCUSLS_SL                   (0x3 << 11)      // Security level
#define SCU_SCUSLS_SL_SHIFT             11
#define SCU_SCUSLS_SL_UNPROTECTED       0x0
#define SCU_SCUSLS_SL_LOW_PROTECTED     0x800
#define SCU_SCUSLS_SL_WRITE_PROTECTED   0x1800
#define SCU_SCUSLS_STATE                (0x7 << 13)      // State of the command sequence
#define SCU_SCUSLS_STATE_SHIFT          13
#define SCU_SCUSLS_STATE_WAIT_COMMAND0  0x0
#define SCU_SCUSLS_STATE_WAIT_COMMAND1  0x2000
#define SCU_SCUSLS_STATE_WAIT_COMMAND2  0x4000
#define SCU_SCUSLS_STATE_WAIT_COMMAND3  0x6000
#define SCU_SCUSLS_STATE_UNLOCKED       0x8000

/* Port P0 latched at reset, high byte */
#define SCU_RP0H                        0x108
#define SCU_RP0H_WRC                    (1 << 0)         // Write configuration
#define SCU_RP0H_WRC_SHIFT              0
#define SCU_RP0H_CSSEL                  (0x3 << 1)       // Number of the chip selects
#define SCU_RP0H_CSSEL_SHIFT            1
#define SCU_RP0H_SALSEL                 (0x3 << 3)       // Number of the segment address lines
#define SCU_RP0H_SALSEL_SHIFT           3

/* Port P0 latched at reset, low byte */
#define SCU_RP0L                        0x10A
#define SCU_RP0L_BUSTYP                 (0x3 << 6)       // Bus type
#define SCU_RP0L_BUSTYP_SHIFT           6

/* External interrupt edges */
#define SCU_EXICON                      0x1C0
#define SCU_EXICON_EXI0ES               (0x3 << 0)       // Edge of the interrupt 0
#define SCU_EXICON_EXI0ES_SHIFT         0
#define SCU_EXICON_EXI0ES_DISABLED      0x0
#define SCU_EXICON_EXI0ES_RISING_EDGE   0x1
#define SCU_EXICON_EXI1ES               (0x3 << 2)       // Edge of the interrupt 1
#define SCU_EXICON_EXI1ES_SHIFT         2
#define SCU_EXICON_EXI1ES_DISABLED      0x0
#define SCU_EXICON_EXI1ES_RISING_EDGE   0x4
#define SCU_EXICON_EXI2ES               (0x3 << 4)       // Edge of the interrupt 2
#define SCU_EXICON_EXI2ES_SHIFT         4
#define SCU_EXICON_EXI2ES_DISABLED      0x0
#define SCU_EXICON_EXI2ES_RISING_EDGE   0x10
#define SCU_EXICON_EXI3ES               (0x3 << 6)       // Edge of the interrupt 3
#define SCU_EXICON_EXI3ES_SHIFT         6
#define SCU_EXICON_EXI3ES_DISABLED      0x0
#define SCU_EXICON_EXI3ES_RISING_EDGE   0x40
#define SCU_EXICON_EXI4ES               (0x3 << 8)       // Edge of the interrupt 4
#define SCU_EXICON_EXI4ES_SHIFT         8
#define SCU_EXICON_EXI4ES_DISABLED      0x0
#define SCU_EXICON_EXI4ES_RISING_EDGE   0x100
#define SCU_EXICON_EXI4ES_FALLING_EDGE  0x200
#define SCU_EXICON_EXI4ES_BOTH_EDGES    0x300
#define SCU_EXICON_EXI5ES               (0x3 << 10)      // Edge of the interrupt 5
#define SCU_EXICON_EXI5ES_SHIFT         10
#define SCU_EXICON_EXI5ES_DISABLED      0x0
#define SCU_EXICON_EXI5ES_RISING_EDGE   0x400
#define SCU_EXICON_EXI5ES_FALLING_EDGE  0x800
#define SCU_EXICON_EXI5ES_BOTH_EDGES    0xC00
#define SCU_EXICON_EXI6ES               (0x3 << 12)      // Edge of the interrupt 6
#define SCU_EXICON_EXI6ES_SHIFT         12
#define SCU_EXICON_EXI6ES_DISABLED      0x0
#define SCU_EXICON_EXI6ES_RISING_EDGE   0x1000
#define SCU_EXICON_EXI6ES_FALLING_EDGE  0x2000
#define SCU_EXICON_EXI6ES_BOTH_EDGES    0x3000
#define SCU_EXICON_EXI7ES               (0x3 << 14)      // Edge of the interrupt 7
#define SCU_EXICON_EXI7ES_SHIFT         14
#define SCU_EXICON_EXI7ES_DISABLED      0x0
#define SCU_EXICON_EXI7ES_RISING_EDGE   0x4000
#define SCU_EXICON_EXI7ES_FALLING_EDGE  0x8000
#define SCU_EXICON_EXI7ES_BOTH_EDGES    0xC000

/* System control 2 */
#define SCU_SYSCON2                     0x1D0

/* System control 3 */
#define SCU_SYSCON3                     0x1D4

/* External interrupt sources */
#define SCU_EXISEL                      0x1DA
#define SCU_EXISEL_EXI0SS               (0x3 << 0)       // Source of the interrupt 0, B is the receiver of ASC0
#define SCU_EXISEL_EXI0SS_SHIFT         0
#define SCU_EXISEL_EXI0SS_A             0x0
#define SCU_EXISEL_EXI0SS_B             0x1
#define SCU_EXISEL_EXI0SS_A_OR_B        0x2
#define SCU_EXISEL_EXI0SS_A_AND_B       0x3
#define SCU_EXISEL_EXI1SS               (0x3 << 2)       // Source of the interrupt 1, B is the SIM presence
#define SCU_EXISEL_EXI1SS_SHIFT         2
#define SCU_EXISEL_EXI1SS_A             0x0
#define SCU_EXISEL_EXI1SS_B             0x4
#define SCU_EXISEL_EXI1SS_A_OR_B        0x8
#define SCU_EXISEL_EXI1SS_A_AND_B       0xC
#define SCU_EXISEL_EXI2SS               (0x3 << 4)       // Source of the interrupt 2, B is the keypad interrupt
#define SCU_EXISEL_EXI2SS_SHIFT         4
#define SCU_EXISEL_EXI2SS_A             0x0
#define SCU_EXISEL_EXI2SS_B             0x10
#define SCU_EXISEL_EXI2SS_A_OR_B        0x20
#define SCU_EXISEL_EXI2SS_A_AND_B       0x30
#define SCU_EXISEL_EXI3SS               (0x3 << 6)       // Source of the interrupt 3, B is the RTC interrupt
#define SCU_EXISEL_EXI3SS_SHIFT         6
#define SCU_EXISEL_EXI3SS_A             0x0
#define SCU_EXISEL_EXI3SS_B             0x40
#define SCU_EXISEL_EXI3SS_A_OR_B        0x80
#define SCU_EXISEL_EXI3SS_A_AND_B       0xC0
#define SCU_EXISEL_EXI4SS               (0x3 << 8)       // Source of the interrupt 4, B is the pin EX4BIN
#define SCU_EXISEL_EXI4SS_SHIFT         8
#define SCU_EXISEL_EXI4SS_A             0x0
#define SCU_EXISEL_EXI4SS_B             0x100
#define SCU_EXISEL_EXI4SS_A_OR_B        0x200
#define SCU_EXISEL_EXI4SS_A_AND_B       0x300
#define SCU_EXISEL_EXI5SS               (0x3 << 10)      // Source of the interrupt 5, B is the pin EX5BIN
#define SCU_EXISEL_EXI5SS_SHIFT         10
#define SCU_EXISEL_EXI5SS_A             0x0
#define SCU_EXISEL_EXI5SS_B             0x400
#define SCU_EXISEL_EXI5SS_A_OR_B        0x800
#define SCU_EXISEL_EXI5SS_A_AND_B       0xC00
#define SCU_EXISEL_EXI6SS               (0x3 << 12)      // Source of the interrupt 6, B is the INT_GP2 of the TPU
#define SCU_EXISEL_EXI6SS_SHIFT         12
#define SCU_EXISEL_EXI6SS_A             0x0
#define SCU_EXISEL_EXI6SS_B             0x1000
#define SCU_EXISEL_EXI6SS_A_OR_B        0x2000
#define SCU_EXISEL_EXI6SS_A_AND_B       0x3000
#define SCU_EXISEL_EXI7SS               (0x3 << 14)      // Source of the interrupt 7, B is the T3 interrupt of the GPT
#define SCU_EXISEL_EXI7SS_SHIFT         14
#define SCU_EXISEL_EXI7SS_A             0x0
#define SCU_EXISEL_EXI7SS_B             0x4000
#define SCU_EXISEL_EXI7SS_A_OR_B        0x8000
#define SCU_EXISEL_EXI7SS_A_AND_B       0xC000

/* System control 1 */
#define SCU_SYSCON1                     0x1DC
#define SCU_SYSCON1_SLEEPCON            (0x3 << 0)       // Mode of the IDLE instruction
#define SCU_SYSCON1_SLEEPCON_SHIFT      0
#define SCU_SYSCON1_SLEEPCON_IDLE       0x0
#define SCU_SYSCON1_SLEEPCON_SLEEP      0x1
#define SCU_SYSCON1_ALEDIS              (1 << 3)         // ALE output disable
#define SCU_SYSCON1_ALEDIS_SHIFT        3
#define SCU_SYSCON1_PDCLKDIV            (0x7 << 8)       // Clock divider of the PD-Bus and CLKOUT
#define SCU_SYSCON1_PDCLKDIV_SHIFT      8
#define SCU_SYSCON1_PDCLKDIV_DIV1       0x0
#define SCU_SYSCON1_PDCLKDIV_DIV2       0x100
#define SCU_SYSCON1_PDCLKDIV_DIV4       0x200
#define SCU_SYSCON1_PDCLKDIV_DIV8       0x300
#define SCU_SYSCON1_PDCLKDIV_DIV16      0x400

/* Reset control */
#define SCU_RSTCON                      0x1E0
#define SCU_RSTCON_RSTLEN               (0x3 << 0)       // Length of the reset sequence
#define SCU_RSTCON_RSTLEN_SHIFT         0
#define SCU_RSTCON_RSTLEN_TCL1024       0x0
#define SCU_RSTCON_RSTLEN_TCL2048       0x1
#define SCU_RSTCON_RSTLEN_TCL4096       0x2

/* Frequency output control */
#define SCU_FOCON                       0xFAA
#define SCU_FOCON_FOCNT                 (0x3F << 0)      // Counter
#define SCU_FOCON_FOCNT_SHIFT           0
#define SCU_FOCON_FOTL                  (1 << 6)         // Toggle latch
#define SCU_FOCON_FOTL_SHIFT            6
#define SCU_FOCON_FORV                  (0x3F << 8)      // Reload value
#define SCU_FOCON_FORV_SHIFT            8
#define SCU_FOCON_FOSS                  (1 << 14)        // Output signal
#define SCU_FOCON_FOSS_SHIFT            14
#define SCU_FOCON_FOSS_TOGGLE_LATCH     0x0
#define SCU_FOCON_FOSS_COUNTER          0x4000
#define SCU_FOCON_FOEN                  (1 << 15)        // Output enable
#define SCU_FOCON_FOEN_SHIFT            15

extern const DebugRegs c166_scu_debug_regs;
