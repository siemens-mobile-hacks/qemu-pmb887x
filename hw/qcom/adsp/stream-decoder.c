/* SPDX-License-Identifier: GPL-2.0-or-later */
#include "qemu/osdep.h"

#include "stream-decoder.h"

AdspStreamDecoder *adsp_stream_decoder_new(enum AdspCodec codec) {
    switch (codec) {
#ifdef CONFIG_FAAD2
        case ADSP_CODEC_AAC:
            return adsp_aac_decoder_new();
#endif
#ifdef CONFIG_MPG123
        case ADSP_CODEC_MP3:
            return adsp_mp3_decoder_new();
#endif
        default:
            return NULL;
    }
}

size_t adsp_stream_find_sync(const uint8_t *data, size_t size) {
    for (size_t offset = 0; offset + 1 < size; offset++) {
        if (data[offset] == 0xFF && (data[offset + 1] & 0xF0) == 0xF0)
            return offset;
    }
    return size;
}
