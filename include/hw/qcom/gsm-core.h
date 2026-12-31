/* SPDX-License-Identifier: GPL-2.0-or-later */
#pragma once

#include "hw/core/qdev.h"
#include "hw/gsm/a5.h"

#define TYPE_QCOM_GSM_CORE "qcom-gsm-core"

typedef struct QcomA5Keystream QcomA5Keystream;

struct QcomA5Keystream {
    uint8_t downlink[GSM_A5_BURST_BITS];
    uint8_t uplink[GSM_A5_BURST_BITS];
};

/* The time counter at @time_ns of the virtual clock, now or shortly before, in the format of MICRO_GSM_TIME_RD. */
uint32_t qcom_gsm_core_get_time(DeviceState *dev, int64_t time_ns);

/* The time on the virtual clock when the present frame has started. Only valid during the pulse of PP_FRAME. */
int64_t qcom_gsm_core_get_frame_start_ns(DeviceState *dev);

/* The time on the virtual clock of the last vocoder frame reference. Only valid during the pulse of VFR. */
int64_t qcom_gsm_core_get_vfr_ns(DeviceState *dev);

/* The time on the virtual clock when the sleep has stopped the time counter. Only valid during the pulse of ASLEEP. */
int64_t qcom_gsm_core_get_sleep_start_ns(DeviceState *dev);

/*
 * Ends the sleep: the time goes on from its last clock at @time_ns of the virtual clock, now or shortly before.
 * If the GSM clock is off, the time goes on when the clock returns.
 */
void qcom_gsm_core_wake_up(DeviceState *dev, int64_t time_ns);

/* What the A5 cipher has made after the last write to A5_CTL. */
const QcomA5Keystream *qcom_gsm_core_get_a5_keystream(DeviceState *dev);
