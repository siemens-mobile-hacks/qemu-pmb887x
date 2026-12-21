/* SPDX-License-Identifier: GPL-2.0-or-later */
#pragma once

#include "hw/core/qdev.h"

#define TYPE_IFX_ADC "ifx-adc"

void ifx_adc_set_trigger(DeviceState *dev, bool level, int64_t timestamp_ns);
