#pragma once

#include "hw/core/qdev.h"

void pmb887x_adc_set_trigger(DeviceState *dev, bool level, int64_t timestamp_ns);
