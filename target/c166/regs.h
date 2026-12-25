#pragma once

#include "qemu/debug-regs.h"

// C166
// C166 core special function registers (C166S V1, XC167-16 System Units)
#define C166_IO_SIZE                0x00010000
/* MAC offset register X0 */
#define C166_QX0                    0xF000

/* MAC offset register X1 */
#define C166_QX1                    0xF002

/* MAC offset register R0 */
#define C166_QR0                    0xF004

/* MAC offset register R1 */
#define C166_QR1                    0xF006

/* Core identification */
#define C166_CPUID                  0xF00C
#define C166_CPUID_REV              (0xFF << 0)      // Core revision
#define C166_CPUID_REV_SHIFT        0
#define C166_CPUID_NUMBER           (0xFF << 8)      // Module number
#define C166_CPUID_NUMBER_SHIFT     8

/* Data page pointer */
#define C166_DPP0                   0xFE00
#define C166_DPP1                   0xFE02
#define C166_DPP2                   0xFE04
#define C166_DPP3                   0xFE06
#define C166_DPP_PN                 (0x3FF << 0)     // Data page number
#define C166_DPP_PN_SHIFT           0

/* Code segment pointer */
#define C166_CSP                    0xFE08
#define C166_CSP_SEGNR              (0xFF << 0)      // Code segment number
#define C166_CSP_SEGNR_SHIFT        0

/* Multiply/divide high word */
#define C166_MDH                    0xFE0C

/* Multiply/divide low word */
#define C166_MDL                    0xFE0E

/* Context pointer */
#define C166_CP                     0xFE10

/* Stack pointer */
#define C166_SP                     0xFE12

/* Stack overflow limit */
#define C166_STKOV                  0xFE14

/* Stack underflow limit */
#define C166_STKUN                  0xFE16

/* Core control register 1 */
#define C166_CPUCON1                0xFE18
#define C166_CPUCON1_ZCJ            (1 << 0)         // Zero cycle jump
#define C166_CPUCON1_ZCJ_SHIFT      0
#define C166_CPUCON1_BP             (1 << 1)         // Branch prediction
#define C166_CPUCON1_BP_SHIFT       1
#define C166_CPUCON1_INTSCXT        (1 << 2)         // Interruptible SCXT
#define C166_CPUCON1_INTSCXT_SHIFT  2
#define C166_CPUCON1_SGTDIS         (1 << 3)         // Segmentation disable
#define C166_CPUCON1_SGTDIS_SHIFT   3
#define C166_CPUCON1_WDTCTL         (1 << 4)         // Watchdog control
#define C166_CPUCON1_WDTCTL_SHIFT   4
#define C166_CPUCON1_VECSC          (0x3 << 5)       // Vector table scaling
#define C166_CPUCON1_VECSC_SHIFT    5

/* Core control register 2 */
#define C166_CPUCON2                0xFE1A

/* MAC accumulator low word */
#define C166_MAL                    0xFE5C

/* MAC accumulator high word */
#define C166_MAH                    0xFE5E

/* MAC address pointer 0 */
#define C166_IDX0                   0xFF08

/* MAC address pointer 1 */
#define C166_IDX1                   0xFF0A

/* Multiply/divide control */
#define C166_MDC                    0xFF0E
#define C166_MDC_STEPS              (0xF << 0)       // Steps left of an interrupted operation
#define C166_MDC_STEPS_SHIFT        0
#define C166_MDC_MDRIU              (1 << 4)         // Multiply/divide registers in use
#define C166_MDC_MDRIU_SHIFT        4
#define C166_MDC_FLAGS              (0x7 << 5)       // Result flags of an interrupted operation
#define C166_MDC_FLAGS_SHIFT        5

/* Program status word */
#define C166_PSW                    0xFF10
#define C166_PSW_N                  (1 << 0)         // Negative
#define C166_PSW_N_SHIFT            0
#define C166_PSW_C                  (1 << 1)         // Carry
#define C166_PSW_C_SHIFT            1
#define C166_PSW_V                  (1 << 2)         // Overflow
#define C166_PSW_V_SHIFT            2
#define C166_PSW_Z                  (1 << 3)         // Zero
#define C166_PSW_Z_SHIFT            3
#define C166_PSW_E                  (1 << 4)         // End of table
#define C166_PSW_E_SHIFT            4
#define C166_PSW_MULIP              (1 << 5)         // Multiply/divide in progress
#define C166_PSW_MULIP_SHIFT        5
#define C166_PSW_USR0               (1 << 6)         // User flag 0
#define C166_PSW_USR0_SHIFT         6
#define C166_PSW_USR1               (1 << 7)         // User flag 1
#define C166_PSW_USR1_SHIFT         7
#define C166_PSW_BANK               (0x3 << 8)       // Register bank
#define C166_PSW_BANK_SHIFT         8
#define C166_PSW_BANK_GLOBAL        0x0
#define C166_PSW_BANK_LOCAL1        0x200
#define C166_PSW_BANK_LOCAL2        0x300
#define C166_PSW_HLDEN              (1 << 10)        // Hold enable
#define C166_PSW_HLDEN_SHIFT        10
#define C166_PSW_IEN                (1 << 11)        // Interrupt enable
#define C166_PSW_IEN_SHIFT          11
#define C166_PSW_ILVL               (0xF << 12)      // Core priority level
#define C166_PSW_ILVL_SHIFT         12

/* System configuration */
#define C166_SYSCON                 0xFF12
#define C166_SYSCON_VISIBLE         (1 << 1)         // Accesses of the internal bus visible on the external bus
#define C166_SYSCON_VISIBLE_SHIFT   1
#define C166_SYSCON_XPEN            (1 << 2)         // X-Bus peripherals enable
#define C166_SYSCON_XPEN_SHIFT      2
#define C166_SYSCON_CSCFG           (1 << 6)         // Chip select configuration
#define C166_SYSCON_CSCFG_SHIFT     6
#define C166_SYSCON_WRCFG           (1 << 7)         // Write configuration
#define C166_SYSCON_WRCFG_SHIFT     7
#define C166_SYSCON_BYTDIS          (1 << 9)         // Byte high enable disable
#define C166_SYSCON_BYTDIS_SHIFT    9
#define C166_SYSCON_ROMEN           (1 << 10)        // Internal ROM enable
#define C166_SYSCON_ROMEN_SHIFT     10
#define C166_SYSCON_SGTDIS          (1 << 11)        // Segmentation disable
#define C166_SYSCON_SGTDIS_SHIFT    11
#define C166_SYSCON_ROMS1           (1 << 12)        // Internal ROM in the segment 1
#define C166_SYSCON_ROMS1_SHIFT     12
#define C166_SYSCON_STKSZ           (0x7 << 13)      // System stack size
#define C166_SYSCON_STKSZ_SHIFT     13
#define C166_SYSCON_STKSZ_WORDS256  0x0
#define C166_SYSCON_STKSZ_WORDS128  0x2000
#define C166_SYSCON_STKSZ_WORDS64   0x4000
#define C166_SYSCON_STKSZ_WORDS32   0x6000
#define C166_SYSCON_STKSZ_WORDS512  0x8000
#define C166_SYSCON_STKSZ_LINEAR    0xE000

/* Constant zeros */
#define C166_ZEROS                  0xFF1C

/* Constant ones */
#define C166_ONES                   0xFF1E

/* Trap flags */
#define C166_TFR                    0xFFAC
#define C166_TFR_ILLBUS             (1 << 0)         // Illegal external bus access
#define C166_TFR_ILLBUS_SHIFT       0
#define C166_TFR_ILLINA             (1 << 1)         // Illegal instruction access
#define C166_TFR_ILLINA_SHIFT       1
#define C166_TFR_ILLOPA             (1 << 2)         // Illegal word operand access
#define C166_TFR_ILLOPA_SHIFT       2
#define C166_TFR_PRTFLT             (1 << 3)         // Protection fault
#define C166_TFR_PRTFLT_SHIFT       3
#define C166_TFR_UNDOPC             (1 << 7)         // Undefined opcode
#define C166_TFR_UNDOPC_SHIFT       7
#define C166_TFR_DEBTRAP            (1 << 12)        // Debug trap
#define C166_TFR_DEBTRAP_SHIFT      12
#define C166_TFR_STKUF              (1 << 13)        // Stack underflow
#define C166_TFR_STKUF_SHIFT        13
#define C166_TFR_STKOF              (1 << 14)        // Stack overflow
#define C166_TFR_STKOF_SHIFT        14
#define C166_TFR_NMI                (1 << 15)        // Non-maskable interrupt
#define C166_TFR_NMI_SHIFT          15

/* MAC repeat count */
#define C166_MRW                    0xFFDA
#define C166_MRW_COUNT              (0x1FFF << 0)    // Repeat count
#define C166_MRW_COUNT_SHIFT        0

/* MAC control word */
#define C166_MCW                    0xFFDC
#define C166_MCW_MS                 (1 << 9)         // Saturate to 32 bits
#define C166_MCW_MS_SHIFT           9
#define C166_MCW_MP                 (1 << 10)        // Shift the product left by one
#define C166_MCW_MP_SHIFT           10

/* MAC status word */
#define C166_MSW                    0xFFDE
#define C166_MSW_MAE                (0xFF << 0)      // Accumulator extension
#define C166_MSW_MAE_SHIFT          0
#define C166_MSW_MN                 (1 << 8)         // Negative
#define C166_MSW_MN_SHIFT           8
#define C166_MSW_MZ                 (1 << 9)         // Zero
#define C166_MSW_MZ_SHIFT           9
#define C166_MSW_MC                 (1 << 10)        // Carry
#define C166_MSW_MC_SHIFT           10
#define C166_MSW_MSV                (1 << 11)        // Sticky overflow
#define C166_MSW_MSV_SHIFT          11
#define C166_MSW_ME                 (1 << 12)        // Extension in use
#define C166_MSW_ME_SHIFT           12
#define C166_MSW_MSL                (1 << 13)        // Sticky limit
#define C166_MSW_MSL_SHIFT          13
#define C166_MSW_MV                 (1 << 14)        // Overflow
#define C166_MSW_MV_SHIFT           14

extern const DebugRegs c166_debug_regs;
