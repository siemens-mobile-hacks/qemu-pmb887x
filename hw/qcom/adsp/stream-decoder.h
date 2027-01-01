/* SPDX-License-Identifier: GPL-2.0-or-later */
#pragma once

#include "qemu/bitops.h"

enum AdspCodec {
    ADSP_CODEC_NONE,
    ADSP_CODEC_MP3,
    ADSP_CODEC_AAC,
};

/* How the ARM packs the AAC frames, the values of its format cell. */
enum AdspAacFormat {
    ADSP_AAC_RAW = 0,
    /* FFFF and the size of the frame in bytes precede each frame. */
    ADSP_AAC_SIZED = 1,
    ADSP_AAC_ADTS = 0xFFFF,
};

/* The bits that the programs add to their error cell. */
enum AdspStreamError {
    ADSP_STREAM_ERROR_LAYER = BIT(0),
    ADSP_STREAM_ERROR_PROFILE = BIT(1),
    ADSP_STREAM_ERROR_SAMPLE_RATE = BIT(2),
    ADSP_STREAM_ERROR_SYNTAX = BIT(3),
    ADSP_STREAM_ERROR_CHANNELS = BIT(4),
    ADSP_STREAM_ERROR_EMPTY = BIT(7),
    ADSP_STREAM_ERROR_OBJECT_TYPE = BIT(8),
    ADSP_STREAM_ERROR_NO_SYNC = BIT(10),
    ADSP_STREAM_ERROR_SHORT_HEADER = BIT(12),
    ADSP_STREAM_ERROR_SHORT_FRAME = BIT(13),
};

enum AdspStreamStatus {
    ADSP_STREAM_FRAME,
    /* The decoder skipped some data and can go on. */
    ADSP_STREAM_SKIPPED,
    /* The decoder needs more data and took none. */
    ADSP_STREAM_STARVED,
};

typedef struct AdspAacConfig AdspAacConfig;
typedef struct AdspStreamDecoder AdspStreamDecoder;
typedef struct AdspStreamDecoderOps AdspStreamDecoderOps;
typedef struct AdspStreamFrame AdspStreamFrame;

/* The object type and the index of the rate have the codes of ISO/IEC 14496-3. */
struct AdspAacConfig {
    enum AdspAacFormat format;
    uint8_t object_type;
    uint8_t rate_index;
    uint8_t channels;
    bool has_resilient_sections;
    bool has_resilient_scalefactors;
    bool has_resilient_spectrum;
    /* The output has twice the sample rate of a stream of 24 kHz or less. */
    bool has_upsampling;
};

/*
 * The result of a call of the decoder. The samples of all channels are interleaved and stay valid until the next call.
 * @rate_index is the one of the AAC stream.
 */
struct AdspStreamFrame {
    size_t consumed_bytes;
    uint16_t errors;
    const int16_t *samples;
    size_t sample_count;
    uint32_t sample_rate_hz;
    uint8_t channels;
    uint8_t rate_index;
};

struct AdspStreamDecoderOps {
    void (*free)(AdspStreamDecoder *decoder);
    /* Takes at most one frame from the start of @data. Only AAC uses @config. */
    enum AdspStreamStatus (*decode)(
        AdspStreamDecoder *decoder,
        const AdspAacConfig *config,
        const uint8_t *data,
        size_t size,
        AdspStreamFrame *frame
    );
};

struct AdspStreamDecoder {
    const AdspStreamDecoderOps *ops;
};

/* Returns NULL when this build has no decoder for @codec. */
AdspStreamDecoder *adsp_stream_decoder_new(enum AdspCodec codec);

AdspStreamDecoder *adsp_aac_decoder_new(void);
AdspStreamDecoder *adsp_mp3_decoder_new(void);

/*
 * Finds the 12 set bits that start an MP3 or ADTS header, on a byte boundary. Returns @size when @data does not have
 * them.
 */
size_t adsp_stream_find_sync(const uint8_t *data, size_t size);
