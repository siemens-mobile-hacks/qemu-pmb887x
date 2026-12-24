/* SPDX-License-Identifier: GPL-2.0-or-later */
#ifndef XTENSA_T1050_CORE_ISA_H
#define XTENSA_T1050_CORE_ISA_H

/* Measured on an Xtensa T1050 media core with the HiFi Audio Engine. */

#define XCHAL_HAVE_BE                   0
#define XCHAL_HAVE_WINDOWED             1
#define XCHAL_NUM_AREGS                 32
#define XCHAL_MAX_INSTRUCTION_SIZE      3
#define XCHAL_HAVE_DEBUG                1
#define XCHAL_HAVE_DENSITY              1
#define XCHAL_HAVE_LOOPS                1
#define XCHAL_HAVE_NSA                  1
#define XCHAL_HAVE_MINMAX               1
#define XCHAL_HAVE_SEXT                 1
#define XCHAL_HAVE_CLAMPS               0
#define XCHAL_HAVE_MUL16                0
#define XCHAL_HAVE_MUL32                0
#define XCHAL_HAVE_MUL32_HIGH           0
#define XCHAL_HAVE_DIV32                0
#define XCHAL_HAVE_ABSOLUTE_LITERALS    0
#define XCHAL_HAVE_RELEASE_SYNC         0
#define XCHAL_HAVE_S32C1I               0
#define XCHAL_NUM_MISC_REGS             0
#define XCHAL_HAVE_PRID                 1
#define XCHAL_HAVE_THREADPTR            0
#define XCHAL_HAVE_BOOLEANS             0
#define XCHAL_HAVE_CP                   0
#define XCHAL_HAVE_MAC16                0
#define XCHAL_HAVE_FP                   0

#define XCHAL_INST_FETCH_WIDTH          4
#define XCHAL_UNALIGNED_LOAD_EXCEPTION  0
#define XCHAL_HW_VERSION_MAJOR          1050
#define XCHAL_HW_VERSION_MINOR          0
#define XCHAL_HW_CONFIGID0              0xC24BF1FE
#define XCHAL_HW_CONFIGID1              0x0180B3FB

#define XCHAL_ICACHE_SIZE               8192
#define XCHAL_DCACHE_SIZE               16384
#define XCHAL_DCACHE_LINESIZE           64
#define XCHAL_ICACHE_WAYS               4
#define XCHAL_DCACHE_WAYS               4
#define XCHAL_ICACHE_LINE_LOCKABLE      1
#define XCHAL_DCACHE_LINE_LOCKABLE      1
#define XCHAL_HAVE_MEM_ECC_PARITY       0

#define XCHAL_NUM_INSTROM               0
#define XCHAL_NUM_INSTRAM               0
#define XCHAL_NUM_DATAROM               0
#define XCHAL_NUM_DATARAM               0

#define XCHAL_HAVE_INTERRUPTS           1
#define XCHAL_HAVE_HIGHPRI_INTERRUPTS   1
#define XCHAL_HAVE_NMI                  1
#define XCHAL_HAVE_CCOUNT               1
#define XCHAL_NUM_TIMERS                2
#define XCHAL_NUM_INTERRUPTS            5
#define XCHAL_NUM_EXTINTERRUPTS         0
#define XCHAL_NUM_INTLEVELS             3
#define XCHAL_EXCM_LEVEL                1
#define XCHAL_DEBUGLEVEL                3
#define XCHAL_NMILEVEL                  4
/* Interrupts 2 and 4 exist in INTENABLE only: nothing raises them. */
#define XCHAL_INTLEVEL1_MASK            0x00000009
#define XCHAL_INTLEVEL2_MASK            0x00000002
#define XCHAL_INTLEVEL3_MASK            0x00000000
#define XCHAL_INTLEVEL4_MASK            0x00000000
#define XCHAL_INTLEVEL5_MASK            0x00000000
#define XCHAL_INTLEVEL6_MASK            0x00000000
#define XCHAL_INTLEVEL7_MASK            0x00000000
#define XCHAL_INT0_LEVEL                1
#define XCHAL_INT1_LEVEL                2
#define XCHAL_INT2_LEVEL                0
#define XCHAL_INT3_LEVEL                1
#define XCHAL_INT4_LEVEL                0
#define XCHAL_INT0_TYPE                 XTHAL_INTTYPE_TIMER
#define XCHAL_INT1_TYPE                 XTHAL_INTTYPE_TIMER
#define XCHAL_INT2_TYPE                 XTHAL_INTTYPE_EXTERN_LEVEL
#define XCHAL_INT3_TYPE                 XTHAL_INTTYPE_SOFTWARE
#define XCHAL_INT4_TYPE                 XTHAL_INTTYPE_EXTERN_LEVEL
#define XCHAL_INTTYPE_MASK_SOFTWARE     0x00000008
#define XCHAL_INTTYPE_MASK_EXTERN_EDGE  0x00000000
#define XCHAL_INTTYPE_MASK_NMI          0x00000000
#define XCHAL_TIMER0_INTERRUPT          0
#define XCHAL_TIMER1_INTERRUPT          1
#define XCHAL_TIMER2_INTERRUPT          0

#define XCHAL_XEA_VERSION               2
#define XCHAL_HAVE_EXCEPTIONS           1
#define XCHAL_WINDOW_VECTORS_VADDR      0x60000000
#define XCHAL_RESET_VECTOR_VADDR        0x60000180
#define XCHAL_INTLEVEL2_VECTOR_VADDR    0x60000580
#define XCHAL_INTLEVEL3_VECTOR_VADDR    0x60000590
#define XCHAL_DEBUG_VECTOR_VADDR        XCHAL_INTLEVEL3_VECTOR_VADDR
#define XCHAL_INTLEVEL4_VECTOR_VADDR    0x600005A0
#define XCHAL_USER_VECTOR_VADDR         0x600005B0
#define XCHAL_KERNEL_VECTOR_VADDR       0x600005D0
#define XCHAL_DOUBLEEXC_VECTOR_VADDR    0x60000610

#define XCHAL_NUM_IBREAK                2
#define XCHAL_NUM_DBREAK                2

#define XCHAL_HAVE_CACHEATTR            0
#define XCHAL_HAVE_MIMIC_CACHEATTR      1
#define XCHAL_HAVE_XLT_CACHEATTR        0
#define XCHAL_HAVE_PTP_MMU              0

#endif
