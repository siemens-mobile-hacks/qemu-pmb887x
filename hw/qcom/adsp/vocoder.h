/* SPDX-License-Identifier: GPL-2.0-or-later */
#pragma once

#include "hw/gsm/gsm-fr.h"

#define ADSP_VOCODER_SAMPLE_RATE_HZ 8000
#define ADSP_VOCODER_FRAME_SAMPLES 160
#define ADSP_VOCODER_FRAME_WORDS 17

typedef struct AdspVocoder AdspVocoder;
typedef struct AdspVocoderFrame AdspVocoderFrame;

/* The numbers of the vocoders in the command that starts one. */
enum AdspVocoderType {
    ADSP_VOCODER_NONE = 0,
    ADSP_VOCODER_QCELP13 = 1,
    ADSP_VOCODER_EVRC = 2,
    ADSP_VOCODER_AMR = 3,
    ADSP_VOCODER_EFR = 4,
    ADSP_VOCODER_FR = 5,
    ADSP_VOCODER_HR = 7,
};

/* A speech frame as the ARM sees it. The meaning of @mode depends on the vocoder. */
struct AdspVocoderFrame {
    uint16_t mode;
    uint16_t words[ADSP_VOCODER_FRAME_WORDS];
};

struct AdspVocoder {
    GSMFrEncoder fr_encoder;
    GSMFrDecoder fr_decoder;
};

/* Returns false for a vocoder that is not implemented. Only FR is. */
bool adsp_vocoder_start(AdspVocoder *vocoder, enum AdspVocoderType type);

void adsp_vocoder_encode(
    AdspVocoder *vocoder,
    const int16_t samples[ADSP_VOCODER_FRAME_SAMPLES],
    AdspVocoderFrame *frame
);
void adsp_vocoder_decode(
    AdspVocoder *vocoder,
    const AdspVocoderFrame *frame,
    int16_t samples[ADSP_VOCODER_FRAME_SAMPLES]
);
/* Makes up the speech for a frame that did not come. */
void adsp_vocoder_decode_lost(AdspVocoder *vocoder, int16_t samples[ADSP_VOCODER_FRAME_SAMPLES]);
