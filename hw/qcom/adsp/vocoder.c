/* SPDX-License-Identifier: GPL-2.0-or-later */
#include "qemu/osdep.h"

#ifdef CONFIG_AMRNB
#include <opencore-amrnb/interf_dec.h>
#include <opencore-amrnb/interf_enc.h>
#endif

#include "hw/gsm/gsm-amr.h"
#include "hw/gsm/gsm-tch.h"

#include "vocoder.h"

/* The mode of a full rate or enhanced full rate frame. */
#define VOCODER_ENCODED_SPEECH (1 << 0)
#define VOCODER_BAD_FRAME (1 << 1)

/* The mode of an adaptive multi rate frame. The encoder only makes speech frames, their type is 0. */
#define VOCODER_AMR_MODE 0x7
#define VOCODER_AMR_RX_TYPE 0xFF00
#define VOCODER_AMR_MODE_12_2 7

/* 46.031 6.1.1, 46.081 6.1.1: a frame with fewer errors in the SID code word is a valid SID frame. */
#define VOCODER_VALID_SID_ERRORS 2

/* RFC 4867 5.3: a frame in the storage format. */
#define VOCODER_STORED_BYTES 32
#define VOCODER_STORED_HEADER_BITS 8
#define VOCODER_STORED_TYPE_SHIFT 3
#define VOCODER_STORED_QUALITY (1 << 2)
#define VOCODER_STORED_MODE_BITS 3
#define VOCODER_STORED_SID_BITS (GSM_AMR_MESSAGE_BITS + 1 + VOCODER_STORED_MODE_BITS)

/* The types of the received frames that the decoder tells apart, all other ones have no usable data. */
enum VocoderAmrRxType {
    VOCODER_AMR_RX_SPEECH_GOOD = 0x0000,
    VOCODER_AMR_RX_SPEECH_DEGRADED = 0x0100,
    VOCODER_AMR_RX_SID_FIRST = 0x0400,
    VOCODER_AMR_RX_SID_UPDATE = 0x0500,
};

/* The types from VOCODER_STORED_SPEECH on are the codec modes. */
enum VocoderStoredType {
    VOCODER_STORED_SPEECH = 0,
    VOCODER_STORED_SID = 8,
    VOCODER_STORED_NO_DATA = 15,
};

/* 46.010 table 1.1: the bits of every parameter in a frame. */
static const uint8_t VOCODER_FR_PARAMETER_BITS[] = {
    6, 6, 5, 5, 4, 4, 3, 3,
    7, 2, 2, 6, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3,
    7, 2, 2, 6, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3,
    7, 2, 2, 6, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3,
    7, 2, 2, 6, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3,
};

static void vocoder_unpack_bytes(const uint8_t *bytes, size_t first_bit, uint8_t *bits, size_t count) {
    for (size_t i = 0; i < count; i++)
        bits[i] = (bytes[(first_bit + i) / 8] >> (7 - (first_bit + i) % 8)) & 1;
}

static void vocoder_pack_bytes(const uint8_t *bits, size_t count, uint8_t *bytes, size_t first_bit) {
    for (size_t i = 0; i < count; i++)
        bytes[(first_bit + i) / 8] |= bits[i] << (7 - (first_bit + i) % 8);
}

/* The ARM has the least significant bit of a parameter first, the frame of the codec has the most significant one. */
static void vocoder_reverse_fr_parameters(uint8_t bits[GSM_FR_SPEECH_BITS]) {
    uint8_t *parameter = bits;

    for (size_t i = 0; i < ARRAY_SIZE(VOCODER_FR_PARAMETER_BITS); i++) {
        size_t last = VOCODER_FR_PARAMETER_BITS[i] - 1;

        for (size_t j = 0; j < last - j; j++) {
            uint8_t bit = parameter[j];

            parameter[j] = parameter[last - j];
            parameter[last - j] = bit;
        }
        parameter += VOCODER_FR_PARAMETER_BITS[i];
    }
}

static void vocoder_start_fr(AdspVocoder *vocoder) {
    gsm_fr_encoder_init(&vocoder->fr_encoder);
    gsm_fr_decoder_init(&vocoder->fr_decoder);
}

static void vocoder_encode_fr(
    AdspVocoder *vocoder,
    uint8_t _amr_mode,
    const int16_t samples[ADSP_VOCODER_FRAME_SAMPLES],
    AdspVocoderFrame *frame
) {
    GSMFrFrame coded;
    uint8_t bits[GSM_FR_SPEECH_BITS];

    gsm_fr_encode(&vocoder->fr_encoder, samples, &coded);
    vocoder_unpack_bytes(coded.data, GSM_FR_SIGNATURE_BITS, bits, ARRAY_SIZE(bits));
    vocoder_reverse_fr_parameters(bits);

    frame->mode = VOCODER_ENCODED_SPEECH;
    for (size_t i = 0; i < ARRAY_SIZE(bits); i++)
        frame->words[i / 16] |= bits[i] << (i % 16);
}

static void vocoder_decode_lost_fr(AdspVocoder *vocoder, int16_t samples[ADSP_VOCODER_FRAME_SAMPLES]) {
    gsm_fr_decode_lost(&vocoder->fr_decoder, samples);
}

static void vocoder_decode_fr(
    AdspVocoder *vocoder,
    const AdspVocoderFrame *frame,
    int16_t samples[ADSP_VOCODER_FRAME_SAMPLES]
) {
    GSMFrFrame coded = { .data = { GSM_FR_SIGNATURE << GSM_FR_SIGNATURE_BITS } };
    uint8_t bits[GSM_FR_SPEECH_BITS];

    for (size_t i = 0; i < ARRAY_SIZE(bits); i++)
        bits[i] = (frame->words[i / 16] >> (i % 16)) & 1;
    if ((frame->mode & VOCODER_BAD_FRAME) || gsm_tch_fr_count_sid_errors(bits) < VOCODER_VALID_SID_ERRORS) {
        vocoder_decode_lost_fr(vocoder, samples);
        return;
    }

    vocoder_reverse_fr_parameters(bits);
    vocoder_pack_bytes(bits, ARRAY_SIZE(bits), coded.data, GSM_FR_SIGNATURE_BITS);
    gsm_fr_decode(&vocoder->fr_decoder, &coded, samples);
}

#ifdef CONFIG_AMRNB
static void vocoder_start_amr(AdspVocoder *vocoder) {
    vocoder->amr_encoder = Encoder_Interface_init(0);
    vocoder->amr_decoder = Decoder_Interface_init();
}

static void vocoder_stop_amr(AdspVocoder *vocoder) {
    Encoder_Interface_exit(vocoder->amr_encoder);
    Decoder_Interface_exit(vocoder->amr_decoder);
}

/* The ARM has the bits s(1), s(2) and so on, RFC 4867 stores them in the order of their importance. */
static void vocoder_encode_amr(
    AdspVocoder *vocoder,
    uint8_t amr_mode,
    const int16_t samples[ADSP_VOCODER_FRAME_SAMPLES],
    AdspVocoderFrame *frame
) {
    const uint8_t *order = gsm_amr_get_bit_order(amr_mode);
    size_t bits_count = gsm_amr_get_mode_bits(amr_mode);
    uint8_t stored[VOCODER_STORED_BYTES];
    uint8_t bits[GSM_AMR_FRAME_BITS_MAX];
    int16_t input[ADSP_VOCODER_FRAME_SAMPLES];

    /* The library changes its input. */
    memcpy(input, samples, sizeof(input));
    Encoder_Interface_Encode(vocoder->amr_encoder, amr_mode, input, stored, true);
    vocoder_unpack_bytes(stored, VOCODER_STORED_HEADER_BITS, bits, bits_count);

    frame->mode = amr_mode;
    for (size_t i = 0; i < bits_count; i++)
        frame->words[order[i] / 16] |= bits[i] << (15 - order[i] % 16);
}

static void vocoder_decode_stored(
    AdspVocoder *vocoder,
    enum VocoderStoredType type,
    const uint8_t *bits,
    size_t bits_count,
    int16_t samples[ADSP_VOCODER_FRAME_SAMPLES]
) {
    uint8_t stored[VOCODER_STORED_BYTES] = { (type << VOCODER_STORED_TYPE_SHIFT) | VOCODER_STORED_QUALITY };

    vocoder_pack_bytes(bits, bits_count, stored, VOCODER_STORED_HEADER_BITS);
    Decoder_Interface_Decode(vocoder->amr_decoder, stored, samples, 0);
}

static void vocoder_decode_lost_amr(AdspVocoder *vocoder, int16_t samples[ADSP_VOCODER_FRAME_SAMPLES]) {
    vocoder_decode_stored(vocoder, VOCODER_STORED_NO_DATA, NULL, 0, samples);
}

static void vocoder_decode_amr_speech(
    AdspVocoder *vocoder,
    uint8_t amr_mode,
    const uint8_t speech[GSM_AMR_FRAME_BITS_MAX],
    int16_t samples[ADSP_VOCODER_FRAME_SAMPLES]
) {
    const uint8_t *order = gsm_amr_get_bit_order(amr_mode);
    size_t bits_count = gsm_amr_get_mode_bits(amr_mode);
    uint8_t bits[GSM_AMR_FRAME_BITS_MAX];

    for (size_t i = 0; i < bits_count; i++)
        bits[i] = speech[order[i]];
    vocoder_decode_stored(vocoder, VOCODER_STORED_SPEECH + amr_mode, bits, bits_count, samples);
}

/* A stored SID frame has the comfort noise parameters, a bit that is set in an update, and the codec mode. */
static void vocoder_decode_amr_sid(
    AdspVocoder *vocoder,
    const uint8_t *message,
    bool is_update,
    uint8_t amr_mode,
    int16_t samples[ADSP_VOCODER_FRAME_SAMPLES]
) {
    uint8_t bits[VOCODER_STORED_SID_BITS] = { 0 };

    if (is_update)
        memcpy(bits, message, GSM_AMR_MESSAGE_BITS);
    bits[GSM_AMR_MESSAGE_BITS] = is_update;
    for (size_t i = 0; i < VOCODER_STORED_MODE_BITS; i++)
        bits[GSM_AMR_MESSAGE_BITS + 1 + i] = (amr_mode >> i) & 1;
    vocoder_decode_stored(vocoder, VOCODER_STORED_SID, bits, ARRAY_SIZE(bits), samples);
}

static void vocoder_get_frame_bits(const AdspVocoderFrame *frame, uint8_t bits[GSM_AMR_FRAME_BITS_MAX]) {
    for (size_t i = 0; i < GSM_AMR_FRAME_BITS_MAX; i++)
        bits[i] = (frame->words[i / 16] >> (15 - i % 16)) & 1;
}

static void vocoder_decode_amr(
    AdspVocoder *vocoder,
    const AdspVocoderFrame *frame,
    int16_t samples[ADSP_VOCODER_FRAME_SAMPLES]
) {
    uint8_t amr_mode = frame->mode & VOCODER_AMR_MODE;
    uint8_t bits[GSM_AMR_FRAME_BITS_MAX];

    vocoder_get_frame_bits(frame, bits);
    switch (frame->mode & VOCODER_AMR_RX_TYPE) {
        case VOCODER_AMR_RX_SPEECH_GOOD:
        case VOCODER_AMR_RX_SPEECH_DEGRADED:
            vocoder_decode_amr_speech(vocoder, amr_mode, bits, samples);
            break;
        case VOCODER_AMR_RX_SID_FIRST:
            vocoder_decode_amr_sid(vocoder, bits, false, amr_mode, samples);
            break;
        case VOCODER_AMR_RX_SID_UPDATE:
            vocoder_decode_amr_sid(vocoder, bits, true, amr_mode, samples);
            break;
        default:
            vocoder_decode_lost_amr(vocoder, samples);
            break;
    }
}

/* EFR codes speech like the AMR mode of 12.2 kbit/s. */
static void vocoder_encode_efr(
    AdspVocoder *vocoder,
    uint8_t _amr_mode,
    const int16_t samples[ADSP_VOCODER_FRAME_SAMPLES],
    AdspVocoderFrame *frame
) {
    vocoder_encode_amr(vocoder, VOCODER_AMR_MODE_12_2, samples, frame);
    frame->mode = VOCODER_ENCODED_SPEECH;
}

static void vocoder_decode_efr(
    AdspVocoder *vocoder,
    const AdspVocoderFrame *frame,
    int16_t samples[ADSP_VOCODER_FRAME_SAMPLES]
) {
    uint8_t bits[GSM_AMR_FRAME_BITS_MAX];

    vocoder_get_frame_bits(frame, bits);
    if ((frame->mode & VOCODER_BAD_FRAME) || gsm_tch_efr_count_sid_errors(bits) < VOCODER_VALID_SID_ERRORS) {
        vocoder_decode_lost_amr(vocoder, samples);
    } else {
        vocoder_decode_amr_speech(vocoder, VOCODER_AMR_MODE_12_2, bits, samples);
    }
}
#endif

static const AdspVocoderCodec VOCODER_CODECS[] = {
#ifdef CONFIG_AMRNB
    [ADSP_VOCODER_AMR] = {
        .start = vocoder_start_amr,
        .stop = vocoder_stop_amr,
        .encode = vocoder_encode_amr,
        .decode = vocoder_decode_amr,
        .decode_lost = vocoder_decode_lost_amr,
    },
    [ADSP_VOCODER_EFR] = {
        .start = vocoder_start_amr,
        .stop = vocoder_stop_amr,
        .encode = vocoder_encode_efr,
        .decode = vocoder_decode_efr,
        .decode_lost = vocoder_decode_lost_amr,
    },
#endif
    [ADSP_VOCODER_FR] = {
        .start = vocoder_start_fr,
        .encode = vocoder_encode_fr,
        .decode = vocoder_decode_fr,
        .decode_lost = vocoder_decode_lost_fr,
    },
};

bool adsp_vocoder_start(AdspVocoder *vocoder, enum AdspVocoderType type) {
    adsp_vocoder_stop(vocoder);
    if (type >= ARRAY_SIZE(VOCODER_CODECS) || !VOCODER_CODECS[type].start)
        return false;
    vocoder->codec = &VOCODER_CODECS[type];
    vocoder->codec->start(vocoder);
    return true;
}

void adsp_vocoder_stop(AdspVocoder *vocoder) {
    if (vocoder->codec && vocoder->codec->stop)
        vocoder->codec->stop(vocoder);
    vocoder->codec = NULL;
}
