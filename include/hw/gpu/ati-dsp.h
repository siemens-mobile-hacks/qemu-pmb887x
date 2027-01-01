/* SPDX-License-Identifier: GPL-2.0-or-later */
#ifndef HW_GPU_ATI_DSP_H
#define HW_GPU_ATI_DSP_H

#include "hw/core/qdev.h"

/*
 * A media DSP of ATI Imageon chips: an Xtensa T1050 core with its register block.
 *
 * Links:
 * - memory: MemoryRegion with the 24-bit address space of the chip
 * - registers: MemoryRegion with the MM registers of the chip
 *
 * Lines: input RESET, output INT with a pulse for every enabled event.
 * Clock: input SCLK. The core runs in its own thread and follows this clock.
 */
#define TYPE_ATI_DSP "ati-dsp"
OBJECT_DECLARE_SIMPLE_TYPE(AtiDsp, ATI_DSP)

#define ATI_DSP_BLOCK_SIZE 0x100

/* Accesses of the host to the register block, called with the BQL held */
uint32_t ati_dsp_read(AtiDsp *dsp, hwaddr offset);
void ati_dsp_write(AtiDsp *dsp, hwaddr offset, uint32_t value);
/* The word that a store of @size bytes from a core writes to the register at @offset. */
uint32_t ati_dsp_widen_store(AtiDsp *dsp, hwaddr offset, uint32_t value, unsigned size);

/*
 * The semaphore state that the last access to the block left on the read bus.
 * The chip ORs it into the MM registers outside the block.
 */
uint32_t ati_dsp_get_read_bus(AtiDsp *dsp);

#endif
