/* SPDX-License-Identifier: GPL-2.0-or-later */
#include "qemu/osdep.h"

#include <neaacdec.h>

#include "qemu/bitops.h"
#include "qemu/bswap.h"

#include "stream-decoder.h"
#include "tone.h"

/* The size that the DSP expects of a raw frame and the largest one it takes from a header. */
#define AAC_RAW_FRAME_BYTES 0x600
#define AAC_MAX_SIZED_FRAME_BYTES 0x601
#define AAC_MAX_ADTS_FRAME_BYTES 0x60E
/* The DSP starts a frame only when the buffer has this much after it. */
#define AAC_EXTRA_INPUT_BYTES 2
#define AAC_SIZED_HEADER_BYTES 4
#define AAC_SIZED_HEADER_SYNC 0xFFFF
#define AAC_MAX_RATE_INDEX 11
#define AAC_FRAME_SAMPLES 1024

/* ISO/IEC 13818-7 6.2: the sizes of the ADTS header and of its checksum. */
#define AAC_ADTS_HEADER_BYTES 7
#define AAC_ADTS_CHECKSUM_BYTES 2
#define AAC_ADTS_MIN_INPUT_BYTES 12

typedef struct AacDecoder AacDecoder;
typedef struct AacPacket AacPacket;

/* @handle is NULL until the first frame and after a change of @config. */
struct AacDecoder {
    AdspStreamDecoder parent;
    NeAACDecHandle handle;
    AdspAacConfig config;
};

/* A frame without its header. The size of a raw frame is only an upper limit. */
struct AacPacket {
    size_t offset;
    size_t size;
};

static void aac_close(AacDecoder *decoder) {
    if (decoder->handle)
        NeAACDecClose(decoder->handle);
    decoder->handle = NULL;
}

static void aac_decoder_free(AdspStreamDecoder *parent) {
    AacDecoder *decoder = container_of(parent, AacDecoder, parent);

    aac_close(decoder);
    g_free(decoder);
}

/* ISO/IEC 14496-3 1.6.2.1: AudioSpecificConfig with frames of 1024 samples. */
static size_t aac_encode_config(const AdspAacConfig *config, uint8_t data[4]) {
    bool is_resilient = config->object_type >= ER_LC;
    uint32_t value = 0;

    value = deposit32(value, 27, 5, config->object_type);
    value = deposit32(value, 23, 4, config->rate_index);
    value = deposit32(value, 19, 4, config->channels);
    if (is_resilient) {
        value = deposit32(value, 16, 1, 1);
        value = deposit32(value, 15, 1, config->has_resilient_sections);
        value = deposit32(value, 14, 1, config->has_resilient_scalefactors);
        value = deposit32(value, 13, 1, config->has_resilient_spectrum);
    }
    stl_be_p(data, value);
    return is_resilient ? 3 : 2;
}

static bool aac_has_same_codec(const AdspAacConfig *a, const AdspAacConfig *b) {
    return a->object_type == b->object_type &&
        a->rate_index == b->rate_index &&
        a->channels == b->channels &&
        a->has_resilient_sections == b->has_resilient_sections &&
        a->has_resilient_scalefactors == b->has_resilient_scalefactors &&
        a->has_resilient_spectrum == b->has_resilient_spectrum &&
        a->has_upsampling == b->has_upsampling;
}

static bool aac_open(AacDecoder *decoder, const AdspAacConfig *config) {
    NeAACDecConfigurationPtr options;
    unsigned long sample_rate_hz;
    unsigned char channels;
    uint8_t data[4];
    size_t size;

    if (decoder->handle && aac_has_same_codec(&decoder->config, config))
        return true;

    aac_close(decoder);
    decoder->config = *config;
    decoder->handle = NeAACDecOpen();
    if (!decoder->handle)
        return false;
    options = NeAACDecGetCurrentConfiguration(decoder->handle);
    options->outputFormat = FAAD_FMT_16BIT;
    options->dontUpSampleImplicitSBR = !config->has_upsampling;
    NeAACDecSetConfiguration(decoder->handle, options);

    size = aac_encode_config(config, data);
    if (NeAACDecInit2(decoder->handle, data, size, &sample_rate_hz, &channels) >= 0)
        return true;
    aac_close(decoder);
    return false;
}

/* The DSP goes on from the field of the header that it does not accept. */
static enum AdspStreamStatus aac_reject_header(AdspStreamFrame *frame, size_t consumed_bytes, uint16_t error) {
    frame->consumed_bytes = consumed_bytes;
    frame->errors = error;
    return ADSP_STREAM_SKIPPED;
}

static enum AdspStreamStatus aac_starve(AdspStreamFrame *frame, uint16_t error) {
    frame->errors = error;
    return ADSP_STREAM_STARVED;
}

/* Replaces the fields of @config that the header has. */
static enum AdspStreamStatus aac_find_adts_packet(
    const uint8_t *data,
    size_t size,
    AdspAacConfig *config,
    AdspStreamFrame *frame,
    AacPacket *packet
) {
    size_t offset = adsp_stream_find_sync(data, size);
    uint64_t header;
    size_t header_bytes;
    size_t frame_bytes;

    if (offset == size)
        return aac_reject_header(frame, size, ADSP_STREAM_ERROR_NO_SYNC);
    if (size - offset < AAC_ADTS_MIN_INPUT_BYTES)
        return aac_starve(frame, ADSP_STREAM_ERROR_SHORT_HEADER);

    header = ldq_be_p(data + offset);
    config->object_type = extract64(header, 46, 2) + 1;
    config->rate_index = extract64(header, 42, 4);
    config->channels = extract64(header, 38, 3);
    header_bytes = AAC_ADTS_HEADER_BYTES + (extract64(header, 48, 1) ? 0 : AAC_ADTS_CHECKSUM_BYTES);
    frame_bytes = extract64(header, 21, 13);

    if (extract64(header, 49, 2))
        return aac_reject_header(frame, offset + 2, ADSP_STREAM_ERROR_LAYER);
    if (config->object_type != LC)
        return aac_reject_header(frame, offset + 3, ADSP_STREAM_ERROR_PROFILE);
    if (config->rate_index > AAC_MAX_RATE_INDEX)
        return aac_reject_header(frame, offset + 3, ADSP_STREAM_ERROR_SAMPLE_RATE);
    if (frame_bytes > AAC_MAX_ADTS_FRAME_BYTES)
        return aac_reject_header(frame, offset + 6, ADSP_STREAM_ERROR_NO_SYNC);
    if (frame_bytes < header_bytes)
        return aac_reject_header(frame, offset + header_bytes, ADSP_STREAM_ERROR_SHORT_HEADER);

    packet->offset = offset + header_bytes;
    packet->size = frame_bytes - header_bytes;
    return ADSP_STREAM_FRAME;
}

static enum AdspStreamStatus aac_find_sized_packet(
    const uint8_t *data,
    size_t size,
    AdspStreamFrame *frame,
    AacPacket *packet
) {
    for (size_t offset = 0; offset + AAC_SIZED_HEADER_BYTES <= size; offset++) {
        size_t frame_bytes = lduw_be_p(data + offset + 2);

        if (lduw_be_p(data + offset) == AAC_SIZED_HEADER_SYNC && frame_bytes <= AAC_MAX_SIZED_FRAME_BYTES) {
            packet->offset = offset + AAC_SIZED_HEADER_BYTES;
            packet->size = frame_bytes;
            return ADSP_STREAM_FRAME;
        }
    }
    return aac_starve(frame, ADSP_STREAM_ERROR_NO_SYNC);
}

/* FAAD2 returns the samples of the first frame of a stream, but reports their number as 0. */
static size_t aac_get_frame_samples(const NeAACDecFrameInfo *info) {
    bool is_upsampled = info->sbr == SBR_UPSAMPLED || info->sbr == NO_SBR_UPSAMPLED;

    return is_upsampled ? 2 * AAC_FRAME_SAMPLES : AAC_FRAME_SAMPLES;
}

static enum AdspStreamStatus aac_decode_packet(
    AacDecoder *decoder,
    const uint8_t *data,
    size_t size,
    AdspStreamFrame *frame
) {
    NeAACDecFrameInfo info;
    const int16_t *samples = NeAACDecDecode(decoder->handle, &info, (unsigned char *) data, size);

    frame->consumed_bytes = MAX(info.bytesconsumed, 1);
    /* FAAD2 returns no samples and no error for a frame without channels. */
    if (info.error || !samples) {
        frame->errors = ADSP_STREAM_ERROR_SYNTAX;
        return ADSP_STREAM_SKIPPED;
    }
    if (info.channels > ADSP_MAX_CHANNELS) {
        frame->errors = ADSP_STREAM_ERROR_CHANNELS;
        return ADSP_STREAM_SKIPPED;
    }

    frame->samples = samples;
    frame->sample_count = aac_get_frame_samples(&info);
    frame->sample_rate_hz = info.samplerate;
    frame->channels = info.channels;
    return ADSP_STREAM_FRAME;
}

static enum AdspStreamStatus aac_decoder_decode(
    AdspStreamDecoder *parent,
    const AdspAacConfig *cell_config,
    const uint8_t *data,
    size_t size,
    AdspStreamFrame *frame
) {
    AacDecoder *decoder = container_of(parent, AacDecoder, parent);
    AdspAacConfig config = *cell_config;
    AacPacket packet = { .size = AAC_RAW_FRAME_BYTES };
    enum AdspStreamStatus status = ADSP_STREAM_FRAME;

    if (!size)
        return aac_starve(frame, ADSP_STREAM_ERROR_EMPTY);
    if (config.format == ADSP_AAC_ADTS) {
        status = aac_find_adts_packet(data, size, &config, frame, &packet);
    } else if (config.format == ADSP_AAC_SIZED) {
        status = aac_find_sized_packet(data, size, frame, &packet);
    }
    if (status != ADSP_STREAM_FRAME)
        return status;
    if (size - packet.offset < packet.size + AAC_EXTRA_INPUT_BYTES)
        return aac_starve(frame, ADSP_STREAM_ERROR_SHORT_FRAME);
    if ((config.object_type != LC && config.object_type != ER_LC) || !aac_open(decoder, &config))
        return aac_starve(frame, ADSP_STREAM_ERROR_OBJECT_TYPE);

    frame->rate_index = config.rate_index;
    status = aac_decode_packet(decoder, data + packet.offset, packet.size, frame);
    if (config.format != ADSP_AAC_RAW && status == ADSP_STREAM_FRAME)
        frame->consumed_bytes = packet.size;
    frame->consumed_bytes += packet.offset;
    return status;
}

static const AdspStreamDecoderOps AAC_DECODER_OPS = {
    .free = aac_decoder_free,
    .decode = aac_decoder_decode,
};

AdspStreamDecoder *adsp_aac_decoder_new(void) {
    AacDecoder *decoder = g_new0(AacDecoder, 1);

    decoder->parent.ops = &AAC_DECODER_OPS;
    return &decoder->parent;
}
