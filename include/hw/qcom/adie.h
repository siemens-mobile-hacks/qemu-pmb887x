/* SPDX-License-Identifier: GPL-2.0-or-later */
#pragma once

#include "hw/audio/audio-line.h"
#include "hw/core/qdev.h"

#define TYPE_QCOM_ADIE "qcom-adie"

/* The digital side of the audio codec. Its registers choose the output that plays and the microphone. */
void qcom_adie_start_playback(DeviceState *dev, const AudioLineFormat *format);
void qcom_adie_stop_playback(DeviceState *dev);
void qcom_adie_write_playback(DeviceState *dev, const int16_t *frames, size_t frame_count);

void qcom_adie_start_capture(DeviceState *dev, uint32_t sample_rate_hz);
void qcom_adie_stop_capture(DeviceState *dev);
/* Reads silence while no microphone is chosen. */
void qcom_adie_read_capture(DeviceState *dev, int16_t *frames, size_t frame_count);
