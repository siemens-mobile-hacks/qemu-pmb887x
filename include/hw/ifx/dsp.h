/* SPDX-License-Identifier: GPL-2.0-or-later */
#pragma once

#include "hw/core/qdev.h"
#include "hw/ifx/dsp-config.h"
#include "hw/ifx/dsp-signals.h"

#define TYPE_IFX_DSP "ifx-dsp"

enum {
    IFX_DSP_INT_COUNT = 3,
    IFX_DSP_MCU_INT_COUNT = 4,
};

void ifx_dsp_set_config(DeviceState *dev, const IfxDspConfig *config);
void ifx_dsp_set_gsm_signal(
    DeviceState *dev,
    IfxDspGsmSignal signal,
    bool level,
    int64_t timestamp_ns
);
