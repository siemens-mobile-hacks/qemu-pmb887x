#pragma once

#include "qemu/debug-regs.h"

// PMB
// ATI Imageon media DSP memory bridge windows (host 0x1040/0x1240, DSP 0x9FFFFF40)
#define PMB_IO_SIZE                         0x00000040
/* Cacheable window 0 (DSP 0x60xxxxxx): base in ATI memory */
#define PMB_CACHE_OFFSET0                   0x00
#define PMB_CACHE_OFFSET0_UNK0              (0x7 << 0)       // Reads 0 after host writes of ones or zeros
#define PMB_CACHE_OFFSET0_UNK0_SHIFT        0
#define PMB_CACHE_OFFSET0_ADDR              (0x1FFFFF << 3)  // Base address bits 23:3
#define PMB_CACHE_OFFSET0_ADDR_SHIFT        3
#define PMB_CACHE_OFFSET0_UNK24             (0xFFU << 24)    // Reads 0 after host writes of ones or zeros
#define PMB_CACHE_OFFSET0_UNK24_SHIFT       24

/* Cacheable window 0 size; accesses are not checked against it */
#define PMB_CACHE_SIZE0                     0x04
#define PMB_CACHE_SIZE0_UNK0                (0x7 << 0)       // Reads 0 after host writes of ones or zeros
#define PMB_CACHE_SIZE0_UNK0_SHIFT          0
#define PMB_CACHE_SIZE0_SIZE                (0x1FFFFF << 3)  // Size bits 23:3
#define PMB_CACHE_SIZE0_SIZE_SHIFT          3
#define PMB_CACHE_SIZE0_UNK24               (0xFFU << 24)    // Reads 0 after host writes of ones or zeros
#define PMB_CACHE_SIZE0_UNK24_SHIFT         24

/* Cacheable window 1 (DSP 0x61xxxxxx): base in ATI memory */
#define PMB_CACHE_OFFSET1                   0x08
#define PMB_CACHE_OFFSET1_UNK0              (0x7 << 0)       // Reads 0 after host writes of ones or zeros
#define PMB_CACHE_OFFSET1_UNK0_SHIFT        0
#define PMB_CACHE_OFFSET1_ADDR              (0x1FFFFF << 3)  // Base address bits 23:3
#define PMB_CACHE_OFFSET1_ADDR_SHIFT        3
#define PMB_CACHE_OFFSET1_UNK24             (0xFFU << 24)    // Reads 0 after host writes of ones or zeros
#define PMB_CACHE_OFFSET1_UNK24_SHIFT       24

/* Cacheable window 1 size; accesses are not checked against it */
#define PMB_CACHE_SIZE1                     0x0C
#define PMB_CACHE_SIZE1_UNK0                (0x7 << 0)       // Reads 0 after host writes of ones or zeros
#define PMB_CACHE_SIZE1_UNK0_SHIFT          0
#define PMB_CACHE_SIZE1_SIZE                (0x1FFFFF << 3)  // Size bits 23:3
#define PMB_CACHE_SIZE1_SIZE_SHIFT          3
#define PMB_CACHE_SIZE1_UNK24               (0xFFU << 24)    // Reads 0 after host writes of ones or zeros
#define PMB_CACHE_SIZE1_UNK24_SHIFT         24

/* Cacheable window 2 (DSP 0x62xxxxxx): base in ATI memory */
#define PMB_CACHE_OFFSET2                   0x10
#define PMB_CACHE_OFFSET2_UNK0              (0x7 << 0)       // Reads 0 after host writes of ones or zeros
#define PMB_CACHE_OFFSET2_UNK0_SHIFT        0
#define PMB_CACHE_OFFSET2_ADDR              (0x1FFFFF << 3)  // Base address bits 23:3
#define PMB_CACHE_OFFSET2_ADDR_SHIFT        3
#define PMB_CACHE_OFFSET2_UNK24             (0xFFU << 24)    // Reads 0 after host writes of ones or zeros
#define PMB_CACHE_OFFSET2_UNK24_SHIFT       24

/* Cacheable window 2 size; accesses are not checked against it */
#define PMB_CACHE_SIZE2                     0x14
#define PMB_CACHE_SIZE2_UNK0                (0x7 << 0)       // Reads 0 after host writes of ones or zeros
#define PMB_CACHE_SIZE2_UNK0_SHIFT          0
#define PMB_CACHE_SIZE2_SIZE                (0x1FFFFF << 3)  // Size bits 23:3
#define PMB_CACHE_SIZE2_SIZE_SHIFT          3
#define PMB_CACHE_SIZE2_UNK24               (0xFFU << 24)    // Reads 0 after host writes of ones or zeros
#define PMB_CACHE_SIZE2_UNK24_SHIFT         24

/* Cacheable window 3 (DSP 0x63xxxxxx): base in ATI memory */
#define PMB_CACHE_OFFSET3                   0x18
#define PMB_CACHE_OFFSET3_UNK0              (0x7 << 0)       // Reads 0 after host writes of ones or zeros
#define PMB_CACHE_OFFSET3_UNK0_SHIFT        0
#define PMB_CACHE_OFFSET3_ADDR              (0x1FFFFF << 3)  // Base address bits 23:3
#define PMB_CACHE_OFFSET3_ADDR_SHIFT        3
#define PMB_CACHE_OFFSET3_UNK24             (0xFFU << 24)    // Reads 0 after host writes of ones or zeros
#define PMB_CACHE_OFFSET3_UNK24_SHIFT       24

/* Cacheable window 3 size; accesses are not checked against it */
#define PMB_CACHE_SIZE3                     0x1C
#define PMB_CACHE_SIZE3_UNK0                (0x7 << 0)       // Reads 0 after host writes of ones or zeros
#define PMB_CACHE_SIZE3_UNK0_SHIFT          0
#define PMB_CACHE_SIZE3_SIZE                (0x1FFFFF << 3)  // Size bits 23:3
#define PMB_CACHE_SIZE3_SIZE_SHIFT          3
#define PMB_CACHE_SIZE3_UNK24               (0xFFU << 24)    // Reads 0 after host writes of ones or zeros
#define PMB_CACHE_SIZE3_UNK24_SHIFT         24

/* Non-cacheable window 0 (DSP 0x8xxxxxxx, 0xAxxxxxxx): base in ATI memory */
#define PMB_NONCACHE_OFFSET0                0x20
#define PMB_NONCACHE_OFFSET0_UNK0           (0x7 << 0)       // Reads 0 after host writes of ones or zeros
#define PMB_NONCACHE_OFFSET0_UNK0_SHIFT     0
#define PMB_NONCACHE_OFFSET0_ADDR           (0x1FFFFF << 3)  // Base address bits 23:3
#define PMB_NONCACHE_OFFSET0_ADDR_SHIFT     3
#define PMB_NONCACHE_OFFSET0_UNK24          (0xFFU << 24)    // Reads 0 after host writes of ones or zeros
#define PMB_NONCACHE_OFFSET0_UNK24_SHIFT    24

/* Non-cacheable window 0 size; accesses are not checked against it */
#define PMB_NONCACHE_SIZE0                  0x24
#define PMB_NONCACHE_SIZE0_UNK0             (0x7 << 0)       // Reads 0 after host writes of ones or zeros
#define PMB_NONCACHE_SIZE0_UNK0_SHIFT       0
#define PMB_NONCACHE_SIZE0_SIZE             (0x1FFFFF << 3)  // Size bits 23:3
#define PMB_NONCACHE_SIZE0_SIZE_SHIFT       3
#define PMB_NONCACHE_SIZE0_UNK24            (0xFFU << 24)    // Reads 0 after host writes of ones or zeros
#define PMB_NONCACHE_SIZE0_UNK24_SHIFT      24

/* Non-cacheable window 1 (DSP 0xCxxxxxxx, 0xExxxxxxx): base in ATI memory */
#define PMB_NONCACHE_OFFSET1                0x28
#define PMB_NONCACHE_OFFSET1_UNK0           (0x7 << 0)       // Reads 0 after host writes of ones or zeros
#define PMB_NONCACHE_OFFSET1_UNK0_SHIFT     0
#define PMB_NONCACHE_OFFSET1_ADDR           (0x1FFFFF << 3)  // Base address bits 23:3
#define PMB_NONCACHE_OFFSET1_ADDR_SHIFT     3
#define PMB_NONCACHE_OFFSET1_UNK24          (0xFFU << 24)    // Reads 0 after host writes of ones or zeros
#define PMB_NONCACHE_OFFSET1_UNK24_SHIFT    24

/* Non-cacheable window 1 size; accesses are not checked against it */
#define PMB_NONCACHE_SIZE1                  0x2C
#define PMB_NONCACHE_SIZE1_UNK0             (0x7 << 0)       // Reads 0 after host writes of ones or zeros
#define PMB_NONCACHE_SIZE1_UNK0_SHIFT       0
#define PMB_NONCACHE_SIZE1_SIZE             (0x1FFFFF << 3)  // Size bits 23:3
#define PMB_NONCACHE_SIZE1_SIZE_SHIFT       3
#define PMB_NONCACHE_SIZE1_UNK24            (0xFFU << 24)    // Reads 0 after host writes of ones or zeros
#define PMB_NONCACHE_SIZE1_UNK24_SHIFT      24

/* Stretches every DSP access through the bridge; the firmware writes 1 (no delay) */
#define PMB_ACCESS_DELAY                    0x3C
#define PMB_ACCESS_DELAY_DELAY0             (0x3FF << 0)     // Values above 8 add about 5 cycles per unit to a memory load, 2 to a store or block read
#define PMB_ACCESS_DELAY_DELAY0_SHIFT       0
#define PMB_ACCESS_DELAY_UNK10              (0x3FF << 10)    // Writable, no visible effect
#define PMB_ACCESS_DELAY_UNK10_SHIFT        10
#define PMB_ACCESS_DELAY_DELAY1             (0x3FF << 20)    // Same effect as DELAY0
#define PMB_ACCESS_DELAY_DELAY1_SHIFT       20
#define PMB_ACCESS_DELAY_UNK30              (0x3U << 30)     // Reads 0 after host writes of ones or zeros
#define PMB_ACCESS_DELAY_UNK30_SHIFT        30

extern const DebugRegs ati_dsp_pmb_debug_regs;
