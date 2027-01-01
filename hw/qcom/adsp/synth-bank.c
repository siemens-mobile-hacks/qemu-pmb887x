/* SPDX-License-Identifier: GPL-2.0-or-later */
#include "qemu/osdep.h"

#include <math.h>

#include "qemu/bswap.h"
#include "system/address-spaces.h"
#include "system/memory.h"

#include "synth-bank.h"

#define BANK_FIRST_DRUM_KEY 35
#define BANK_DRUM_KEYS 47
#define BANK_GAME_DRUM_KEYS 32
#define BANK_EFFECTS 6
#define BANK_MAX_LEVEL 127
#define BANK_NO_LAYER 0xFFFF
#define BANK_HP_PROGRAM_UNIT 16

#define HQ_LAYER_REGIONS 252
#define HQ_DRUM_REGIONS 402
#define WAVE_TUNE_UNITY (65536.0f * 16.0f)

/* The rates that the tuning of the waves is for. */
#define HP_TUNE_RATE_HZ 44100.0f
#define HQ_TUNE_RATE_HZ 48000.0f

#define CUTOFF_MIN_KEY 16
#define CUTOFF_MAX_KEY 112
/* The HQ voices run at 48000 Hz, but their filter is for this rate. */
#define HQ_FILTER_RATE_HZ 44100.0f

#define LEVEL_UNITS_PER_OCTAVE 2048.0f
#define ENVELOPE_PEAK_LEVEL 64

#define HP_FILTER_TYPE 0x03
#define HP_CUTOFF_TRACKING_SHIFT 2
#define HP_CUTOFF_TRACKING 0x03
#define BANK_RESONANCE 0x0F

/* The LFO 1 has its flags in the high half of the byte, the LFO 2 in the low half. */
enum HqWheelFlags {
    HQ_WHEEL_PITCH = BIT(0),
    HQ_WHEEL_FILTER = BIT(1),
    HQ_WHEEL_VOLUME = BIT(2),
};

typedef struct BankTimeStep BankTimeStep;
typedef struct BankHpWave BankHpWave;
typedef struct BankHqWave BankHqWave;
typedef struct BankHpRegion BankHpRegion;
typedef struct BankHqLfo BankHqLfo;
typedef struct BankHqRegion BankHqRegion;

/* The times of the envelopes grow by @step_ms per row from @row. */
struct BankTimeStep {
    uint8_t row;
    uint16_t time_ms;
    uint16_t step_ms;
};

struct QEMU_PACKED BankHpWave {
    uint16_t unknown0[2];
    uint32_t addr;
    uint16_t unknown8;
    uint16_t loop_start;
    uint16_t last_sample;
    uint16_t loop_samples;
    uint16_t tune_high;
    uint16_t tune_low;
};

struct QEMU_PACKED BankHqWave {
    uint32_t addr;
    uint16_t loop_samples;
    uint16_t loop_start;
    uint16_t unknown8[4];
    uint16_t tune_high;
    uint16_t tune_low;
};

/* The fields in the order in which the DSP unpacks them: the bytes of each 16-bit word are swapped in the bank. */
struct QEMU_PACKED BankHpRegion {
    uint8_t wave;
    uint8_t top_key;
    int8_t transpose;
    uint8_t flags;
    uint8_t cutoff_root_key;
    uint8_t cutoff_key;
    uint8_t resonance;
    uint8_t filter_attack;
    uint8_t filter_decay;
    uint8_t filter_release;
    int8_t filter_initial;
    int8_t filter_sustain;
    int8_t filter_final;
    int8_t filter_depth;
    uint8_t amplitude_attack;
    uint8_t amplitude_decay;
    uint8_t amplitude_release;
    uint8_t amplitude_initial;
    uint8_t amplitude_sustain;
    uint8_t volume;
    uint8_t frequency_attack;
    uint8_t frequency_decay;
    uint8_t frequency_release;
    int8_t frequency_sustain;
    int8_t frequency_initial;
    int8_t frequency_final;
    int8_t frequency_depth;
    uint8_t lfo_frequency;
    uint8_t unknown1c[4];
};

struct QEMU_PACKED BankHqLfo {
    uint8_t frequency;
    uint8_t shape;
    uint8_t filter_depth;
    uint8_t pitch_depth;
    uint8_t delay;
    uint8_t volume_depth;
};

struct QEMU_PACKED BankHqRegion {
    uint8_t top_key;
    uint8_t wave;
    int8_t fine_tune;
    int8_t transpose;
    uint8_t root_key;
    uint8_t unknown05;
    uint8_t wheel_flags;
    int8_t key_scale;
    BankHqLfo lfos[2];
    uint8_t cutoff_key;
    uint8_t filter_type;
    uint8_t cutoff_root_key;
    uint8_t resonance;
    uint8_t frequency_attack;
    int8_t cutoff_tracking;
    uint8_t frequency_release;
    uint8_t frequency_decay;
    int8_t frequency_peak;
    int8_t frequency_initial;
    int8_t frequency_final;
    int8_t frequency_sustain;
    uint8_t filter_attack;
    int8_t frequency_depth;
    uint8_t filter_release;
    uint8_t filter_decay;
    int8_t filter_peak;
    int8_t filter_initial;
    int8_t filter_final;
    int8_t filter_sustain;
    uint8_t amplitude_attack;
    int8_t filter_depth;
    uint8_t amplitude_release;
    uint8_t amplitude_decay;
    uint8_t amplitude_peak;
    uint8_t amplitude_initial;
    uint8_t volume;
    uint8_t amplitude_sustain;
};

_Static_assert(sizeof(BankHpWave) == 20, "a wave of the HP voices has 20 bytes");
_Static_assert(sizeof(BankHqWave) == 20, "a wave of the HQ voices has 20 bytes");
_Static_assert(sizeof(BankHpRegion) == 32, "a region of the HP voices has 32 bytes");
_Static_assert(sizeof(BankHqRegion) == 48, "a region of the HQ voices has 48 bytes");

static const BankTimeStep BANK_TIME_STEPS[] = {
    { 115, 2000, 200 },
    { 105, 1000, 100 },
    { 65, 200, 20 },
    { 55, 100, 10 },
    { 10, 10, 2 },
    { 0, 0, 1 },
};

static float bank_row_to_ms(uint8_t row) {
    const BankTimeStep *step = BANK_TIME_STEPS;

    while (row < step->row)
        step++;
    return step->time_ms + (row - step->row) * step->step_ms;
}

static float bank_row_to_hz(uint8_t row) {
    return 0.743f * powf(1.02947f, row);
}

static float bank_level_to_octaves(int8_t level, int8_t depth) {
    return level * depth / LEVEL_UNITS_PER_OCTAVE;
}

static float bank_get_tune(uint16_t tune_high, uint16_t tune_low, float rate_ratio) {
    uint32_t tune = ((uint32_t) le16_to_cpu(tune_high) << 16) | le16_to_cpu(tune_low);

    return tune / WAVE_TUNE_UNITY * rate_ratio;
}

static const uint8_t *bank_get_data(const SynthBank *bank, uint32_t addr, uint32_t size) {
    static const uint8_t EMPTY[sizeof(BankHqRegion)];

    g_assert(size <= sizeof(EMPTY));
    return addr <= bank->layout->size - size ? bank->data + addr : EMPTY;
}

static float bank_key_to_cutoff(float key, float rate_hz) {
    float cutoff_hz = 440.0f * exp2f((CLAMP(key, CUTOFF_MIN_KEY, CUTOFF_MAX_KEY) - 69.0f) / 12.0f);

    return 2.0f * (float) M_PI * cutoff_hz / rate_hz;
}

static SynthWave bank_decode_hp_wave(const SynthBank *bank, uint8_t number) {
    uint32_t addr = bank->layout->hp_waves + number * sizeof(BankHpWave);
    const BankHpWave *wave = (const BankHpWave *) bank_get_data(bank, addr, sizeof(*wave));
    uint32_t loop_start = le16_to_cpu(wave->loop_start);

    return (SynthWave) {
        .addr = le32_to_cpu(wave->addr),
        .sample_bytes = bank->layout->hp_sample_bytes,
        .loop_start = loop_start,
        .loop_end = loop_start + le16_to_cpu(wave->loop_samples),
        .tune = bank_get_tune(wave->tune_high, wave->tune_low, HP_TUNE_RATE_HZ / bank->layout->hp_rate_hz),
    };
}

static SynthWave bank_decode_hq_wave(const SynthBank *bank, uint8_t number) {
    uint32_t addr = bank->layout->hq_waves + number * sizeof(BankHqWave);
    const BankHqWave *wave = (const BankHqWave *) bank_get_data(bank, addr, sizeof(*wave));
    uint32_t loop_start = le16_to_cpu(wave->loop_start);

    return (SynthWave) {
        .addr = le32_to_cpu(wave->addr),
        .sample_bytes = 1,
        .loop_start = loop_start,
        .loop_end = loop_start + le16_to_cpu(wave->loop_samples),
        .tune = bank_get_tune(wave->tune_high, wave->tune_low, HQ_TUNE_RATE_HZ / SYNTH_RATE_HZ),
    };
}

static SynthRegion bank_decode_hp_region(const SynthBank *bank, uint32_t addr, uint8_t key) {
    static const float CUTOFF_TRACKING[] = { 1.0f, -0.25f, -0.5f, -1.0f };
    const uint8_t *words = bank_get_data(bank, addr, sizeof(BankHpRegion));
    BankHpRegion region;
    float cutoff_key;

    for (size_t i = 0; i < sizeof(region); i++)
        ((uint8_t *) &region)[i] = words[i ^ 1];
    cutoff_key = region.cutoff_key + (key - region.cutoff_root_key) *
        CUTOFF_TRACKING[(region.flags >> HP_CUTOFF_TRACKING_SHIFT) & HP_CUTOFF_TRACKING];

    return (SynthRegion) {
        .wave = bank_decode_hp_wave(bank, region.wave),
        .pitch = key + region.transpose,
        .volume = region.volume,
        .filter_type = region.flags & HP_FILTER_TYPE,
        .cutoff = bank_key_to_cutoff(cutoff_key, bank->layout->hp_rate_hz),
        .resonance = region.resonance & BANK_RESONANCE,
        .amplitude = {
            .attack_ms = bank_row_to_ms(region.amplitude_attack),
            .decay_ms = bank_row_to_ms(region.amplitude_decay),
            .release_ms = bank_row_to_ms(region.amplitude_release),
            .initial = synth_level_to_gain(region.amplitude_initial),
            .peak = 1.0f,
            .sustain = synth_level_to_gain(region.amplitude_sustain),
        },
        .filter = {
            .attack_ms = bank_row_to_ms(region.filter_attack),
            .decay_ms = bank_row_to_ms(region.filter_decay),
            .release_ms = bank_row_to_ms(region.filter_release),
            .initial = bank_level_to_octaves(region.filter_initial, region.filter_depth),
            .peak = bank_level_to_octaves(ENVELOPE_PEAK_LEVEL, region.filter_depth),
            .sustain = bank_level_to_octaves(region.filter_sustain, region.filter_depth),
            .final = bank_level_to_octaves(region.filter_final, region.filter_depth),
        },
        .frequency = {
            .attack_ms = bank_row_to_ms(region.frequency_attack),
            .decay_ms = bank_row_to_ms(region.frequency_decay),
            .release_ms = bank_row_to_ms(region.frequency_release),
            .initial = bank_level_to_octaves(region.frequency_initial, region.frequency_depth),
            .peak = bank_level_to_octaves(ENVELOPE_PEAK_LEVEL, region.frequency_depth),
            .sustain = bank_level_to_octaves(region.frequency_sustain, region.frequency_depth),
            .final = bank_level_to_octaves(region.frequency_final, region.frequency_depth),
        },
        .lfos[0] = {
            .frequency_hz = bank_row_to_hz(region.lfo_frequency),
            .is_pitch_on_wheel = true,
        },
    };
}

static SynthLfo bank_decode_hq_lfo(const BankHqLfo *lfo, uint8_t wheel_flags) {
    return (SynthLfo) {
        .shape = lfo->shape,
        .frequency_hz = bank_row_to_hz(lfo->frequency),
        .delay_ms = bank_row_to_ms(lfo->delay),
        .filter_depth = lfo->filter_depth,
        .pitch_depth = lfo->pitch_depth,
        .volume_depth = lfo->volume_depth,
        .is_pitch_on_wheel = wheel_flags & HQ_WHEEL_PITCH,
        .is_filter_on_wheel = wheel_flags & HQ_WHEEL_FILTER,
        .is_volume_on_wheel = wheel_flags & HQ_WHEEL_VOLUME,
    };
}

static SynthRegion bank_decode_hq_region(const SynthBank *bank, uint32_t addr, uint8_t key) {
    const BankHqRegion *region = (const BankHqRegion *) bank_get_data(bank, addr, sizeof(*region));
    float scaled_key = region->root_key + (key - region->root_key) * region->key_scale / 32.0f;
    float cutoff_key = region->cutoff_key + (key - region->cutoff_root_key) * region->cutoff_tracking / 32.0f;

    return (SynthRegion) {
        .wave = bank_decode_hq_wave(bank, region->wave),
        .pitch = scaled_key + region->transpose + region->fine_tune / 256.0f,
        .volume = region->volume,
        .filter_type = region->filter_type,
        .cutoff = bank_key_to_cutoff(cutoff_key, HQ_FILTER_RATE_HZ),
        .resonance = region->resonance & BANK_RESONANCE,
        .amplitude = {
            .attack_ms = bank_row_to_ms(region->amplitude_attack),
            .decay_ms = bank_row_to_ms(region->amplitude_decay),
            .release_ms = bank_row_to_ms(region->amplitude_release),
            .initial = synth_level_to_gain(region->amplitude_initial),
            .peak = synth_level_to_gain(region->amplitude_peak),
            .sustain = synth_level_to_gain(region->amplitude_sustain),
        },
        .filter = {
            .attack_ms = bank_row_to_ms(region->filter_attack),
            .decay_ms = bank_row_to_ms(region->filter_decay),
            .release_ms = bank_row_to_ms(region->filter_release),
            .initial = bank_level_to_octaves(region->filter_initial, region->filter_depth),
            .peak = bank_level_to_octaves(region->filter_peak, region->filter_depth),
            .sustain = bank_level_to_octaves(region->filter_sustain, region->filter_depth),
            .final = bank_level_to_octaves(region->filter_final, region->filter_depth),
        },
        .frequency = {
            .attack_ms = bank_row_to_ms(region->frequency_attack),
            .decay_ms = bank_row_to_ms(region->frequency_decay),
            .release_ms = bank_row_to_ms(region->frequency_release),
            .initial = bank_level_to_octaves(region->frequency_initial, region->frequency_depth),
            .peak = bank_level_to_octaves(region->frequency_peak, region->frequency_depth),
            .sustain = bank_level_to_octaves(region->frequency_sustain, region->frequency_depth),
            .final = bank_level_to_octaves(region->frequency_final, region->frequency_depth),
        },
        .lfos = {
            bank_decode_hq_lfo(&region->lfos[0], region->wheel_flags >> 4),
            bank_decode_hq_lfo(&region->lfos[1], region->wheel_flags),
        },
    };
}

/*
 * The regions of a program follow each other up to the one with the highest key. Both formats have the top key of a
 * region in their first byte.
 */
static uint32_t bank_find_region(const SynthBank *bank, uint32_t addr, uint32_t region_bytes, uint8_t key) {
    uint8_t top_key = *bank_get_data(bank, addr, 1);

    while (top_key < key && top_key != 0) {
        addr += region_bytes;
        top_key = *bank_get_data(bank, addr, 1);
    }
    return addr;
}

static uint32_t bank_find_hq_region(const SynthBank *bank, uint32_t first_region, uint8_t key) {
    uint32_t addr = bank->layout->hq_regions + first_region * sizeof(BankHqRegion);

    return bank_find_region(bank, addr, sizeof(BankHqRegion), key);
}

static int bank_find_hq_regions(
    const SynthBank *bank,
    bool is_drum,
    uint8_t program,
    uint8_t key,
    uint32_t addrs[SYNTH_MAX_LAYERS]
) {
    uint32_t drum = key - BANK_FIRST_DRUM_KEY;
    uint32_t first_drum = HQ_DRUM_REGIONS + drum * SYNTH_MAX_LAYERS;

    if (is_drum) {
        if (drum >= BANK_DRUM_KEYS)
            return 0;
        for (uint32_t i = 0; i < SYNTH_MAX_LAYERS; i++)
            addrs[i] = bank->layout->hq_regions + (first_drum + i) * sizeof(BankHqRegion);
        return SYNTH_MAX_LAYERS;
    }

    addrs[0] = bank_find_hq_region(bank, bank->hq_programs[program], key);
    if (bank->hq_layers[program] == BANK_NO_LAYER)
        return 1;
    addrs[1] = bank_find_hq_region(bank, HQ_LAYER_REGIONS + bank->hq_layers[program], key);
    return SYNTH_MAX_LAYERS;
}

static uint32_t bank_find_hp_addr(const SynthBank *bank, uint8_t number, uint8_t program, uint8_t key) {
    uint32_t first_region = bank->hp_programs[program] / BANK_HP_PROGRAM_UNIT;
    uint32_t program_addr = bank->layout->hp_regions + first_region * sizeof(BankHpRegion);
    uint32_t drum = key - BANK_FIRST_DRUM_KEY;

    switch (number) {
        case SYNTH_BANK_HP_DRUMS:
            return drum < BANK_DRUM_KEYS ? bank->layout->hp_drums + drum * sizeof(BankHpRegion) : 0;
        case SYNTH_BANK_GAME_DRUMS:
            if (!bank->layout->game_drums || drum >= BANK_GAME_DRUM_KEYS)
                return 0;
            return bank->layout->game_drums + drum * sizeof(BankHpRegion);
        case SYNTH_BANK_EFFECTS:
            return program < BANK_EFFECTS ? bank->layout->effects + program * sizeof(BankHpRegion) : 0;
        default:
            return bank_find_region(bank, program_addr, sizeof(BankHpRegion), key);
    }
}

int synth_bank_find_regions(
    const SynthBank *bank,
    uint8_t number,
    uint8_t program,
    uint8_t key,
    SynthRegion regions[SYNTH_MAX_LAYERS]
) {
    uint32_t addrs[SYNTH_MAX_LAYERS];
    int addr_count;
    int count = 0;

    if (synth_bank_get_kind(number) == SYNTH_KIND_HP) {
        uint32_t addr = bank_find_hp_addr(bank, number, program, key);

        if (!addr)
            return 0;
        regions[0] = bank_decode_hp_region(bank, addr, key);
        return 1;
    }

    addr_count = bank_find_hq_regions(bank, number == SYNTH_BANK_HQ_DRUMS, program, key, addrs);
    for (int i = 0; i < addr_count; i++) {
        regions[count] = bank_decode_hq_region(bank, addrs[i], key);
        if (regions[count].volume)
            count++;
    }
    return count;
}

float synth_level_to_gain(uint8_t level) {
    return (level * level) / (float) (BANK_MAX_LEVEL * BANK_MAX_LEVEL);
}

enum SynthKind synth_bank_get_kind(uint8_t number) {
    return number == SYNTH_BANK_HQ_DRUMS || number == SYNTH_BANK_HQ_MELODIC ? SYNTH_KIND_HQ : SYNTH_KIND_HP;
}

bool synth_bank_is_one_shot(const SynthBank *bank, uint8_t number) {
    switch (number) {
        case SYNTH_BANK_HQ_DRUMS:
        case SYNTH_BANK_HP_DRUMS:
            return bank->layout->has_one_shot_drums;
        default:
            return false;
    }
}

/* The instruments that come with a file are not supported: the channel plays the usual ones. */
uint8_t synth_bank_resolve(const SynthBank *bank, uint8_t number, bool is_drum_channel) {
    bool is_drum = is_drum_channel;
    enum SynthKind kind = bank->mode == SYNTH_MODE_HQ_ONLY ? SYNTH_KIND_HQ : SYNTH_KIND_HP;

    switch (number) {
        case SYNTH_BANK_GAME_DRUMS:
        case SYNTH_BANK_EFFECTS:
            return number;
        case SYNTH_BANK_HQ_DRUMS:
        case SYNTH_BANK_HQ_MELODIC:
            is_drum = number == SYNTH_BANK_HQ_DRUMS;
            kind = bank->mode == SYNTH_MODE_HP_ONLY ? SYNTH_KIND_HP : SYNTH_KIND_HQ;
            break;
        case SYNTH_BANK_HP_DRUMS:
        case SYNTH_BANK_DLS_DRUMS:
        case SYNTH_BANK_SMAF_DRUMS:
            is_drum = true;
            break;
        case SYNTH_BANK_HP_MELODIC:
        case SYNTH_BANK_DLS_MELODIC:
        case SYNTH_BANK_SMAF_MELODIC:
            is_drum = false;
            break;
    }
    if (kind == SYNTH_KIND_HQ)
        return is_drum ? SYNTH_BANK_HQ_DRUMS : SYNTH_BANK_HQ_MELODIC;
    return is_drum ? SYNTH_BANK_HP_DRUMS : SYNTH_BANK_HP_MELODIC;
}

/* The 8-bit samples start in the high half of a 16-bit word. */
float synth_bank_get_sample(const SynthBank *bank, const SynthWave *wave, uint32_t index) {
    uint32_t addr = wave->addr + index * wave->sample_bytes;

    if (wave->sample_bytes == 2)
        return (int16_t) lduw_le_p(bank_get_data(bank, addr, 2)) / 32768.0f;
    return (int8_t) *bank_get_data(bank, addr ^ 1, 1) / 128.0f;
}

static void bank_read_table(QcomAdsp *dsp, uint32_t addr, uint16_t table[SYNTH_PROGRAMS]) {
    for (int i = 0; i < SYNTH_PROGRAMS; i++)
        table[i] = adsp_read16(dsp, addr + i * 2);
}

/* The address of the bank is in 16-bit words. */
bool synth_bank_load(SynthBank *bank, QcomAdsp *dsp, const SynthBankLayout *layout) {
    uint64_t addr = (uint64_t) adsp_read32(dsp, layout->address_cell) * 2;
    MemTxResult result;

    bank->layout = layout;
    bank->data = g_malloc0(layout->size);
    result = address_space_read(&address_space_memory, addr, MEMTXATTRS_UNSPECIFIED, bank->data, layout->size);

    bank->mode = SYNTH_MODE_HP_ONLY;
    bank->voices[SYNTH_KIND_HP] = layout->hp_voices;
    bank->voices[SYNTH_KIND_HQ] = 0;
    bank_read_table(dsp, layout->hp_program_table, bank->hp_programs);
    if (layout->mode_cell) {
        uint16_t voices;

        bank->mode = adsp_read16(dsp, layout->mode_cell) % SYNTH_MODE_COUNT;
        voices = adsp_read16(dsp, layout->voice_table + bank->mode * 2);
        bank->voices[SYNTH_KIND_HP] = voices >> 8;
        bank->voices[SYNTH_KIND_HQ] = voices & 0xFF;
        bank_read_table(dsp, layout->hq_program_table, bank->hq_programs);
        bank_read_table(dsp, layout->hq_layer_table, bank->hq_layers);
    }
    return result == MEMTX_OK;
}

void synth_bank_unload(SynthBank *bank) {
    g_clear_pointer(&bank->data, g_free);
}
