/* SPDX-License-Identifier: GPL-2.0-or-later */
#ifndef HW_IFX_DSP_PERIPHERAL_H
#define HW_IFX_DSP_PERIPHERAL_H

#include "hw/core/qdev.h"
#include "hw/ifx/dsp/config.h"
#include "hw/ifx/dsp/core.h"
#include "hw/ifx/dsp/ext.h"

/* The memory region of the block MCS with the registers of the MCU side, at the offsets of the DSP side. */
#define DSP_MCS_MCU_REGION  1

/* Creates and wires the blocks of a DSP configuration and maps them into the core. Returns the parent of the blocks. */
Object *dsp_peripherals_create(
    Object *dsp,
    const IfxDspConfig *config,
    IfxDspExt *ext,
    IfxDspCore *core,
    const DebugChannel *dbg
);
void dsp_peripherals_reset(Object *peripherals, const IfxDspConfig *config);

#endif
