/* SPDX-License-Identifier: GPL-2.0-or-later */
#include "qemu/osdep.h"

#include <mpg123.h>

#include "qemu/bitops.h"
#include "qemu/bswap.h"

#include "stream-decoder.h"

#define MP3_HEADER_BYTES 4
/* The DSP looks at a header only when the buffer has this much from its start. */
#define MP3_MIN_INPUT_BYTES 36
#define MP3_LAYER_3 1
#define MP3_BITRATE_FREE 0
#define MP3_BITRATE_RESERVED 15
#define MP3_SAMPLE_RATE_RESERVED 3
#define MP3_FLAGS (MPG123_QUIET | MPG123_NO_READAHEAD | MPG123_IGNORE_INFOFRAME)

typedef struct Mp3Decoder Mp3Decoder;
typedef struct Mp3Header Mp3Header;

struct Mp3Decoder {
    AdspStreamDecoder parent;
    mpg123_handle *handle;
};

/* ISO/IEC 11172-3 2.4.1.3; MPEG-2 is the extension to the lower sample rates. */
struct Mp3Header {
    bool is_mpeg2;
    uint8_t layer;
    uint8_t bitrate_index;
    uint8_t rate_index;
    bool has_padding;
};

static void mp3_decoder_free(AdspStreamDecoder *parent) {
    Mp3Decoder *decoder = container_of(parent, Mp3Decoder, parent);

    mpg123_delete(decoder->handle);
    g_free(decoder);
}

static void mp3_decode_header(const uint8_t *data, Mp3Header *header) {
    uint32_t value = ldl_be_p(data);

    *header = (Mp3Header) {
        .is_mpeg2 = !extract32(value, 19, 1),
        .layer = extract32(value, 17, 2),
        .bitrate_index = extract32(value, 12, 4),
        .rate_index = extract32(value, 10, 2),
        .has_padding = extract32(value, 9, 1),
    };
}

static uint16_t mp3_validate_header(const Mp3Header *header) {
    if (header->layer != MP3_LAYER_3)
        return ADSP_STREAM_ERROR_LAYER;
    if (header->bitrate_index == MP3_BITRATE_FREE || header->bitrate_index == MP3_BITRATE_RESERVED)
        return ADSP_STREAM_ERROR_PROFILE;
    if (header->rate_index == MP3_SAMPLE_RATE_RESERVED)
        return ADSP_STREAM_ERROR_SAMPLE_RATE;
    return 0;
}

static size_t mp3_get_frame_bytes(const Mp3Header *header) {
    static const uint16_t BITRATES_KBPS[2][MP3_BITRATE_RESERVED] = {
        { 0, 32, 40, 48, 56, 64, 80, 96, 112, 128, 160, 192, 224, 256, 320 },
        { 0, 8, 16, 24, 32, 40, 48, 56, 64, 80, 96, 112, 128, 144, 160 },
    };
    static const uint16_t SAMPLE_RATES_HZ[2][MP3_SAMPLE_RATE_RESERVED] = {
        { 44100, 48000, 32000 },
        { 22050, 24000, 16000 },
    };
    uint32_t frame_samples = header->is_mpeg2 ? 576 : 1152;
    uint32_t bitrate_bps = BITRATES_KBPS[header->is_mpeg2][header->bitrate_index] * 1000;
    uint32_t sample_rate_hz = SAMPLE_RATES_HZ[header->is_mpeg2][header->rate_index];

    return frame_samples / 8 * bitrate_bps / sample_rate_hz + header->has_padding;
}

static bool mp3_decode_frame(Mp3Decoder *decoder, const uint8_t *data, size_t size, AdspStreamFrame *frame) {
    unsigned char *samples = NULL;
    size_t sample_bytes = 0;
    long sample_rate_hz;
    int channels;
    int encoding;
    int result;

    if (mpg123_feed(decoder->handle, data, size) != MPG123_OK)
        return false;
    do {
        result = mpg123_decode_frame(decoder->handle, NULL, &samples, &sample_bytes);
    } while (result == MPG123_NEW_FORMAT);
    if (result != MPG123_OK || !sample_bytes)
        return false;
    if (mpg123_getformat(decoder->handle, &sample_rate_hz, &channels, &encoding) != MPG123_OK)
        return false;

    frame->samples = (const int16_t *) samples;
    frame->sample_count = sample_bytes / sizeof(int16_t) / channels;
    frame->sample_rate_hz = sample_rate_hz;
    frame->channels = channels;
    return true;
}

static enum AdspStreamStatus mp3_decoder_decode(
    AdspStreamDecoder *parent,
    const AdspAacConfig *_config,
    const uint8_t *data,
    size_t size,
    AdspStreamFrame *frame
) {
    Mp3Decoder *decoder = container_of(parent, Mp3Decoder, parent);
    size_t offset = adsp_stream_find_sync(data, size);
    size_t frame_bytes;
    Mp3Header header;

    if (!size)
        return ADSP_STREAM_STARVED;
    if (offset == size) {
        frame->consumed_bytes = size;
        return ADSP_STREAM_SKIPPED;
    }
    if (size - offset < MP3_MIN_INPUT_BYTES)
        return ADSP_STREAM_STARVED;

    mp3_decode_header(data + offset, &header);
    frame->errors = mp3_validate_header(&header);
    if (frame->errors) {
        frame->consumed_bytes = offset + MP3_HEADER_BYTES;
        return ADSP_STREAM_SKIPPED;
    }

    frame_bytes = mp3_get_frame_bytes(&header);
    if (size - offset < frame_bytes)
        return ADSP_STREAM_STARVED;
    frame->consumed_bytes = offset + frame_bytes;
    return mp3_decode_frame(decoder, data + offset, frame_bytes, frame) ? ADSP_STREAM_FRAME : ADSP_STREAM_SKIPPED;
}

static const AdspStreamDecoderOps MP3_DECODER_OPS = {
    .free = mp3_decoder_free,
    .decode = mp3_decoder_decode,
};

static bool mp3_configure_handle(mpg123_handle *handle) {
    const long *rates;
    size_t rate_count;

    mpg123_rates(&rates, &rate_count);
    mpg123_format_none(handle);
    for (size_t i = 0; i < rate_count; i++)
        mpg123_format(handle, rates[i], MPG123_MONO | MPG123_STEREO, MPG123_ENC_SIGNED_16);
    mpg123_param(handle, MPG123_ADD_FLAGS, MP3_FLAGS, 0);
    mpg123_param(handle, MPG123_REMOVE_FLAGS, MPG123_GAPLESS, 0);
    return mpg123_open_feed(handle) == MPG123_OK;
}

AdspStreamDecoder *adsp_mp3_decoder_new(void) {
    mpg123_handle *handle = mpg123_new(NULL, NULL);
    Mp3Decoder *decoder;

    if (!handle)
        return NULL;
    if (!mp3_configure_handle(handle)) {
        mpg123_delete(handle);
        return NULL;
    }

    decoder = g_new0(Mp3Decoder, 1);
    decoder->parent.ops = &MP3_DECODER_OPS;
    decoder->handle = handle;
    return &decoder->parent;
}
