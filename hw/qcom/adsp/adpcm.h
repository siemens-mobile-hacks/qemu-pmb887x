/* SPDX-License-Identifier: GPL-2.0-or-later */
#pragma once

typedef struct AdpcmDecoder AdpcmDecoder;

struct AdpcmDecoder {
    int16_t sample;
    uint8_t ima_step_index;
    uint16_t yamaha_step;
};

void adpcm_start_ima_block(AdpcmDecoder *decoder, int16_t first_sample, uint8_t step_index);
void adpcm_decode_ima(AdpcmDecoder *decoder, uint8_t code);

void adpcm_start_yamaha_stream(AdpcmDecoder *decoder);
void adpcm_decode_yamaha(AdpcmDecoder *decoder, uint8_t code);
