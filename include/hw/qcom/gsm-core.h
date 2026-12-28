/* SPDX-License-Identifier: GPL-2.0-or-later */
#pragma once

#include "hw/core/qdev.h"

#define TYPE_QCOM_GSM_CORE "qcom-gsm-core"

/* The time counter at @time_ns of the virtual clock, now or shortly before, in the format of MICRO_GSM_TIME_RD. */
uint32_t qcom_gsm_core_get_time(DeviceState *dev, int64_t time_ns);

/* The time on the virtual clock when the present frame has started. Only valid during the pulse of PP_FRAME. */
int64_t qcom_gsm_core_get_frame_start_ns(DeviceState *dev);
