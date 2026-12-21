/* SPDX-License-Identifier: GPL-2.0-or-later */
#pragma once

#include "hw/core/qdev.h"

void ifx_tpu_set_dsp(DeviceState *dev, DeviceState *dsp);
void ifx_tpu_set_adc(DeviceState *dev, DeviceState *adc);
int64_t ifx_tpu_stop_clock(DeviceState *dev);
void ifx_tpu_resume_clock(DeviceState *dev, int64_t resume_ns);
