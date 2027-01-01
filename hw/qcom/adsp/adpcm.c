/* SPDX-License-Identifier: GPL-2.0-or-later */
#include "qemu/osdep.h"

#include "adpcm.h"

#define ADPCM_SIGN 0x8
#define ADPCM_MAGNITUDE 0x7

#define IMA_MAX_STEP_INDEX 88

#define YAMAHA_MIN_STEP 0x7F
#define YAMAHA_MAX_STEP 0x6000

static const int8_t IMA_INDEX_CHANGES[] = { -1, -1, -1, -1, 2, 4, 6, 8 };

static const uint16_t IMA_STEPS[IMA_MAX_STEP_INDEX + 1] = {
    7, 8, 9, 10, 11, 12, 13, 14, 16, 17, 19, 21, 23, 25, 28, 31, 34, 37, 41, 45, 50, 55, 60, 66, 73, 80, 88, 97, 107,
    118, 130, 143, 157, 173, 190, 209, 230, 253, 279, 307, 337, 371, 408, 449, 494, 544, 598, 658, 724, 796, 876, 963,
    1060, 1166, 1282, 1411, 1552, 1707, 1878, 2066, 2272, 2499, 2749, 3024, 3327, 3660, 4026, 4428, 4871, 5358, 5894,
    6484, 7132, 7845, 8630, 9493, 10442, 11487, 12635, 13899, 15289, 16818, 18500, 20350, 22385, 24623, 27086, 29794,
    32767,
};

/* The factors of the step, 256 is 1. */
static const uint16_t YAMAHA_STEP_FACTORS[] = { 230, 230, 230, 230, 307, 409, 512, 614 };

static void adpcm_add(AdpcmDecoder *decoder, int32_t change) {
    decoder->sample = MIN(MAX(decoder->sample + change, INT16_MIN), INT16_MAX);
}

void adpcm_start_ima_block(AdpcmDecoder *decoder, int16_t first_sample, uint8_t step_index) {
    decoder->sample = first_sample;
    decoder->ima_step_index = MIN(step_index, IMA_MAX_STEP_INDEX);
}

void adpcm_decode_ima(AdpcmDecoder *decoder, uint8_t code) {
    uint8_t magnitude = code & ADPCM_MAGNITUDE;
    int32_t change = (IMA_STEPS[decoder->ima_step_index] * (magnitude * 2 + 1)) >> 3;
    int32_t step_index = decoder->ima_step_index + IMA_INDEX_CHANGES[magnitude];

    adpcm_add(decoder, (code & ADPCM_SIGN) ? -change : change);
    decoder->ima_step_index = MIN(MAX(step_index, 0), IMA_MAX_STEP_INDEX);
}

void adpcm_start_yamaha_stream(AdpcmDecoder *decoder) {
    decoder->sample = 0;
    decoder->yamaha_step = YAMAHA_MIN_STEP;
}

/* A negative change is rounded down, not to zero. */
void adpcm_decode_yamaha(AdpcmDecoder *decoder, uint8_t code) {
    uint8_t magnitude = code & ADPCM_MAGNITUDE;
    int32_t change = decoder->yamaha_step * (magnitude * 2 + 1);
    uint32_t step = (decoder->yamaha_step * YAMAHA_STEP_FACTORS[magnitude]) >> 8;

    adpcm_add(decoder, ((code & ADPCM_SIGN) ? -change : change) >> 3);
    decoder->yamaha_step = MIN(MAX(step, YAMAHA_MIN_STEP), YAMAHA_MAX_STEP);
}
