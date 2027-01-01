/* SPDX-License-Identifier: GPL-2.0-or-later */
#pragma once

#include "adsp.h"

#define SYNTH_PROGRAMS 128
#define SYNTH_MAX_LAYERS 2
#define SYNTH_RATE_HZ 48000
#define SYNTH_TUNE_KEY 129

typedef struct SynthBankLayout SynthBankLayout;
typedef struct SynthBank SynthBank;
typedef struct SynthWave SynthWave;
typedef struct SynthEnvelope SynthEnvelope;
typedef struct SynthLfo SynthLfo;
typedef struct SynthRegion SynthRegion;

/* The two kinds of voices: each has its own regions, waves and limit of voices. */
enum SynthKind {
    SYNTH_KIND_HP,
    SYNTH_KIND_HQ,
    SYNTH_KIND_COUNT,
};

/* How a program divides its voices between the kinds; the modes between these two have both. */
enum SynthMode {
    SYNTH_MODE_HP_ONLY = 0,
    SYNTH_MODE_HQ_ONLY = 7,
    SYNTH_MODE_COUNT,
};

enum SynthBankNumber {
    SYNTH_BANK_DEFAULT = 0x00,
    SYNTH_BANK_GAME_DRUMS = 0x14,
    SYNTH_BANK_DLS_DRUMS = 0x72,
    SYNTH_BANK_DLS_MELODIC = 0x73,
    SYNTH_BANK_HQ_DRUMS = 0x74,
    SYNTH_BANK_HQ_MELODIC = 0x75,
    SYNTH_BANK_SMAF_DRUMS = 0x76,
    SYNTH_BANK_SMAF_MELODIC = 0x77,
    SYNTH_BANK_HP_DRUMS = 0x78,
    SYNTH_BANK_HP_MELODIC = 0x79,
    SYNTH_BANK_EFFECTS = 0x7D,
};

enum SynthFilterType {
    SYNTH_FILTER_LOW_PASS = 1,
    SYNTH_FILTER_HIGH_PASS = 2,
    SYNTH_FILTER_BAND_PASS = 3,
};

enum SynthLfoShape {
    SYNTH_LFO_SINE,
    SYNTH_LFO_SQUARE,
    SYNTH_LFO_TRIANGLE,
    SYNTH_LFO_TRIANGLE_REVERSED,
    SYNTH_LFO_SQUARE_REVERSED,
};

/*
 * Where a program keeps its instruments. The *_cell and *_table addresses are in the memory of the DSP, the other
 * ones are bytes from the start of the bank in the memory of the ARM. A zero address means that the program has no
 * such data. The HP voices run at @hp_rate_hz, a multiple of 8000: program 25 has them at half the rate of its output.
 *
 * The ARM builds the instruments that come with a file, a DLS or a SMAF one, in its memory. The dls_* and smaf_* cells
 * have the addresses of their tables, in 16-bit words. The cell @smaf_cell is 1 for a SMAF file: its notes take the
 * volumes of the HQ regions from @hq_smaf_volumes.
 *
 * With @has_one_shot_drums a drum sounds to the end of its decay, the end of the note does not release it.
 */
struct SynthBankLayout {
    uint32_t address_cell;
    uint32_t size;
    uint32_t mode_cell;
    uint32_t voice_table;
    uint32_t hp_voices;
    uint32_t hp_program_table;
    uint32_t hp_regions;
    uint32_t hp_drums;
    uint32_t hp_waves;
    uint32_t hp_sample_bytes;
    uint32_t hp_rate_hz;
    uint32_t effects;
    uint32_t game_drums;
    uint32_t hq_program_table;
    uint32_t hq_layer_table;
    uint32_t hq_regions;
    uint32_t hq_waves;
    uint32_t hq_smaf_volumes;
    bool has_one_shot_drums;
    uint32_t smaf_cell;
    uint32_t dls_drums_cell;
    uint32_t dls_programs_cell;
    uint32_t dls_waves_cell;
    uint32_t smaf_drums_cell;
    uint32_t smaf_programs_cell;
    uint32_t smaf_waves_cell;
};

struct SynthBank {
    QcomAdsp *dsp;
    const SynthBankLayout *layout;
    uint8_t *data;
    enum SynthMode mode;
    bool is_smaf;
    uint32_t voices[SYNTH_KIND_COUNT];
    uint16_t hp_programs[SYNTH_PROGRAMS];
    uint16_t hq_programs[SYNTH_PROGRAMS];
    uint16_t hq_layers[SYNTH_PROGRAMS];
};

/*
 * A note of @SYNTH_TUNE_KEY takes @tune samples of the wave for each sample at the rate of its kind. The wave starts
 * at byte @addr of @data, which is the bank or @mapping, the memory of the ARM with a wave that comes with a file.
 */
struct SynthWave {
    const uint8_t *data;
    uint32_t data_size;
    void *mapping;
    uint32_t addr;
    uint32_t sample_bytes;
    uint32_t loop_start;
    uint32_t loop_end;
    float tune;
};

/* The attack is linear and takes @attack_ms. The decay and the release are exponential with these time constants. */
struct SynthEnvelope {
    float attack_ms;
    float decay_ms;
    float release_ms;
    float initial;
    float peak;
    float sustain;
    float final;
};

/* The depths are in the units of the bank, 0 to 127. A depth with its bit in @wheel grows with the modulation wheel. */
struct SynthLfo {
    enum SynthLfoShape shape;
    float frequency_hz;
    float delay_ms;
    uint8_t filter_depth;
    uint8_t pitch_depth;
    uint8_t volume_depth;
    bool is_filter_on_wheel;
    bool is_pitch_on_wheel;
    bool is_volume_on_wheel;
};

/*
 * One sound of an instrument. @cutoff is the angle of the poles of the filter, in radians per sample of the voice. The
 * levels of the filter and pitch envelopes are in octaves.
 */
struct SynthRegion {
    SynthWave wave;
    float pitch;
    uint8_t volume;
    enum SynthFilterType filter_type;
    float cutoff;
    uint8_t resonance;
    SynthEnvelope amplitude;
    SynthEnvelope filter;
    SynthEnvelope frequency;
    SynthLfo lfos[2];
};

/* Converts a level from 0 to 127. */
float synth_level_to_gain(uint8_t level);

/* Copies the bank that the ARM has set. Returns false when its memory is not readable; such a bank is silent. */
bool synth_bank_load(SynthBank *bank, QcomAdsp *dsp, const SynthBankLayout *layout);
void synth_bank_unload(SynthBank *bank);

/* The bank that plays when a file selects @number on a channel. */
uint8_t synth_bank_resolve(const SynthBank *bank, uint8_t number, bool is_drum_channel);
enum SynthKind synth_bank_get_kind(uint8_t number);
bool synth_bank_is_one_shot(const SynthBank *bank, uint8_t number);

/* Writes the layers of a note and returns their number. The caller must unload their waves. */
int synth_bank_find_regions(
    const SynthBank *bank,
    uint8_t number,
    uint8_t program,
    uint8_t key,
    SynthRegion regions[SYNTH_MAX_LAYERS]
);

/* Returns the sample as a fraction of the full scale. */
float synth_wave_get_sample(const SynthWave *wave, uint32_t index);
void synth_wave_unload(SynthWave *wave);
