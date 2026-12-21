#pragma once

#include "qemu/debug-regs.h"
#include "hw/ifx/mod-regs.h"

// MMICIF [MOD_NUM=F053, MOD_REV=12, MOD_32BIT=C0]
// Multi Media Controller Interface
#define MMICIF_IO_SIZE                      0x00100000
#define MMICIF_MMAP_BASE                    0x2000000
#define MMICIF_MMAP_SIZE                    0x1000000

/* Clock Control Register */
#define MMICIF_CLC                          0x00

/* Identification Register */
#define MMICIF_ID                           0x04

/* Interface Configuration Register */
#define MMICIF_CONFIG                       0x08

#define MMICIF_UNK2C                        0x2C

#define MMICIF_UNK44                        0x44

/* Transfer Configuration Register */
#define MMICIF_TRANSFER_CONFIG              0x48
#define MMICIF_TRANSFER_CONFIG_MODE         (0x1F << 0)
#define MMICIF_TRANSFER_CONFIG_MODE_SHIFT   0
#define MMICIF_TRANSFER_CONFIG_MODE_WRITE   0x3
#define MMICIF_TRANSFER_CONFIG_MODE_READ    0xA

#define MMICIF_UNK4C                        0x4C

#define MMICIF_UNK50                        0x50

#define MMICIF_UNK54                        0x54

/* Interrupt Request Source Mask Register */
#define MMICIF_IRQSM                        0x70
#define MMICIF_IRQSM_EVENT0                 (1 << 0)
#define MMICIF_IRQSM_EVENT0_SHIFT           0

/* Interrupt Request Source Status Register */
#define MMICIF_IRQSS                        0x74
#define MMICIF_IRQSS_EVENT0                 (1 << 0)
#define MMICIF_IRQSS_EVENT0_SHIFT           0

/* Interrupt Request Source Clear Register */
#define MMICIF_IRQSC                        0x78
#define MMICIF_IRQSC_EVENT0                 (1 << 0)
#define MMICIF_IRQSC_EVENT0_SHIFT           0

#define MMICIF_UNK80                        0x80

extern const DebugRegs ifx_mmicif_debug_regs;
