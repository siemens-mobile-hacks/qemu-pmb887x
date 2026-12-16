#pragma once

#include "hw/core/qdev.h"

void pmb887x_tpu_set_dsp(DeviceState *dev, DeviceState *dsp);
void pmb887x_tpu_set_adc(DeviceState *dev, DeviceState *adc);
int64_t pmb887x_tpu_stop_clock(DeviceState *dev);
void pmb887x_tpu_resume_clock(DeviceState *dev, int64_t resume_ns);
