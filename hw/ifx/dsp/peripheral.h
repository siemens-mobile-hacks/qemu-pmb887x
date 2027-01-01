/* SPDX-License-Identifier: GPL-2.0-or-later */
#ifndef HW_IFX_DSP_PERIPHERAL_H
#define HW_IFX_DSP_PERIPHERAL_H

#include <stdbool.h>

#include "hw/core/qdev.h"
#include "hw/ifx/dsp/config.h"
#include "hw/ifx/dsp/ext.h"

typedef struct DspBus DspBus;
typedef struct DspRuntime DspRuntime;

DspBus *dsp_bus_create(
    const IfxDspConfig *config,
    Object *parent,
    DspRuntime *runtime,
    IfxDspExt *ext,
    DeviceState *core,
    const DebugChannel *dbg
);
void dsp_bus_destroy(DspBus *bus);
/* A block, or EXT and CORE, by the names of the DSP configuration. */
DeviceState *dsp_bus_get_device(const DspBus *bus, const char *name);
void dsp_bus_reset(DspBus *bus);
void dsp_bus_set_position(DspBus *bus, int64_t position_ns);
void dsp_bus_set_clocks(DspBus *bus, const DspClocks *clocks, int64_t position_ns);
void dsp_bus_advance(DspBus *bus, size_t cycles);
size_t dsp_bus_get_cycles_until_event(DspBus *bus);
bool dsp_bus_needs_core_catchup(const DspBus *bus);
uint16_t dsp_bus_read(DspBus *bus, uint16_t address);
void dsp_bus_write(DspBus *bus, uint16_t address, uint16_t value);
uint16_t dsp_bus_external_read(DspBus *bus, size_t index);
void dsp_bus_external_write(DspBus *bus, size_t index, uint16_t value);
/* After a slice: no signal from outside can come before idle_until_ns any more. */
void dsp_bus_commit(DspBus *bus, int64_t idle_until_ns);

#endif
