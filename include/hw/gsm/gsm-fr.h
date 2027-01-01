/* SPDX-License-Identifier: GPL-2.0-or-later */
#pragma once

/* 3GPP TS 46.010 1.7: a frame of 260 bits codes 160 samples of 8 kHz speech. */
#define GSM_FR_FRAME_BITS 260
#define GSM_FR_FRAME_BYTES 33
#define GSM_FR_FRAME_SAMPLES 160
#define GSM_FR_SUBFRAMES 4
#define GSM_FR_SUBFRAME_SAMPLES (GSM_FR_FRAME_SAMPLES / GSM_FR_SUBFRAMES)
#define GSM_FR_LAR_COUNT 8
#define GSM_FR_PULSES 13
#define GSM_FR_LAG_MAX 120
/* RFC 3551 4.5.8.1: the signature in the upper half of the first octet. */
#define GSM_FR_SIGNATURE 0xD
#define GSM_FR_SIGNATURE_BITS 4

typedef struct GSMFrFrame GSMFrFrame;
typedef struct GSMFrSubframe GSMFrSubframe;
typedef struct GSMFrParameters GSMFrParameters;
typedef struct GSMFrLongTerm GSMFrLongTerm;
typedef struct GSMFrEncoder GSMFrEncoder;
typedef struct GSMFrDecoder GSMFrDecoder;

/**
 * GSMFrFrame: a full rate speech frame in the packing of RFC 3551 4.5.8.1: the signature, then the parameters of
 * 46.010 table 1.1, each with its most significant bit first.
 */
struct GSMFrFrame {
    uint8_t data[GSM_FR_FRAME_BYTES];
};

/* 46.010 table 1.1: the parameters of 5 ms of speech. */
struct GSMFrSubframe {
    uint8_t lag;
    uint8_t gain;
    uint8_t grid;
    uint8_t block_amplitude;
    uint8_t pulses[GSM_FR_PULSES];
};

struct GSMFrParameters {
    uint8_t lars[GSM_FR_LAR_COUNT];
    GSMFrSubframe subframes[GSM_FR_SUBFRAMES];
};

/* The reconstructed short term residual of the last 120 samples, the oldest first, and room for a subframe. */
struct GSMFrLongTerm {
    int16_t residual[GSM_FR_LAG_MAX + GSM_FR_SUBFRAME_SAMPLES];
};

struct GSMFrEncoder {
    int16_t offset_input;
    int32_t offset_output;
    int16_t preemphasis;
    int16_t lars[GSM_FR_LAR_COUNT];
    int16_t short_term[GSM_FR_LAR_COUNT];
    GSMFrLongTerm long_term;
};

struct GSMFrDecoder {
    int16_t lars[GSM_FR_LAR_COUNT];
    int16_t short_term[GSM_FR_LAR_COUNT + 1];
    GSMFrLongTerm long_term;
    uint8_t lag;
    int16_t deemphasis;
    GSMFrParameters last;
    bool is_last_lost;
};

void gsm_fr_encoder_init(GSMFrEncoder *encoder);

/**
 * gsm_fr_encode: code 20 ms of 13-bit speech, in the upper bits of @samples, bit exact to 46.010.
 */
void gsm_fr_encode(GSMFrEncoder *encoder, const int16_t samples[GSM_FR_FRAME_SAMPLES], GSMFrFrame *frame);

void gsm_fr_decoder_init(GSMFrDecoder *decoder);

/**
 * gsm_fr_decode: decode @frame into 20 ms of speech, bit exact to 46.010.
 */
void gsm_fr_decode(GSMFrDecoder *decoder, const GSMFrFrame *frame, int16_t samples[GSM_FR_FRAME_SAMPLES]);

/**
 * gsm_fr_decode_lost: make up 20 ms of speech for a lost frame (46.011 5.1 and 5.2): the last frame again, then fading
 * to silence within 320 ms.
 */
void gsm_fr_decode_lost(GSMFrDecoder *decoder, int16_t samples[GSM_FR_FRAME_SAMPLES]);
