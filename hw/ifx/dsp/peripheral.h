/* SPDX-License-Identifier: GPL-2.0-or-later */
#ifndef HW_IFX_DSP_PERIPHERAL_H
#define HW_IFX_DSP_PERIPHERAL_H

#include <stdbool.h>

#include "hw/core/qdev.h"
#include "hw/ifx/dsp/config.h"
#include "hw/ifx/dsp/ext.h"

/* The memory region of the block MCS with the registers of the MCU side, at the offsets of the DSP side. */
#define DSP_MCS_MCU_REGION  1

typedef struct DspBus DspBus;
typedef struct IfxDspCore IfxDspCore;

DspBus *dsp_bus_create(
    const IfxDspConfig *config,
    Object *parent,
    IfxDspCore *core,
    IfxDspExt *ext,
    DeviceState *cpu,
    const DebugChannel *dbg
);
void dsp_bus_destroy(DspBus *bus);
/* A block, or EXT and CORE, by the names of the DSP configuration. */
DeviceState *dsp_bus_get_device(const DspBus *bus, const char *name);
void dsp_bus_reset(DspBus *bus);
uint16_t dsp_bus_read(DspBus *bus, uint16_t address);
void dsp_bus_write(DspBus *bus, uint16_t address, uint16_t value);
uint16_t dsp_bus_external_read(DspBus *bus, size_t index);
void dsp_bus_external_write(DspBus *bus, size_t index, uint16_t value);

#endif
