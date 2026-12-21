#pragma once

// Common regs for all modules
/* Clock Control Register */
#define MOD_CLC_DISR        (1 << 0)         // Module Disable Request Bit
#define MOD_CLC_DISR_SHIFT  0
#define MOD_CLC_DISS        (1 << 1)         // Module Disable Status Bit
#define MOD_CLC_DISS_SHIFT  1
#define MOD_CLC_SPEN        (1 << 2)         // Module Suspend Enable Bit
#define MOD_CLC_SPEN_SHIFT  2
#define MOD_CLC_EDIS        (1 << 3)         // Module External Request Disable
#define MOD_CLC_EDIS_SHIFT  3
#define MOD_CLC_SBWE        (1 << 4)         // Module Suspend Bit Write Enable
#define MOD_CLC_SBWE_SHIFT  4
#define MOD_CLC_FSOE        (1 << 5)         // Module Fast Shut-Off Enable.
#define MOD_CLC_FSOE_SHIFT  5
#define MOD_CLC_RMC         (0xFF << 8)      // Module Clock Divider for Normal Mode
#define MOD_CLC_RMC_SHIFT   8

/* Module Identifier Register */
#define MOD_ID_REV          (0xFF << 0)
#define MOD_ID_REV_SHIFT    0
#define MOD_ID_32B          (0xFF << 8)
#define MOD_ID_32B_SHIFT    8
#define MOD_ID_NUMBER       (0xFFFFU << 16)
#define MOD_ID_NUMBER_SHIFT 16

/* Service Routing Control Register */
#define MOD_SRC_SRPN        (0xFF << 0)      // IRQ priority number
#define MOD_SRC_SRPN_SHIFT  0
#define MOD_SRC_TOS         (0x3 << 10)      // Type of service for node
#define MOD_SRC_TOS_SHIFT   10
#define MOD_SRC_SRE         (1 << 12)        // IRQ enable
#define MOD_SRC_SRE_SHIFT   12
#define MOD_SRC_SRR         (1 << 13)        // IRQ Service Request Bit
#define MOD_SRC_SRR_SHIFT   13
#define MOD_SRC_CLRR        (1 << 14)        // IRQ Request Clear Bit
#define MOD_SRC_CLRR_SHIFT  14
#define MOD_SRC_SETR        (1 << 15)        // IRQ Request Set Bit
#define MOD_SRC_SETR_SHIFT  15
