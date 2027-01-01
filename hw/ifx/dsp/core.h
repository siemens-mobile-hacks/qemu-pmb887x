/* SPDX-License-Identifier: GPL-2.0-or-later */
#ifndef HW_IFX_DSP_CORE_H
#define HW_IFX_DSP_CORE_H

#include "hw/core/qdev.h"
#include "hw/ifx/dsp/config.h"
#include "hw/ifx/dsp/dsp-rom.h"
#include "hw/ifx/dsp/time.h"
#include "system/memory.h"

#define TYPE_IFX_DSP_CORE "ifx-dsp-core"
OBJECT_DECLARE_SIMPLE_TYPE(IfxDspCore, IFX_DSP_CORE)

/* The processor with its program memory and data space, the device CORE in the wires of a DSP configuration. */
IfxDspCore *dsp_core_create(
    Object *parent,
    CPUState *runner,
    const IfxDspConfig *config,
    const IfxDspRom *rom,
    DspTime *time,
    const DebugChannel *dbg,
    Error **errp
);
/* The regions of the peripherals are mapped once; after the last one the core builds its tables. */
void dsp_core_map_region(IfxDspCore *core, uint16_t base, MemoryRegion *mr, int priority);
/* The region holds the external registers from index on. */
void dsp_core_map_external(IfxDspCore *core, size_t index, MemoryRegion *mr);
void dsp_core_finish_map(IfxDspCore *core);

/* deferred: the core stopped before max_cycles and runs the rest later. With exact it does so only for a retry. */
size_t dsp_core_run(IfxDspCore *core, size_t max_cycles, bool exact, bool *deferred);
size_t dsp_core_advance_idle_until_event(IfxDspCore *core, size_t max_cycles);
void dsp_core_advance_idle(IfxDspCore *core, size_t cycles);
bool dsp_core_is_running(const IfxDspCore *core);
bool dsp_core_is_idle(const IfxDspCore *core);
void dsp_core_wake(IfxDspCore *core);
uint16_t dsp_core_shared_read(IfxDspCore *core, uint16_t offset);
uint64_t dsp_core_shared_read_bytes(IfxDspCore *core, size_t offset, size_t size);
void dsp_core_shared_write_bytes(IfxDspCore *core, size_t offset, uint64_t value, size_t size);

#endif
