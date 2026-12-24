/* SPDX-License-Identifier: GPL-2.0-or-later */
#ifndef HW_XTENSA_DEVICE_CPU_H
#define HW_XTENSA_DEVICE_CPU_H

#include "exec/mmu-access-type.h"
#include "hw/core/cpu.h"

#define TYPE_XTENSA_T1050_CPU "t1050-xtensa-cpu"

typedef enum XtensaMapResult {
    XTENSA_MAP_OK,
    /* A fetch or load/store error exception */
    XTENSA_MAP_ERROR,
    /* The access does not complete now: leave the core and repeat it later */
    XTENSA_MAP_RETRY,
} XtensaMapResult;

/* The bus of the device. All callbacks run in the thread of the core, without the BQL. */
typedef struct XtensaDeviceCPUOps {
    /**
     * map_address: Address decoder between the core and CPUState::memory
     * @address: address of a page on the bus of the core, replaced by the one
     *           in memory; RAM needs no page alignment there, only one of 8 bytes
     * @prot: PAGE_* bits of the page, may be reduced to see the next access
     *
     * Called when the core first uses a page, until a TLB flush.
     */
    XtensaMapResult (*map_address)(void *opaque, hwaddr *address,
                                   MMUAccessType access_type, int *prot);
    /* Cycles that a load from uncached memory adds to its instruction */
    uint32_t uncached_load_cycles;
} XtensaDeviceCPUOps;

/*
 * Make an Xtensa core before its realize a part of a device: it gets a thread
 * and a clock of its own, see tcg_device_cpu_new().
 */
void xtensa_device_cpu_setup(CPUState *cs, const XtensaDeviceCPUOps *ops,
                             void *opaque);

/*
 * Make the running load or store take @cycles more than its instruction. The
 * callbacks of registers call this, as the core counts every access as one to
 * memory.
 */
void xtensa_device_cpu_set_access_cycles(CPUState *cs, uint32_t cycles);

#endif
