/* SPDX-License-Identifier: GPL-2.0-or-later */
#pragma once

#include "adsp.h"

#define ADSP_SAMPLER_CHANNELS 4
#define ADSP_SAMPLER_RATE_HZ 48000
#define ADSP_SAMPLER_BLOCK_MS 10
#define ADSP_SAMPLER_BLOCK_SAMPLES (ADSP_SAMPLER_RATE_HZ * ADSP_SAMPLER_BLOCK_MS / 1000)
/* The unity of the volume cells of the PCM channels and of the MIDI music. */
#define ADSP_SAMPLER_UNITY_VOLUME 0x2000

typedef struct AdspSampler AdspSampler;
typedef struct AdspSamplerCells AdspSamplerCells;

/* The cells of the shared memory. The settings of the channels follow each other from @settings_addr. */
struct AdspSamplerCells {
    uint32_t channel_addrs[ADSP_SAMPLER_CHANNELS];
    uint32_t settings_addr;
    uint32_t mode_cell;
    uint32_t volume_cell;
    uint32_t request_flag_cell;
    uint32_t interrupt_reason_cell;
    bool has_only_ima_adpcm;
};

/*
 * The PCM channels of the synthesizer programs. Each one plays samples from the memory of the ARM and asks for the next
 * buffer when it has taken all of the current one.
 */
AdspSampler *adsp_sampler_new(QcomAdsp *dsp);
void adsp_sampler_free(AdspSampler *sampler);

void adsp_sampler_configure(AdspSampler *sampler, const AdspSamplerCells *cells);

/* Adds a block of ADSP_SAMPLER_BLOCK_SAMPLES frames to @mix, where 1 is the full scale. */
void adsp_sampler_mix(AdspSampler *sampler, float *mix, uint32_t output_channels);
