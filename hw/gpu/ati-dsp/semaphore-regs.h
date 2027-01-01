#pragma once

#include "qemu/debug-regs.h"

// SEMAPHORE
// ATI Imageon media DSP hardware semaphores, shared by the host and the DSP (host 0x1080/0x1280, DSP 0x9FFFFF80)
#define SEMAPHORE_IO_SIZE                   0x00000040
/* A read returns the state and takes the semaphore; a write with bit 0 = 0 releases it */
#define SEMAPHORE_SEMAPHORE0                0x00
#define SEMAPHORE_SEMAPHORE1                0x04
#define SEMAPHORE_SEMAPHORE2                0x08
#define SEMAPHORE_SEMAPHORE3                0x0C
#define SEMAPHORE_SEMAPHORE4                0x10
#define SEMAPHORE_SEMAPHORE5                0x14
#define SEMAPHORE_SEMAPHORE6                0x18
#define SEMAPHORE_SEMAPHORE7                0x1C
#define SEMAPHORE_SEMAPHORE8                0x20
#define SEMAPHORE_SEMAPHORE9                0x24
#define SEMAPHORE_SEMAPHORE10               0x28
#define SEMAPHORE_SEMAPHORE11               0x2C
#define SEMAPHORE_SEMAPHORE12               0x30
#define SEMAPHORE_SEMAPHORE13               0x34
#define SEMAPHORE_SEMAPHORE14               0x38
#define SEMAPHORE_SEMAPHORE15               0x3C
#define SEMAPHORE_SEMAPHORE_LOCKED          (1 << 0)             // The semaphore was already taken
#define SEMAPHORE_SEMAPHORE_LOCKED_SHIFT    0
#define SEMAPHORE_SEMAPHORE_UNK1            (0x7FFFFFFFU << 1)   // Reads 0 after host writes of ones or zeros
#define SEMAPHORE_SEMAPHORE_UNK1_SHIFT      1

extern const DebugRegs ati_dsp_semaphore_debug_regs;
