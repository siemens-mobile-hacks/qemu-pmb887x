/* SPDX-License-Identifier: GPL-2.0-or-later */
#include "qemu/osdep.h"

#include <math.h>

#include "hw/core/irq.h"
#include "qemu/bswap.h"
#include "system/address-spaces.h"
#include "system/memory.h"

#include "firmware-sampler.h"
#include "tone.h"

#define SAMPLER_FIFO_BYTES 0x1000
#define SAMPLER_PREFETCH_MS 30
#define SAMPLER_RATE_UNIT_HZ 100
#define SAMPLER_FULL_SCALE 32768.0f

/* The cells of a channel. */
#define SAMPLER_BUFFER_ADDR_HIGH 0x00
#define SAMPLER_BUFFER_ADDR_LOW 0x02
#define SAMPLER_BUFFER_WORDS 0x04
#define SAMPLER_FORMAT 0x06
#define SAMPLER_ACTIVE 0x08
#define SAMPLER_TAKEN_WORDS 0x0A
#define SAMPLER_REQUEST 0x0C
#define SAMPLER_RATE 0x10
#define SAMPLER_CHANNEL_COUNT 0x12

/* The cells of the settings of a channel. */
#define SAMPLER_SETTINGS_BYTES 0x06
#define SAMPLER_VOLUME 0x00
#define SAMPLER_PAN 0x02
#define SAMPLER_RESTART 0x04

#define SAMPLER_INTERRUPT_REQUEST 0x0311

enum SamplerFormat {
    SAMPLER_FORMAT_ADPCM = 0x0A,
    SAMPLER_FORMAT_SIGNED_16BIT = 0x0B,
    SAMPLER_FORMAT_OFFSET_16BIT = 0x0C,
    SAMPLER_FORMAT_ADPCM_STREAM = 0x0D,
    SAMPLER_FORMAT_SIGNED_8BIT = 0x0E,
    SAMPLER_FORMAT_OFFSET_8BIT = 0x0F,
};

typedef struct SamplerChannel SamplerChannel;

struct SamplerChannel {
    uint32_t cells;
    uint32_t settings;
    uint8_t fifo[SAMPLER_FIFO_BYTES];
    uint32_t fifo_bytes;
    uint32_t taken_words;
    uint32_t phase;
    int16_t previous[ADSP_MAX_CHANNELS];
    int16_t current[ADSP_MAX_CHANNELS];
};

struct AdspSampler {
    QcomAdsp *dsp;
    const AdspSamplerCells *cells;
    SamplerChannel channels[ADSP_SAMPLER_CHANNELS];
};

static uint16_t sampler_read_cell(AdspSampler *sampler, SamplerChannel *channel, uint32_t cell) {
    return adsp_read16(sampler->dsp, channel->cells + cell);
}

static uint32_t sampler_get_sample_bytes(enum SamplerFormat format) {
    switch (format) {
        case SAMPLER_FORMAT_SIGNED_16BIT:
        case SAMPLER_FORMAT_OFFSET_16BIT:
            return 2;
        case SAMPLER_FORMAT_SIGNED_8BIT:
        case SAMPLER_FORMAT_OFFSET_8BIT:
            return 1;
        default:
            return 0;
    }
}

static int16_t sampler_decode_sample(enum SamplerFormat format, const uint8_t *data) {
    switch (format) {
        case SAMPLER_FORMAT_SIGNED_16BIT:
            return lduw_le_p(data);
        case SAMPLER_FORMAT_OFFSET_16BIT:
            return lduw_le_p(data) - 0x8000;
        case SAMPLER_FORMAT_SIGNED_8BIT:
            return (int8_t) data[0] * 0x100;
        case SAMPLER_FORMAT_OFFSET_8BIT:
            return (data[0] - 0x80) * 0x100;
        default:
            return 0;
    }
}

static void sampler_request_buffer(AdspSampler *sampler, SamplerChannel *channel) {
    adsp_write16(sampler->dsp, channel->cells + SAMPLER_TAKEN_WORDS, channel->taken_words);
    adsp_write16(sampler->dsp, channel->cells + SAMPLER_REQUEST, 1);
    channel->taken_words = 0;
}

static void sampler_restart_channel(AdspSampler *sampler, SamplerChannel *channel) {
    enum SamplerFormat format = sampler_read_cell(sampler, channel, SAMPLER_FORMAT);

    if (!sampler_get_sample_bytes(format))
        DEBUG_UNIMP(&sampler->dsp->dbg, "sample format %02X\n", format);
    channel->fifo_bytes = 0;
    channel->taken_words = 0;
    channel->phase = 0;
    memset(channel->previous, 0, sizeof(channel->previous));
    memset(channel->current, 0, sizeof(channel->current));
    adsp_write16(sampler->dsp, channel->settings + SAMPLER_RESTART, 0);
    sampler_request_buffer(sampler, channel);
}

/* The address of the buffer is in 16-bit words. */
static void sampler_fill_fifo(AdspSampler *sampler, SamplerChannel *channel, uint32_t target_bytes) {
    uint32_t addr_high = sampler_read_cell(sampler, channel, SAMPLER_BUFFER_ADDR_HIGH);
    uint32_t addr_low = sampler_read_cell(sampler, channel, SAMPLER_BUFFER_ADDR_LOW);
    uint32_t buffer_words = sampler_read_cell(sampler, channel, SAMPLER_BUFFER_WORDS);
    uint64_t read_addr = (((uint64_t) addr_high << 16) + addr_low + channel->taken_words) * 2;

    if (sampler_read_cell(sampler, channel, SAMPLER_REQUEST) || channel->fifo_bytes >= target_bytes)
        return;
    if (channel->taken_words < buffer_words) {
        uint32_t wanted_words = (target_bytes - channel->fifo_bytes) / 2;
        uint32_t word_count = MIN(wanted_words, buffer_words - channel->taken_words);

        address_space_read(&address_space_memory, read_addr, MEMTXATTRS_UNSPECIFIED,
            channel->fifo + channel->fifo_bytes, word_count * 2);
        channel->fifo_bytes += word_count * 2;
        channel->taken_words += word_count;
    }
    if (channel->taken_words >= buffer_words)
        sampler_request_buffer(sampler, channel);
}

static void sampler_decode_frame(
    SamplerChannel *channel,
    enum SamplerFormat format,
    const uint8_t *data,
    bool is_stereo,
    uint32_t output_channels
) {
    int16_t left = sampler_decode_sample(format, data);
    int16_t right = is_stereo ? sampler_decode_sample(format, data + sampler_get_sample_bytes(format)) : left;

    channel->current[0] = output_channels == 1 ? (left + right) / 2 : left;
    channel->current[1] = right;
}

static void sampler_get_gains(
    AdspSampler *sampler,
    SamplerChannel *channel,
    uint32_t output_channels,
    float gains[ADSP_MAX_CHANNELS]
) {
    float volume = adsp_read16(sampler->dsp, sampler->cells->volume_cell) / (float) ADSP_SAMPLER_UNITY_VOLUME;
    int16_t pan = adsp_read16(sampler->dsp, channel->settings + SAMPLER_PAN);

    volume *= adsp_read16(sampler->dsp, channel->settings + SAMPLER_VOLUME) / (float) ADSP_SAMPLER_UNITY_VOLUME;
    adsp_get_pan_gains(pan, (float) M_SQRT1_2, output_channels, gains);
    for (uint32_t side = 0; side < output_channels; side++)
        gains[side] *= volume / SAMPLER_FULL_SCALE;
}

static void sampler_mix_channel(AdspSampler *sampler, SamplerChannel *channel, float *mix, uint32_t output_channels) {
    enum SamplerFormat format = sampler_read_cell(sampler, channel, SAMPLER_FORMAT);
    uint32_t rate_hz = sampler_read_cell(sampler, channel, SAMPLER_RATE) * SAMPLER_RATE_UNIT_HZ;
    uint32_t sample_bytes = sampler_get_sample_bytes(format);
    bool is_stereo = sampler_read_cell(sampler, channel, SAMPLER_CHANNEL_COUNT) > 1;
    uint32_t frame_bytes = is_stereo ? sample_bytes * 2 : sample_bytes;
    uint32_t prefetch_bytes = rate_hz * SAMPLER_PREFETCH_MS / 1000 * frame_bytes;
    uint32_t position = 0;
    float gains[ADSP_MAX_CHANNELS];

    sampler_fill_fifo(sampler, channel, MIN(prefetch_bytes, SAMPLER_FIFO_BYTES));
    sampler_get_gains(sampler, channel, output_channels, gains);

    for (size_t i = 0; i < ADSP_SAMPLER_BLOCK_SAMPLES; i++) {
        float fraction;

        channel->phase += rate_hz;
        while (channel->phase >= ADSP_SAMPLER_RATE_HZ) {
            channel->phase -= ADSP_SAMPLER_RATE_HZ;
            memcpy(channel->previous, channel->current, sizeof(channel->previous));
            if (position + frame_bytes > channel->fifo_bytes) {
                memset(channel->current, 0, sizeof(channel->current));
                continue;
            }
            sampler_decode_frame(channel, format, channel->fifo + position, is_stereo, output_channels);
            position += frame_bytes;
        }
        fraction = channel->phase / (float) ADSP_SAMPLER_RATE_HZ;
        for (uint32_t side = 0; side < output_channels; side++) {
            int16_t previous = channel->previous[side];

            *mix++ += (previous + (channel->current[side] - previous) * fraction) * gains[side];
        }
    }

    channel->fifo_bytes -= position;
    memmove(channel->fifo, channel->fifo + position, channel->fifo_bytes);
}

void adsp_sampler_mix(AdspSampler *sampler, float *mix, uint32_t output_channels) {
    bool has_request = false;

    for (size_t i = 0; i < ARRAY_SIZE(sampler->channels); i++) {
        SamplerChannel *channel = &sampler->channels[i];

        if (!sampler_read_cell(sampler, channel, SAMPLER_ACTIVE))
            continue;
        if (adsp_read16(sampler->dsp, channel->settings + SAMPLER_RESTART))
            sampler_restart_channel(sampler, channel);
        if (sampler_get_sample_bytes(sampler_read_cell(sampler, channel, SAMPLER_FORMAT)))
            sampler_mix_channel(sampler, channel, mix, output_channels);
        has_request |= sampler_read_cell(sampler, channel, SAMPLER_REQUEST) != 0;
    }

    if (has_request) {
        adsp_write16(sampler->dsp, sampler->cells->request_flag_cell, 1);
        adsp_write16(sampler->dsp, sampler->cells->interrupt_reason_cell, SAMPLER_INTERRUPT_REQUEST);
        qemu_irq_pulse(sampler->dsp->irqs[ADSP_IRQ_INT0]);
    }
}

AdspSampler *adsp_sampler_new(QcomAdsp *dsp) {
    AdspSampler *sampler = g_new0(AdspSampler, 1);

    sampler->dsp = dsp;
    return sampler;
}

void adsp_sampler_free(AdspSampler *sampler) {
    g_free(sampler);
}

void adsp_sampler_configure(AdspSampler *sampler, const AdspSamplerCells *cells) {
    sampler->cells = cells;
    for (size_t i = 0; i < ARRAY_SIZE(sampler->channels); i++) {
        sampler->channels[i] = (SamplerChannel) {
            .cells = cells->channel_addrs[i],
            .settings = cells->settings_addr + i * SAMPLER_SETTINGS_BYTES,
        };
    }
}
