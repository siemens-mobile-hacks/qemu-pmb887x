/* SPDX-License-Identifier: GPL-2.0-or-later */
#include "qemu/osdep.h"
#include "hw/gsm/gsm-tch.h"

#include "vocoder.h"

/* The mode of a full rate frame. */
#define VOCODER_FR_ENCODED_SPEECH (1 << 0)
#define VOCODER_FR_BAD_FRAME (1 << 1)

/* 46.031 5.1.2: a frame with fewer errors in the SID code word is a valid SID frame. */
#define VOCODER_FR_VALID_SID_ERRORS 2

/* 46.010 table 1.1: the bits of every parameter in a frame. */
static const uint8_t VOCODER_FR_PARAMETER_BITS[] = {
    6, 6, 5, 5, 4, 4, 3, 3,
    7, 2, 2, 6, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3,
    7, 2, 2, 6, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3,
    7, 2, 2, 6, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3,
    7, 2, 2, 6, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3,
};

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

bool adsp_vocoder_start(AdspVocoder *vocoder, enum AdspVocoderType type) {
    if (type != ADSP_VOCODER_FR)
        return false;
    gsm_fr_encoder_init(&vocoder->fr_encoder);
    gsm_fr_decoder_init(&vocoder->fr_decoder);
    return true;
}

void adsp_vocoder_encode(
    AdspVocoder *vocoder,
    const int16_t samples[ADSP_VOCODER_FRAME_SAMPLES],
    AdspVocoderFrame *frame
) {
    GSMFrFrame coded;
    uint8_t bits[GSM_FR_SPEECH_BITS];

    gsm_fr_encode(&vocoder->fr_encoder, samples, &coded);
    for (size_t i = 0; i < ARRAY_SIZE(bits); i++) {
        size_t position = GSM_FR_SIGNATURE_BITS + i;

        bits[i] = (coded.data[position / 8] >> (7 - position % 8)) & 1;
    }
    vocoder_reverse_fr_parameters(bits);

    *frame = (AdspVocoderFrame) { .mode = VOCODER_FR_ENCODED_SPEECH };
    for (size_t i = 0; i < ARRAY_SIZE(bits); i++)
        frame->words[i / 16] |= bits[i] << (i % 16);
}

void adsp_vocoder_decode(
    AdspVocoder *vocoder,
    const AdspVocoderFrame *frame,
    int16_t samples[ADSP_VOCODER_FRAME_SAMPLES]
) {
    GSMFrFrame coded = { .data = { GSM_FR_SIGNATURE << GSM_FR_SIGNATURE_BITS } };
    uint8_t bits[GSM_FR_SPEECH_BITS];

    for (size_t i = 0; i < ARRAY_SIZE(bits); i++)
        bits[i] = (frame->words[i / 16] >> (i % 16)) & 1;
    if ((frame->mode & VOCODER_FR_BAD_FRAME) || gsm_tch_fr_count_sid_errors(bits) < VOCODER_FR_VALID_SID_ERRORS) {
        gsm_fr_decode_lost(&vocoder->fr_decoder, samples);
        return;
    }

    vocoder_reverse_fr_parameters(bits);
    for (size_t i = 0; i < ARRAY_SIZE(bits); i++) {
        size_t position = GSM_FR_SIGNATURE_BITS + i;

        coded.data[position / 8] |= bits[i] << (7 - position % 8);
    }
    gsm_fr_decode(&vocoder->fr_decoder, &coded, samples);
}

void adsp_vocoder_decode_lost(AdspVocoder *vocoder, int16_t samples[ADSP_VOCODER_FRAME_SAMPLES]) {
    gsm_fr_decode_lost(&vocoder->fr_decoder, samples);
}
