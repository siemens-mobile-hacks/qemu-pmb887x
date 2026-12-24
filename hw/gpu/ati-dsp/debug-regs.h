#pragma once

#include "qemu/debug-regs.h"

// DEBUG
// ATI Imageon media DSP debug and trace words (host 0x10C0/0x12C0, DSP 0x9FFFFFC0)
#define DEBUG_IO_SIZE                   0x00000040
/* Read-only trace status: depends on the pipeline position (0x048, 0x188, 0x3C8 at PC +0, +3, +6 of a loop), not on the destination register */
#define DEBUG_UNK00                     0x00
#define DEBUG_UNK00_UNK0                (0xFFFFFFFFU << 0)   // Trace status
#define DEBUG_UNK00_UNK0_SHIFT          0

/* Read-only value of the last register write (trace port data), held while the core is frozen */
#define DEBUG_TRACE_DATA                0x04
#define DEBUG_TRACE_DATA_DATA           (0xFFFFFFFFU << 0)   // Value of the last register write
#define DEBUG_TRACE_DATA_DATA_SHIFT     0

/* Read-only fetch-stage PC; 0 in reset, 0x60000180 when released but stopped */
#define DEBUG_PC_FETCH                  0x08
#define DEBUG_PC_FETCH_PC               (0xFFFFFFFFU << 0)
#define DEBUG_PC_FETCH_PC_SHIFT         0

/* Read-only, constant in reset and while frozen */
#define DEBUG_UNK20                     0x20
#define DEBUG_UNK20_INST                (0xFF << 0)          // First byte of the instruction at PC_EXECUTE; 0xF0 at a taken-jump target
#define DEBUG_UNK20_INST_SHIFT          0
#define DEBUG_UNK20_UNK8                (0xFFFFFFU << 8)     // Depends on the PC position, not on the instruction
#define DEBUG_UNK20_UNK8_SHIFT          8

/* Read-only PC of a later pipeline stage */
#define DEBUG_PC_EXECUTE                0x24
#define DEBUG_PC_EXECUTE_PC             (0xFFFFFFFFU << 0)
#define DEBUG_PC_EXECUTE_PC_SHIFT       0

/* Read-only ATI memory address of the current fetch */
#define DEBUG_FETCH_ADDR                0x30
#define DEBUG_FETCH_ADDR_ADDR           (0xFFFFFFFFU << 0)
#define DEBUG_FETCH_ADDR_ADDR_SHIFT     0

/* Read-only, changes while the core runs */
#define DEBUG_UNK34                     0x34
#define DEBUG_UNK34_UNK0                (0x3 << 0)           // Reads 1 after host writes of ones or zeros
#define DEBUG_UNK34_UNK0_SHIFT          0
#define DEBUG_UNK34_UNK2                (0x3F << 2)          // Reads 0 after host writes of ones or zeros
#define DEBUG_UNK34_UNK2_SHIFT          2
#define DEBUG_UNK34_READ_COUNT          (0x7 << 8)           // Increments on every host read of this word, wrapping after 7
#define DEBUG_UNK34_READ_COUNT_SHIFT    8
#define DEBUG_UNK34_UNK11               (1 << 11)            // Reads 0 after host writes of ones or zeros
#define DEBUG_UNK34_UNK11_SHIFT         11
#define DEBUG_UNK34_UNK12               (0x7 << 12)          // Changes between freezes of the core
#define DEBUG_UNK34_UNK12_SHIFT         12
#define DEBUG_UNK34_UNK15               (0x1FFFFU << 15)     // Reads 0 after host writes of ones or zeros
#define DEBUG_UNK34_UNK15_SHIFT         15

/* Read-only address of the last bus transaction, fetch or data */
#define DEBUG_BUS_ADDR                  0x38
#define DEBUG_BUS_ADDR_ADDR             (0xFFFFFFFFU << 0)
#define DEBUG_BUS_ADDR_ADDR_SHIFT       0

/* Writable, reset 0xFF000010; changes nothing in the other DEBUG words */
#define DEBUG_UNK3C                     0x3C
#define DEBUG_UNK3C_UNK0                (0xFFFFFFFFU << 0)   // Writable, reset 0xFF000010
#define DEBUG_UNK3C_UNK0_SHIFT          0

extern const DebugRegs ati_dsp_debug_debug_regs;
