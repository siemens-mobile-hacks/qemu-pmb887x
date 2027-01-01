/* SPDX-License-Identifier: GPL-2.0-or-later */
#include "qemu/osdep.h"

#include <math.h>

#include "hw/core/irq.h"
#include "qemu/bswap.h"
#include "system/address-spaces.h"
#include "system/memory.h"

#include "adpcm.h"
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
#define SAMPLER_ADPCM_BLOCK_SAMPLES 0x0E
#define SAMPLER_RATE 0x10
#define SAMPLER_CHANNEL_COUNT 0x12

/* The cells of the settings of a channel. */
#define SAMPLER_SETTINGS_BYTES 0x06
#define SAMPLER_VOLUME 0x00
#define SAMPLER_PAN 0x02
#define SAMPLER_RESTART 0x04

#define SAMPLER_INTERRUPT_REQUEST 0x0311

/* One mode for all channels. No channel plays in a negative mode. */
enum SamplerMode {
    SAMPLER_MODE_IMA_ADPCM = 0,
    SAMPLER_MODE_YAMAHA_ADPCM = 1,
    SAMPLER_MODE_PCM = 2,
};

enum SamplerFormat {
    SAMPLER_FORMAT_IMA_ADPCM = 0x0A,
    SAMPLER_FORMAT_SIGNED_16BIT = 0x0B,
    SAMPLER_FORMAT_OFFSET_16BIT = 0x0C,
    SAMPLER_FORMAT_YAMAHA_ADPCM = 0x0D,
    SAMPLER_FORMAT_SIGNED_8BIT = 0x0E,
    SAMPLER_FORMAT_OFFSET_8BIT = 0x0F,
};

/* The first sample of an IMA ADPCM block is in its header. */
typedef struct AdpcmBlockHeader AdpcmBlockHeader;

struct QEMU_PACKED AdpcmBlockHeader {
    uint16_t first_sample;
    uint8_t step_index;
    uint8_t reserved;
};

_Static_assert(sizeof(AdpcmBlockHeader) == 4, "AdpcmBlockHeader layout");

typedef struct SamplerChannel SamplerChannel;

struct SamplerChannel {
    uint32_t cells;
    uint32_t settings;
    uint8_t fifo[SAMPLER_FIFO_BYTES];
    uint32_t fifo_bytes;
    uint32_t fifo_position;
    uint32_t taken_words;
    uint32_t phase;
    int16_t previous[ADSP_MAX_CHANNELS];
    int16_t current[ADSP_MAX_CHANNELS];
    AdpcmDecoder adpcm;
    int32_t adpcm_samples_left;
    uint8_t adpcm_codes;
    bool is_high_code_next;
};

struct AdspSampler {
    QcomAdsp *dsp;
    const AdspSamplerCells *cells;
    SamplerChannel channels[ADSP_SAMPLER_CHANNELS];
};

static uint16_t sampler_read_cell(AdspSampler *sampler, SamplerChannel *channel, uint32_t cell) {
    return adsp_read16(sampler->dsp, channel->cells + cell);
}

static int16_t sampler_get_mode(AdspSampler *sampler) {
    return adsp_read16(sampler->dsp, sampler->cells->mode_cell);
}

/* The mode selects the decoder, the format of the channel only its variant. */
static enum SamplerFormat sampler_get_format(AdspSampler *sampler, SamplerChannel *channel) {
    enum SamplerFormat format = sampler_read_cell(sampler, channel, SAMPLER_FORMAT);
    int16_t mode = sampler_get_mode(sampler);

    if (mode == SAMPLER_MODE_IMA_ADPCM || sampler->cells->has_only_ima_adpcm)
        return SAMPLER_FORMAT_IMA_ADPCM;
    if (format == SAMPLER_FORMAT_SIGNED_8BIT || format == SAMPLER_FORMAT_OFFSET_8BIT)
        return format;
    if (mode == SAMPLER_MODE_YAMAHA_ADPCM)
        return SAMPLER_FORMAT_YAMAHA_ADPCM;
    return format == SAMPLER_FORMAT_OFFSET_16BIT ? format : SAMPLER_FORMAT_SIGNED_16BIT;
}

static uint32_t sampler_get_sample_bits(enum SamplerFormat format) {
    switch (format) {
        case SAMPLER_FORMAT_SIGNED_16BIT:
        case SAMPLER_FORMAT_OFFSET_16BIT:
            return 16;
        case SAMPLER_FORMAT_SIGNED_8BIT:
        case SAMPLER_FORMAT_OFFSET_8BIT:
            return 8;
        case SAMPLER_FORMAT_IMA_ADPCM:
        case SAMPLER_FORMAT_YAMAHA_ADPCM:
            return 4;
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
    channel->fifo_bytes = 0;
    channel->fifo_position = 0;
    channel->taken_words = 0;
    channel->phase = 0;
    memset(channel->previous, 0, sizeof(channel->previous));
    memset(channel->current, 0, sizeof(channel->current));
    adpcm_start_yamaha_stream(&channel->adpcm);
    channel->adpcm_samples_left = 0;
    channel->is_high_code_next = false;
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

static const uint8_t *sampler_take_bytes(SamplerChannel *channel, uint32_t size) {
    const uint8_t *data = channel->fifo + channel->fifo_position;

    if (channel->fifo_position + size > channel->fifo_bytes)
        return NULL;
    channel->fifo_position += size;
    return data;
}

static bool sampler_start_adpcm_block(AdspSampler *sampler, SamplerChannel *channel) {
    const AdpcmBlockHeader *header = (const AdpcmBlockHeader *) sampler_take_bytes(channel, sizeof(*header));

    if (!header)
        return false;
    adpcm_start_ima_block(&channel->adpcm, le16_to_cpu(header->first_sample), header->step_index);
    channel->adpcm_samples_left = sampler_read_cell(sampler, channel, SAMPLER_ADPCM_BLOCK_SAMPLES) - 1;
    return true;
}

/* The first sample of a byte is in its low half. */
static bool sampler_take_adpcm_code(SamplerChannel *channel, uint8_t *code) {
    if (channel->is_high_code_next) {
        *code = channel->adpcm_codes >> 4;
    } else {
        const uint8_t *data = sampler_take_bytes(channel, 1);

        if (!data)
            return false;
        channel->adpcm_codes = *data;
        *code = *data & 0xF;
    }
    channel->is_high_code_next = !channel->is_high_code_next;
    return true;
}

static bool sampler_decode_adpcm(AdspSampler *sampler, SamplerChannel *channel, enum SamplerFormat format) {
    uint8_t code;

    if (format == SAMPLER_FORMAT_YAMAHA_ADPCM) {
        if (!sampler_take_adpcm_code(channel, &code))
            return false;
        adpcm_decode_yamaha(&channel->adpcm, code);
        return true;
    }
    if (channel->adpcm_samples_left <= 0)
        return sampler_start_adpcm_block(sampler, channel);
    if (!sampler_take_adpcm_code(channel, &code))
        return false;
    adpcm_decode_ima(&channel->adpcm, code);
    channel->adpcm_samples_left--;
    return true;
}

/* ADPCM is always mono. */
static bool sampler_decode_frame(
    AdspSampler *sampler,
    SamplerChannel *channel,
    enum SamplerFormat format,
    bool is_stereo,
    uint32_t output_channels
) {
    uint32_t sample_bytes = sampler_get_sample_bits(format) / 8;
    int16_t left;
    int16_t right;

    if (sample_bytes) {
        const uint8_t *data = sampler_take_bytes(channel, is_stereo ? sample_bytes * 2 : sample_bytes);

        if (!data)
            return false;
        left = sampler_decode_sample(format, data);
        right = is_stereo ? sampler_decode_sample(format, data + sample_bytes) : left;
    } else {
        if (!sampler_decode_adpcm(sampler, channel, format))
            return false;
        left = channel->adpcm.sample;
        right = left;
    }

    channel->current[0] = output_channels == 1 ? (left + right) / 2 : left;
    channel->current[1] = right;
    return true;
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
    enum SamplerFormat format = sampler_get_format(sampler, channel);
    uint32_t rate_hz = sampler_read_cell(sampler, channel, SAMPLER_RATE) * SAMPLER_RATE_UNIT_HZ;
    uint32_t sample_bits = sampler_get_sample_bits(format);
    bool is_stereo = sampler_read_cell(sampler, channel, SAMPLER_CHANNEL_COUNT) > 1;
    uint32_t frame_bits = is_stereo ? sample_bits * 2 : sample_bits;
    uint32_t prefetch_bytes = rate_hz * SAMPLER_PREFETCH_MS / 1000 * frame_bits / 8;
    float gains[ADSP_MAX_CHANNELS];

    sampler_fill_fifo(sampler, channel, MIN(prefetch_bytes, SAMPLER_FIFO_BYTES));
    sampler_get_gains(sampler, channel, output_channels, gains);

    for (size_t i = 0; i < ADSP_SAMPLER_BLOCK_SAMPLES; i++) {
        float fraction;

        channel->phase += rate_hz;
        while (channel->phase >= ADSP_SAMPLER_RATE_HZ) {
            channel->phase -= ADSP_SAMPLER_RATE_HZ;
            memcpy(channel->previous, channel->current, sizeof(channel->previous));
            if (!sampler_decode_frame(sampler, channel, format, is_stereo, output_channels))
                memset(channel->current, 0, sizeof(channel->current));
        }
        fraction = channel->phase / (float) ADSP_SAMPLER_RATE_HZ;
        for (uint32_t side = 0; side < output_channels; side++) {
            int16_t previous = channel->previous[side];

            *mix++ += (previous + (channel->current[side] - previous) * fraction) * gains[side];
        }
    }

    channel->fifo_bytes -= channel->fifo_position;
    memmove(channel->fifo, channel->fifo + channel->fifo_position, channel->fifo_bytes);
    channel->fifo_position = 0;
}

void adsp_sampler_mix(AdspSampler *sampler, float *mix, uint32_t output_channels) {
    bool has_request = false;

    if (sampler_get_mode(sampler) < 0)
        return;
    for (size_t i = 0; i < ARRAY_SIZE(sampler->channels); i++) {
        SamplerChannel *channel = &sampler->channels[i];

        if (!sampler_read_cell(sampler, channel, SAMPLER_ACTIVE))
            continue;
        if (adsp_read16(sampler->dsp, channel->settings + SAMPLER_RESTART))
            sampler_restart_channel(sampler, channel);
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
