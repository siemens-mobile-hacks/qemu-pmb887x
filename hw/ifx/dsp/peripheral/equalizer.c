/* SPDX-License-Identifier: GPL-2.0-or-later */
#include "qemu/osdep.h"
#include "qemu/bitops.h"

#include "hw/core/qdev-properties.h"
#include "hw/ifx/dsp/peripheral/internal.h"
#include "hw/ifx/dsp/peripheral/regs.h"

#define EQUALIZER_EDGE_STATES       8U
#define EQUALIZER_GMSK_STATES       16U
#define EQUALIZER_SYMBOLS       64U
#define EQUALIZER_RAM1_ENTRIES      96U
#define EQUALIZER_BPAR_ENTRIES      64U
#define EQUALIZER_RX_ENTRIES        32U
#define EQUALIZER_WORKING_WORDS     64U
#define EQUALIZER_RAM2_WORDS        256U
#define EQUALIZER_TIMESTAMP_CYCLES  208U
#define EQUALIZER_TRAINING_SYMBOLS  8U
#define EQUALIZER_SOFT_DELAY        1U
#define EQUALIZER_HARD_DELAY        6U
#define EQUALIZER_PATH_MASK     0x3FFFFFFFU
#define EQUALIZER_GMSK_PATH_MASK        0x3FFU
#define EQUALIZER_GMSK_PATH_BITS        10U
#define EQUALIZER_GMSK_STATE_BITS   4U
#define EQUALIZER_GMSK_OUTPUT_LEAD  5U
#define EQUALIZER_COMBINER_SOFT_DELAY   7U
#define EQUALIZER_COMBINER_HARD_DELAY   2U
#define EQUALIZER_GMSK_SIDE_SYMBOLS 128U
#define EQUALIZER_HOUT_WORDS        64U
#define EQUALIZER_HARD_HISTORY_WORDS    (EQUALIZER_SYMBOLS + EQUALIZER_TRAINING_SYMBOLS + 1U)
#define EQUALIZER_COMBINED_WORDS        96U
#define EQUALIZER_BRANCH_WORD_BASE  32U

static const uint8_t EQUALIZER_SCRATCH_ORDER[EQUALIZER_EDGE_STATES] = { 0, 2, 4, 6, 1, 3, 5, 7 };

typedef enum EqualizerExternalTarget EqualizerExternalTarget;

enum EqualizerExternalTarget {
    EQUALIZER_EXTERNAL_NONE,
    EQUALIZER_EXTERNAL_RX,
    EQUALIZER_EXTERNAL_BPAR,
    EQUALIZER_EXTERNAL_SOUT,
    EQUALIZER_EXTERNAL_HOUT,
    EQUALIZER_EXTERNAL_ELAT,
    EQUALIZER_EXTERNAL_EMR,
    EQUALIZER_EXTERNAL_EML,
    EQUALIZER_EXTERNAL_EPR,
    EQUALIZER_EXTERNAL_EPL,
    EQUALIZER_EXTERNAL_EB,
};

typedef struct EqualizerWorkingRam EqualizerWorkingRam;

struct EqualizerWorkingRam {
    uint32_t words[EQUALIZER_WORKING_WORDS];
};

typedef struct EqualizerCombiner EqualizerCombiner;

struct EqualizerCombiner {
    uint8_t soft[EQUALIZER_COMBINER_SOFT_DELAY];
    uint8_t hard[EQUALIZER_COMBINER_HARD_DELAY];
    size_t soft_count;
    size_t hard_count;
    uint8_t last_output;
};

typedef struct EqualizerState EqualizerState;
typedef struct IfxDspEqualizer IfxDspEqualizer;

struct EqualizerState {
    uint16_t config2;
    uint16_t operation_config;
    uint16_t configured_count;
    uint16_t completed_count;
    uint16_t soft_scale;
    uint16_t signal_quality[16];
    uint32_t ram1[EQUALIZER_RAM1_ENTRIES];
    uint16_t ram2[EQUALIZER_RAM2_WORDS];
    EqualizerWorkingRam working[2];
    int16_t metrics[EQUALIZER_GMSK_STATES];
    uint32_t paths[EQUALIZER_GMSK_STATES];
    uint32_t survivor_paths[2][EQUALIZER_GMSK_STATES];
    uint8_t survivor_history[2][EQUALIZER_GMSK_STATES][EQUALIZER_HARD_HISTORY_WORDS];
    uint8_t combined_hard[EQUALIZER_HARD_HISTORY_WORDS];
    uint16_t gmsk_initial_paths[2][EQUALIZER_GMSK_STATES];
    uint16_t gmsk_survivors[2][EQUALIZER_GMSK_SIDE_SYMBOLS];
    uint8_t gmsk_hard[2][EQUALIZER_GMSK_PATH_BITS + EQUALIZER_GMSK_SIDE_SYMBOLS];
    size_t gmsk_segment_start[2];
    EqualizerCombiner combiner[2];
    EqualizerExternalTarget external_target;
    size_t external_pointer;
    size_t external_bank;
    size_t working_source_bank[2];
    size_t side_processed_count[2];
    size_t side_history_count[2];
    size_t processed_count;
    size_t signal_quality_pointer;
    size_t elapsed_cycles;
    bool external_high;
    bool context_valid[2];
    bool continuing;
    bool starting;
    bool active;
};

struct IfxDspEqualizer {
    DspPeripheral peripheral;
    bool edge_packed_output;
    qemu_irq irq;
    EqualizerState state;
};

#define TYPE_IFX_DSP_EQUALIZER "ifx-dsp-equalizer"
OBJECT_DECLARE_SIMPLE_TYPE(IfxDspEqualizer, IFX_DSP_EQUALIZER)

static void equalizer_reset_state(EqualizerState *state) {
    memset(state, 0, sizeof(*state));
    state->signal_quality_pointer = ARRAY_SIZE(state->signal_quality) - 1;
}

static void equalizer_reset_operation(EqualizerState *state) {
    state->config2 &= TEAK_EQ_CONF2_HW_ENA_EQ;
    state->operation_config = 0;
    state->configured_count = 0;
    state->completed_count = 0;
    memset(state->working_source_bank, 0, sizeof(state->working_source_bank));
    memset(state->side_processed_count, 0, sizeof(state->side_processed_count));
    memset(state->side_history_count, 0, sizeof(state->side_history_count));
    memset(state->context_valid, 0, sizeof(state->context_valid));
    memset(state->signal_quality, 0, sizeof(state->signal_quality));
    state->signal_quality_pointer = ARRAY_SIZE(state->signal_quality) - 1;
    state->processed_count = 0;
    state->elapsed_cycles = 0;
    state->external_high = false;
    state->continuing = false;
    state->starting = false;
    state->active = false;
}

static void equalizer_reset_registers(EqualizerState *state) {
    state->config2 = 0;
    state->operation_config = 0;
    state->configured_count = 0;
    state->completed_count = 0;
    state->soft_scale = 0;
    memset(state->signal_quality, 0, sizeof(state->signal_quality));
    memset(state->metrics, 0, sizeof(state->metrics));
    memset(state->paths, 0, sizeof(state->paths));
    memset(state->survivor_paths, 0, sizeof(state->survivor_paths));
    memset(state->survivor_history, 0, sizeof(state->survivor_history));
    memset(state->combined_hard, 0, sizeof(state->combined_hard));
    memset(state->gmsk_initial_paths, 0, sizeof(state->gmsk_initial_paths));
    memset(state->gmsk_survivors, 0, sizeof(state->gmsk_survivors));
    memset(state->gmsk_hard, 0, sizeof(state->gmsk_hard));
    memset(state->gmsk_segment_start, 0, sizeof(state->gmsk_segment_start));
    memset(state->combiner, 0, sizeof(state->combiner));
    state->external_target = EQUALIZER_EXTERNAL_NONE;
    state->external_pointer = 0;
    state->external_bank = 0;
    memset(state->working_source_bank, 0, sizeof(state->working_source_bank));
    memset(state->side_processed_count, 0, sizeof(state->side_processed_count));
    memset(state->side_history_count, 0, sizeof(state->side_history_count));
    memset(state->context_valid, 0, sizeof(state->context_valid));
    state->processed_count = 0;
    state->signal_quality_pointer = ARRAY_SIZE(state->signal_quality) - 1;
    state->elapsed_cycles = 0;
    state->external_high = false;
    state->continuing = false;
    state->starting = false;
    state->active = false;
}

static void equalizer_select_external(EqualizerState *state, uint16_t value) {
    if ((value & TEAK_EQ_CONF1_RES_EB_BASE) != 0) {
        state->external_target = EQUALIZER_EXTERNAL_EB;
    } else if ((value & TEAK_EQ_CONF1_RES_EPL_BASE) != 0) {
        state->external_target = EQUALIZER_EXTERNAL_EPL;
    } else if ((value & TEAK_EQ_CONF1_RES_EPR_BASE) != 0) {
        state->external_target = EQUALIZER_EXTERNAL_EPR;
    } else if ((value & TEAK_EQ_CONF1_RES_EML_BASE) != 0) {
        state->external_target = EQUALIZER_EXTERNAL_EML;
    } else if ((value & TEAK_EQ_CONF1_RES_EMR_BASE) != 0) {
        state->external_target = EQUALIZER_EXTERNAL_EMR;
    } else if ((value & TEAK_EQ_CONF1_RES_ELAT_BASE) != 0) {
        state->external_target = EQUALIZER_EXTERNAL_ELAT;
    } else if ((value & TEAK_EQ_CONF1_RES_HOUT_BASE) != 0) {
        state->external_target = EQUALIZER_EXTERNAL_HOUT;
    } else if ((value & TEAK_EQ_CONF1_RES_SOUT_BASE) != 0) {
        state->external_target = EQUALIZER_EXTERNAL_SOUT;
    } else if ((value & TEAK_EQ_CONF1_RES_BPAR_BASE) != 0) {
        state->external_target = EQUALIZER_EXTERNAL_BPAR;
    } else if ((value & TEAK_EQ_CONF1_RES_RX_BASE) != 0) {
        state->external_target = EQUALIZER_EXTERNAL_RX;
    } else {
        state->external_target = EQUALIZER_EXTERNAL_NONE;
    }

    state->external_pointer = 0;
    state->external_bank = (value & TEAK_EQ_CONF1_RES_RW1_RW2) != 0;
    state->external_high = false;
}

static uint16_t equalizer_working_read(const EqualizerState *state, size_t bank, size_t halfword) {
    uint32_t value = state->working[bank].words[halfword / 2];
    return (halfword & 1) != 0 ? (value >> 16) : value;
}

static void equalizer_working_write(EqualizerState *state, size_t bank, size_t halfword, uint16_t value) {
    uint32_t *word = &state->working[bank].words[halfword / 2];

    if ((halfword & 1) != 0) {
        *word = (*word & UINT16_MAX) | ((uint32_t) value << 16);
    } else {
        *word = (*word & ~UINT16_MAX) | value;
    }
}

static bool equalizer_external_working(const EqualizerState *state, size_t *word_base, size_t *word_count) {
    switch (state->external_target) {
        case EQUALIZER_EXTERNAL_EMR:
            *word_base = 0;
            *word_count = 16;
            return true;

        case EQUALIZER_EXTERNAL_EML:
            *word_base = 8;
            *word_count = 16;
            return true;

        case EQUALIZER_EXTERNAL_EPR:
            *word_base = 16;
            *word_count = 16;
            return true;

        case EQUALIZER_EXTERNAL_EPL:
            *word_base = 24;
            *word_count = 16;
            return true;

        case EQUALIZER_EXTERNAL_EB:
            *word_base = EQUALIZER_BRANCH_WORD_BASE;
            *word_count = 64;
            return true;

        case EQUALIZER_EXTERNAL_RX:
        case EQUALIZER_EXTERNAL_BPAR:
        case EQUALIZER_EXTERNAL_SOUT:
        case EQUALIZER_EXTERNAL_HOUT:
        case EQUALIZER_EXTERNAL_ELAT:
        case EQUALIZER_EXTERNAL_NONE:
            return false;
    }
    g_assert_not_reached();
}

static void equalizer_compact_history(EqualizerState *state, size_t side, size_t state_count) {
    size_t history_count = state->side_history_count[side];
    size_t retained_count = EQUALIZER_TRAINING_SYMBOLS + 1;

    for (size_t path = 0; path < state_count; path++) {
        uint8_t *history = state->survivor_history[side][path];

        memmove(history, history + history_count, retained_count);
        memset(history + retained_count, 0, sizeof(state->survivor_history[side][path]) - retained_count);
    }
    state->side_history_count[side] = 0;
}

static void equalizer_start(EqualizerState *state) {
    bool right = (state->config2 & TEAK_EQ_CONF2_EQ_RIGHT) != 0;
    bool edge = (state->config2 & TEAK_EQ_CONF2_EQ_EDGE) != 0;
    size_t side = right;
    size_t operation_count = state->configured_count == 0 ? 1 : state->configured_count;
    size_t metric_base = right ? 0 : 8;
    size_t path_base = right ? 16 : 24;
    size_t source_bank;
    size_t state_count = edge ? EQUALIZER_EDGE_STATES : EQUALIZER_GMSK_STATES;

    state->operation_config = state->config2;

    state->continuing = state->context_valid[side];
    if (!state->continuing) {
        source_bank = edge ? 1 : 0;
        state->working_source_bank[side] = source_bank;
        state->context_valid[side] = true;
    } else {
        source_bank = state->working_source_bank[side];
    }

    for (size_t i = 0; i < state_count; i++) {
        state->metrics[i] = equalizer_working_read(state, source_bank, metric_base * 2 + i);
        if (!edge) {
            state->paths[i] = (equalizer_working_read(state, source_bank, path_base * 2 + i) & EQUALIZER_GMSK_PATH_MASK);
        } else if (state->continuing) {
            state->paths[i] = state->survivor_paths[side][i];
        } else {
            state->paths[i] = (state->working[0].words[path_base + i] & EQUALIZER_PATH_MASK);
        }
    }

    if (!edge) {
        if (!state->continuing) {
            for (size_t i = 0; i < EQUALIZER_GMSK_STATES; i++)
                state->gmsk_initial_paths[side][i] = state->paths[i];
            memset(state->gmsk_hard[side], 0, sizeof(state->gmsk_hard[side]));
        }
        state->gmsk_segment_start[side] = state->side_processed_count[side];
    } else {
        size_t best_state = 0;

        for (size_t i = 1; i < state_count; i++) {
            if (state->metrics[i] < state->metrics[best_state])
                best_state = i;
        }

        if (state->continuing) {
            for (size_t i = 0; i < EQUALIZER_SYMBOLS; i++) {
                size_t source = state->side_history_count[side] + i;

                state->ram2[128 + i] = 0;
                state->combined_hard[i] = 0;

                if (source < EQUALIZER_HARD_HISTORY_WORDS) {
                    state->ram2[128 + i] = state->survivor_history[side][best_state][source];
                    state->combined_hard[i] = state->ram2[128 + i];
                }
            }
        } else {
            memset(state->survivor_history[side], 0, sizeof(state->survivor_history[side]));
            state->side_processed_count[side] = 0;
            state->side_history_count[side] = 0;
            memset(state->ram2 + 128, 0, EQUALIZER_SYMBOLS * sizeof(state->ram2[0]));

            for (size_t path = 0; path < EQUALIZER_EDGE_STATES; path++) {
                for (size_t group = 1; group < 7; group++) {
                    size_t output = EQUALIZER_TRAINING_SYMBOLS + 1 - group;
                    uint8_t symbol = ((state->paths[path] >> ((group - 1) * 3)) & 7);
                    state->survivor_history[side][path][output] = symbol;
                }
            }

            for (size_t i = 0; i < EQUALIZER_TRAINING_SYMBOLS + 1; i++)
                state->ram2[128 + i] = state->survivor_history[side][best_state][i];
            for (size_t i = 0; i < EQUALIZER_TRAINING_SYMBOLS + 1; i++)
                state->combined_hard[i] = state->ram2[128 + i];
        }
        if (state->continuing && state->side_history_count[side] + operation_count > EQUALIZER_SYMBOLS)
            equalizer_compact_history(state, side, state_count);
    }

    state->completed_count = 0;
    state->processed_count = 0;
    state->elapsed_cycles = 0;
    state->starting = true;
    state->active = true;
}

static uint32_t *equalizer_external_ram32(EqualizerState *state, size_t *word_count) {
    switch (state->external_target) {
        case EQUALIZER_EXTERNAL_RX:
            *word_count = EQUALIZER_RX_ENTRIES;
            return state->ram1 + EQUALIZER_BPAR_ENTRIES;

        case EQUALIZER_EXTERNAL_BPAR:
            *word_count = EQUALIZER_RAM1_ENTRIES;
            return state->ram1;

        case EQUALIZER_EXTERNAL_SOUT:
        case EQUALIZER_EXTERNAL_HOUT:
        case EQUALIZER_EXTERNAL_ELAT:
        case EQUALIZER_EXTERNAL_EMR:
        case EQUALIZER_EXTERNAL_EML:
        case EQUALIZER_EXTERNAL_EPR:
        case EQUALIZER_EXTERNAL_EPL:
        case EQUALIZER_EXTERNAL_EB:
        case EQUALIZER_EXTERNAL_NONE:
            *word_count = 0;
            return NULL;
    }
    g_assert_not_reached();
}

static uint16_t *equalizer_external_ram16(EqualizerState *state, size_t *word_count) {
    switch (state->external_target) {
        case EQUALIZER_EXTERNAL_SOUT:
            *word_count = 128;
            return state->ram2;

        case EQUALIZER_EXTERNAL_HOUT:
            *word_count = 64;
            return state->ram2 + 128;

        case EQUALIZER_EXTERNAL_ELAT:
            *word_count = 64;
            return state->ram2 + 192;

        case EQUALIZER_EXTERNAL_RX:
        case EQUALIZER_EXTERNAL_BPAR:
        case EQUALIZER_EXTERNAL_EMR:
        case EQUALIZER_EXTERNAL_EML:
        case EQUALIZER_EXTERNAL_EPR:
        case EQUALIZER_EXTERNAL_EPL:
        case EQUALIZER_EXTERNAL_EB:
        case EQUALIZER_EXTERNAL_NONE:
            *word_count = 0;
            return NULL;
    }
    g_assert_not_reached();
}

static uint8_t equalizer_apply_hard_sign(int8_t soft, bool negative) {
    if (negative)
        return soft < 0 ? (uint8_t) soft : UINT8_MAX;
    return soft > 0 ? (uint8_t) soft : 1;
}

static uint8_t equalizer_combine_soft(const EqualizerState *state, size_t source) {
    int8_t soft = (state->ram2[source / 2] >> ((source & 1) * 8));
    size_t hard_index = EQUALIZER_HARD_DELAY - EQUALIZER_SOFT_DELAY + source / 2;
    size_t bit = (source & 3);
    bool negative = hard_index < ARRAY_SIZE(state->combined_hard) && (state->combined_hard[hard_index] & BIT(bit)) != 0;

    return equalizer_apply_hard_sign(soft, negative);
}

static uint16_t equalizer_combine_pair(const EqualizerState *state, size_t high_source, size_t low_source) {
    uint8_t high = equalizer_combine_soft(state, high_source);
    uint8_t low = equalizer_combine_soft(state, low_source);
    return ((uint16_t) high << 8) | low;
}

static uint8_t equalizer_packed_combine_soft(const EqualizerState *state, int source) {
    int timestamp = source / 3;
    int bit = source % 3;

    if (bit < 0) {
        bit += 3;
        timestamp--;
    }

    int8_t soft = 0;
    if (source >= 0) {
        size_t soft_source = timestamp * 4 + bit;
        soft = (state->ram2[soft_source / 2] >> ((soft_source & 1) * 8));
    }

    int hard_index = timestamp + EQUALIZER_TRAINING_SYMBOLS;
    bool negative = hard_index >= 0 && hard_index < (int) ARRAY_SIZE(state->combined_hard) &&
        (state->combined_hard[hard_index] & BIT(bit)) != 0;
    return equalizer_apply_hard_sign(soft, negative);
}

static uint16_t equalizer_packed_combined_read(const EqualizerState *state, size_t word, bool segment) {
    size_t group_word = word % 4;

    if ((!segment && group_word == 3) || (segment && group_word == 1))
        return 0;

    size_t packed_word = word / 4 * 3;
    if (segment)
        packed_word += group_word == 0 ? 0 : group_word - 1;
    else
        packed_word += group_word;

    int source = (int) (packed_word * 2) - (segment ? 29 : 30);
    uint8_t high = equalizer_packed_combine_soft(state, source);
    uint8_t low = equalizer_packed_combine_soft(state, source + 1);
    return ((uint16_t) high << 8) | low;
}

static uint8_t equalizer_gmsk_hard_bit(const EqualizerState *state, size_t side, int symbol) {
    int index = symbol + (int) EQUALIZER_GMSK_PATH_BITS;

    if (index < 0 || index >= (int) ARRAY_SIZE(state->gmsk_hard[side]))
        return 0;
    return state->gmsk_hard[side][index];
}

static uint8_t equalizer_gmsk_combine_next(EqualizerState *state, size_t side, size_t byte) {
    EqualizerCombiner *combiner = &state->combiner[side];
    size_t position = state->gmsk_segment_start[side] + byte;
    int hard_symbol = (int) position - EQUALIZER_GMSK_OUTPUT_LEAD - EQUALIZER_GMSK_STATE_BITS;
    uint8_t output = 0;

    if (combiner->hard_count == EQUALIZER_COMBINER_HARD_DELAY) {
        int8_t soft = combiner->soft_count == EQUALIZER_COMBINER_SOFT_DELAY ? combiner->soft[0] : 0;
        output = equalizer_apply_hard_sign(soft, combiner->hard[0] != 0);
    }

    memmove(combiner->soft, combiner->soft + 1, EQUALIZER_COMBINER_SOFT_DELAY - 1);
    combiner->soft[EQUALIZER_COMBINER_SOFT_DELAY - 1] = (state->ram2[byte] & UINT8_MAX);
    combiner->soft_count = MIN(combiner->soft_count + 1, EQUALIZER_COMBINER_SOFT_DELAY);

    combiner->hard[0] = combiner->hard[1];
    combiner->hard[1] = equalizer_gmsk_hard_bit(state, side, hard_symbol);
    combiner->hard_count = MIN(combiner->hard_count + 1, EQUALIZER_COMBINER_HARD_DELAY);
    combiner->last_output = output;
    return output;
}

static uint16_t equalizer_gmsk_combined_read(EqualizerState *state, size_t word, bool right, bool segment) {
    bool pair_word = segment ? word == 1 || (word >= 4 && (word & 1) == 0) : (word & 1) != 0;
    uint8_t first;
    uint8_t second;

    if (segment && word == 2) {
        first = state->combiner[right].last_output;
        second = equalizer_gmsk_combine_next(state, right, word);
    } else if (pair_word) {
        first = equalizer_gmsk_combine_next(state, right, word - 1);
        second = equalizer_gmsk_combine_next(state, right, word);
    } else {
        return 0;
    }

    return right ? ((uint16_t) second << 8) | first : ((uint16_t) first << 8) | second;
}

static uint16_t equalizer_combined_read(IfxDspEqualizer *p, size_t word) {
    EqualizerState *state = &p->state;
    uint16_t config = state->operation_config != 0 ? state->operation_config : state->config2;
    bool segment = (config & TEAK_EQ_CONF2_S_SEG) != 0;
    bool right = (config & TEAK_EQ_CONF2_EQ_RIGHT) != 0;
    bool edge = (config & TEAK_EQ_CONF2_EQ_EDGE) != 0;
    if (word >= EQUALIZER_COMBINED_WORDS)
        return 0;
    if (edge && p->edge_packed_output)
        return equalizer_packed_combined_read(state, word, segment);
    if (!edge)
        return equalizer_gmsk_combined_read(state, word, right, (state->config2 & TEAK_EQ_CONF2_S_SEG) != 0);

    if (!segment) {
        size_t source_base = (state->side_processed_count[right] - state->configured_count) * 2;

        if (word == 3 || word == 5)
            return 0x0101;
        if (word == 7) {
            uint8_t soft = equalizer_combine_soft(state, source_base);

            return right ? (((uint16_t) soft << 8) | 1) : (0x0100 | soft);
        }
        if (word < 9 || (word & 1) == 0)
            return 0;
        if (right)
            return equalizer_combine_pair(state, source_base + word * 2 - 14, source_base + word * 2 - 16);
        return equalizer_combine_pair(state, source_base + word * 2 - 16, source_base + word * 2 - 14);
    }

    if (word == 1) {
        if (state->processed_count != 0)
            return 0;
        return equalizer_combine_pair(state, 178, 180);
    }
    if (word == 2) {
        uint8_t low = equalizer_combine_soft(state, 182);
        if (state->processed_count != 0)
            return low;
        return ((uint16_t) equalizer_combine_soft(state, 180) << 8) | low;
    }
    if (word == 4)
        return equalizer_combine_pair(state, 184, 186);
    if (word == 6)
        return equalizer_combine_pair(state, 188, 190);
    if (word < 8 || (word & 1) != 0)
        return 0;
    return equalizer_combine_pair(state, word * 2 - 16, word * 2 - 14);
}

static int16_t equalizer_saturate_int16(int32_t value) {
    if (value > INT16_MAX)
        return INT16_MAX;
    if (value < INT16_MIN)
        return INT16_MIN;
    return value;
}

static int32_t equalizer_arithmetic_shift_right(int32_t value, size_t shift) {
    if (value >= 0)
        return (value >> shift);
    return -((-value + (1 << shift) - 1) >> shift);
}

static int16_t equalizer_scale_soft(int16_t value, uint16_t scale) {
    uint16_t first_stage = (scale & UINT8_MAX);
    int32_t scaled = value;

    if ((scale & BIT(13)) != 0)
        scaled += equalizer_arithmetic_shift_right(value, 3);
    if ((scale & BIT(14)) != 0)
        scaled += equalizer_arithmetic_shift_right(value, 2);
    if ((scale & BIT(15)) != 0)
        scaled += equalizer_arithmetic_shift_right(value, 1);

    if (first_stage == UINT8_MAX) {
        scaled *= 2;
    } else if (first_stage != 0) {
        size_t shift = 0;
        for (size_t bit = 0; bit < 8; bit++) {
            if ((first_stage & BIT(bit)) != 0)
                shift = bit + 1;
        }
        scaled = equalizer_arithmetic_shift_right(scaled, shift);
    }
    if ((scale & BIT(8)) != 0)
        scaled = equalizer_arithmetic_shift_right(scaled, 3);

    uint16_t saturation = (scale & 0x1E00);
    int32_t limit = 127;

    if (saturation == 0x0200) {
        limit = 15;
    } else if (saturation == 0x0400) {
        limit = 31;
    } else if (saturation == 0x0800) {
        limit = 63;
    }

    if (scaled > limit)
        scaled = limit;
    if (scaled < -limit)
        scaled = -limit;
    return scaled;
}

static void equalizer_write_soft(EqualizerState *state, size_t offset, int16_t value) {
    uint16_t *word = &state->ram2[offset / 2];

    if ((offset & 1) != 0) {
        *word = (*word & UINT8_MAX) | ((value & UINT8_MAX) << 8);
    } else {
        *word = (*word & ~UINT8_MAX) | (value & UINT8_MAX);
    }
}

static uint16_t equalizer_branch_metric(const EqualizerState *state, size_t timestamp, uint32_t path, size_t next) {
    uint32_t received = state->ram1[EQUALIZER_BPAR_ENTRIES + timestamp % EQUALIZER_RX_ENTRIES];
    int16_t real = received;
    int16_t imaginary = (received >> 16);

    for (size_t group = 0; group < 7; group++) {
        size_t selector;

        if (group == 0) {
            selector = next;
        } else if (group < 6) {
            selector = ((path >> ((group - 1) * 3)) & 7);
        } else {
            selector = ((path >> 15) & 7);
        }

        uint32_t branch = state->ram1[group * EQUALIZER_EDGE_STATES + selector];
        real = equalizer_saturate_int16(real + (int16_t) branch);
        imaginary = equalizer_saturate_int16(imaginary + (int16_t) (branch >> 16));
    }

    uint32_t real_square = (int32_t) real * real;
    uint32_t imaginary_square = (int32_t) imaginary * imaginary;
    uint32_t distance = (real_square >> 10) + (imaginary_square >> 10);
    return ((distance >> 1) & 0x7FFF);
}

static uint16_t equalizer_gmsk_branch_metric(
    const EqualizerState *state,
    size_t timestamp,
    uint32_t path,
    size_t branch
) {
    uint32_t received = state->ram1[EQUALIZER_BPAR_ENTRIES + timestamp % EQUALIZER_RX_ENTRIES];
    uint32_t expected = state->ram1[((path & 0x1F) << 1) | branch];
    int16_t real = equalizer_saturate_int16((int16_t) received + (int16_t) expected);
    int16_t imaginary = equalizer_saturate_int16((int16_t) (received >> 16) + (int16_t) (expected >> 16));
    uint32_t real_square = (int32_t) real * real;
    uint32_t imaginary_square = (int32_t) imaginary * imaginary;
    uint32_t distance = (real_square >> 10) + (imaginary_square >> 10);

    return ((distance >> 1) & 0x7FFF);
}

static void equalizer_edge_step(EqualizerState *state, size_t timestamp) {
    int16_t candidates[EQUALIZER_EDGE_STATES][EQUALIZER_EDGE_STATES];
    uint16_t branch_metrics[EQUALIZER_EDGE_STATES][EQUALIZER_EDGE_STATES];
    int16_t next_metrics[EQUALIZER_EDGE_STATES];
    uint16_t survivor_branches[EQUALIZER_EDGE_STATES];
    uint32_t next_paths[EQUALIZER_EDGE_STATES];
    uint8_t next_history[EQUALIZER_EDGE_STATES][EQUALIZER_HARD_HISTORY_WORDS];
    uint8_t best_state = 0;
    bool right = (state->config2 & TEAK_EQ_CONF2_EQ_RIGHT) != 0;
    size_t side = right;
    size_t history_index = EQUALIZER_TRAINING_SYMBOLS + 1 + state->side_history_count[side] + timestamp;

    for (size_t next = 0; next < EQUALIZER_EDGE_STATES; next++) {
        size_t best_predecessor = 0;

        for (size_t previous = 0; previous < EQUALIZER_EDGE_STATES; previous++) {
            uint16_t branch = equalizer_branch_metric(state, timestamp, state->paths[previous], next);
            branch_metrics[next][previous] = branch;
            candidates[next][previous] = equalizer_saturate_int16(state->metrics[previous] + branch);
            if (candidates[next][previous] < candidates[next][best_predecessor])
                best_predecessor = previous;
        }

        next_metrics[next] = candidates[next][best_predecessor];
        survivor_branches[next] = branch_metrics[next][best_predecessor];
        next_paths[next] = (((state->paths[best_predecessor] << 3) | next) & EQUALIZER_PATH_MASK);
        memcpy(next_history[next], state->survivor_history[side][best_predecessor], history_index);
        next_history[next][history_index] = next;
        if (next_metrics[next] < next_metrics[best_state])
            best_state = next;
    }

    for (size_t bit = 0; bit < 3; bit++) {
        int16_t minimum[2] = { INT16_MAX, INT16_MAX };
        for (size_t next = 0; next < EQUALIZER_EDGE_STATES; next++) {
            for (size_t previous = 0; previous < EQUALIZER_EDGE_STATES; previous++) {
                size_t hypothesis = ((previous >> bit) & 1);
                if (candidates[next][previous] < minimum[hypothesis])
                    minimum[hypothesis] = candidates[next][previous];
            }
        }
        int16_t soft = equalizer_scale_soft(minimum[1] - minimum[0], state->soft_scale);
        equalizer_write_soft(state, timestamp * 4 + bit, soft);
    }
    equalizer_write_soft(state, timestamp * 4 + 3, 0);

    for (size_t next = 0; next < EQUALIZER_EDGE_STATES; next++)
        state->ram2[192 + next] = branch_metrics[next][EQUALIZER_EDGE_STATES - 1];

    size_t output_count = MIN(history_index + 1 - state->side_history_count[side], EQUALIZER_SYMBOLS);
    for (size_t i = 0; i < output_count; i++) {
        state->ram2[128 + i] = next_history[best_state][state->side_history_count[side] + i];
        state->combined_hard[i] = state->ram2[128 + i];
    }

    state->signal_quality[ARRAY_SIZE(state->signal_quality) - 1] = 3;

    size_t destination_bank = state->working_source_bank[side] ^ 1;
    size_t metric_base = right ? 0 : 8;
    size_t path_base = right ? 16 : 24;
    for (size_t i = 0; i < EQUALIZER_EDGE_STATES; i++) {
        state->metrics[i] = next_metrics[i];
        state->paths[i] = next_paths[i];
        equalizer_working_write(state, destination_bank, metric_base * 2 + i, next_metrics[i]);
        state->working[0].words[path_base + i] = next_paths[i];
        state->working[1].words[path_base + i] = next_paths[i];
        state->survivor_paths[side][i] = next_paths[i];
        memcpy(state->survivor_history[side][i], next_history[i], sizeof(next_history[i]));
    }

    size_t scratch_bank = destination_bank ^ 1;
    size_t scratch_base = EQUALIZER_BRANCH_WORD_BASE + side * EQUALIZER_EDGE_STATES;
    for (size_t i = 0; i < EQUALIZER_EDGE_STATES; i++) {
        uint32_t *scratch = &state->working[scratch_bank].words[scratch_base + i];
        *scratch = (*scratch & ~UINT16_MAX) | survivor_branches[EQUALIZER_SCRATCH_ORDER[i]];
    }

    state->working_source_bank[side] = destination_bank;
}

static void equalizer_gmsk_step(EqualizerState *state, size_t timestamp) {
    int16_t next_metrics[EQUALIZER_GMSK_STATES];
    uint32_t next_paths[EQUALIZER_GMSK_STATES];
    uint16_t odd_survivors = 0;
    int16_t minimum[2] = { INT16_MAX, INT16_MAX };
    bool right = (state->config2 & TEAK_EQ_CONF2_EQ_RIGHT) != 0;
    size_t side = right;

    for (size_t next = 0; next < EQUALIZER_GMSK_STATES; next++) {
        size_t branch = (next >> 3);
        size_t first = ((next & 7) << 1);
        size_t second = first + 1;
        uint16_t first_branch = equalizer_gmsk_branch_metric(state, timestamp, state->paths[first], branch);
        uint16_t second_branch = equalizer_gmsk_branch_metric(state, timestamp, state->paths[second], branch);
        int16_t first_metric = equalizer_saturate_int16(state->metrics[first] + first_branch);
        int16_t second_metric = equalizer_saturate_int16(state->metrics[second] + second_branch);
        bool odd = second_metric < first_metric;
        size_t previous = odd ? second : first;

        minimum[0] = MIN(minimum[0], first_metric);
        minimum[1] = MIN(minimum[1], second_metric);
        next_metrics[next] = MIN(first_metric, second_metric);
        next_paths[next] = (((state->paths[previous] << 1) | branch) & EQUALIZER_GMSK_PATH_MASK);
        if (odd)
            odd_survivors |= BIT(next);
    }

    int16_t soft = equalizer_scale_soft(minimum[1] - minimum[0], state->soft_scale);
    size_t symbol = state->side_processed_count[side] + timestamp;

    state->ram2[timestamp] = (soft & UINT8_MAX);
    state->signal_quality[MIN(abs(soft), (int) ARRAY_SIZE(state->signal_quality) - 1)]++;
    if (symbol < EQUALIZER_GMSK_SIDE_SYMBOLS)
        state->gmsk_survivors[side][symbol] = odd_survivors;

    size_t destination_bank = state->working_source_bank[side] ^ 1;
    size_t metric_base = right ? 0 : 8;
    size_t path_base = right ? 16 : 24;

    for (size_t next = 0; next < EQUALIZER_GMSK_STATES; next++) {
        state->metrics[next] = next_metrics[next];
        state->paths[next] = next_paths[next];
        equalizer_working_write(state, destination_bank, metric_base * 2 + next, next_metrics[next]);
        equalizer_working_write(state, destination_bank, path_base * 2 + next, next_paths[next]);
    }

    state->working_source_bank[side] = destination_bank;
}

static void equalizer_gmsk_trace_back(EqualizerState *state, size_t side) {
    size_t symbol_count = MIN(state->side_processed_count[side], EQUALIZER_GMSK_SIDE_SYMBOLS);
    uint8_t *hard = state->gmsk_hard[side];
    size_t survivor = 0;

    for (size_t i = 1; i < EQUALIZER_GMSK_STATES; i++) {
        if (state->metrics[i] < state->metrics[survivor])
            survivor = i;
    }

    for (size_t symbol = symbol_count; symbol-- > 0;) {
        size_t odd = ((state->gmsk_survivors[side][symbol] >> survivor) & 1);

        hard[EQUALIZER_GMSK_PATH_BITS + symbol] = (survivor >> 3);
        survivor = ((survivor & 7) << 1) | odd;
    }

    uint16_t initial_path = state->gmsk_initial_paths[side][survivor];

    for (size_t bit = 0; bit < EQUALIZER_GMSK_PATH_BITS; bit++)
        hard[EQUALIZER_GMSK_PATH_BITS - 1 - bit] = ((initial_path >> bit) & 1);
}

static void equalizer_gmsk_write_hard_output(EqualizerState *state, size_t side) {
    int first_symbol = (int) state->gmsk_segment_start[side] - EQUALIZER_GMSK_OUTPUT_LEAD - EQUALIZER_GMSK_STATE_BITS;
    size_t output_count = MIN(state->processed_count + EQUALIZER_GMSK_OUTPUT_LEAD, EQUALIZER_HOUT_WORDS);

    for (size_t i = 0; i < output_count; i++)
        state->ram2[128 + i] = equalizer_gmsk_hard_bit(state, side, first_symbol + (int) i);
}

static void equalizer_complete(EqualizerState *state) {
    bool right = (state->config2 & TEAK_EQ_CONF2_EQ_RIGHT) != 0;
    bool edge = (state->config2 & TEAK_EQ_CONF2_EQ_EDGE) != 0;

    state->side_processed_count[right] += state->processed_count;
    state->side_history_count[right] += state->processed_count;
    if (!edge) {
        equalizer_gmsk_trace_back(state, right);
        equalizer_gmsk_write_hard_output(state, right);
    }

    state->active = false;
    state->config2 &= ~TEAK_EQ_CONF2_EQ_ON;
    state->completed_count = edge ? state->configured_count : 0;
}

static void equalizer_advance_timestamp(EqualizerState *state) {
    size_t count = state->configured_count == 0 ? 1 : state->configured_count;

    if ((state->config2 & TEAK_EQ_CONF2_EQ_EDGE) != 0) {
        equalizer_edge_step(state, state->processed_count);
    } else {
        equalizer_gmsk_step(state, state->processed_count);
    }

    state->processed_count++;
    state->completed_count = state->processed_count;

    if (state->processed_count >= count)
        equalizer_complete(state);
}

static void equalizer_advance(EqualizerState *state, size_t cycles) {
    if (!state->active)
        return;

    state->elapsed_cycles += cycles;

    while (state->active && state->elapsed_cycles >= EQUALIZER_TIMESTAMP_CYCLES) {
        state->elapsed_cycles -= EQUALIZER_TIMESTAMP_CYCLES;
        if (state->starting) {
            state->starting = false;
            state->config2 &= ~TEAK_EQ_CONF2_EQ_ON;
        } else {
            equalizer_advance_timestamp(state);
        }
    }
}

static void equalizer_arm(IfxDspEqualizer *p) {
    const EqualizerState *state = &p->state;
    size_t timestamps = state->configured_count > state->processed_count ?
        state->configured_count - state->processed_count : 1;

    if (!state->active) {
        dsp_peripheral_arm_event(&p->peripheral, SIZE_MAX);
        return;
    }
    if (state->starting)
        timestamps++;
    dsp_peripheral_arm_event(&p->peripheral, timestamps * EQUALIZER_TIMESTAMP_CYCLES - state->elapsed_cycles);
}

static void equalizer_update(DspPeripheral *peripheral) {
    IfxDspEqualizer *p = container_of(peripheral, IfxDspEqualizer, peripheral);
    size_t cycles = dsp_peripheral_take_cycles(peripheral);

    if (!p->state.active)
        return;
    equalizer_advance(&p->state, cycles);
    if (!p->state.active)
        qemu_irq_pulse(p->irq);
    equalizer_arm(p);
}

static bool equalizer_is_active(DspPeripheral *peripheral) {
    return container_of(peripheral, IfxDspEqualizer, peripheral)->state.active;
}

static uint64_t equalizer_read(void *opaque, hwaddr address, unsigned _size) {
    IfxDspEqualizer *p = opaque;
    EqualizerState *state = &p->state;
    uint16_t offset = address / sizeof(uint16_t);
    uint16_t value = 0;

    equalizer_update(&p->peripheral);
    switch (offset) {
        case TEAK_EQ_CONF2:
            value = state->config2;
            break;

        case TEAK_EQ_STATUS:
            value = state->active ? TEAK_EQ_STATUS_EQ_BUSY : 0;
            break;

        case TEAK_EQ_CONF_CNT:
            value = state->configured_count;
            break;

        case TEAK_EQ_STAT_CNT:
            value = state->completed_count;
            break;

        case TEAK_EQ_SC_SOUT:
            value = state->soft_scale;
            break;

        case TEAK_EQ_SQUAL:
            value = state->signal_quality[state->signal_quality_pointer];
            state->signal_quality_pointer = (state->signal_quality_pointer - 1) % ARRAY_SIZE(state->signal_quality);
            break;
    }

    dsp_peripheral_debug_io(&p->peripheral, offset, value, false);
    return value;
}

static void equalizer_write(void *opaque, hwaddr address, uint64_t value, unsigned _size) {
    IfxDspEqualizer *p = opaque;
    EqualizerState *state = &p->state;
    uint16_t offset = address / sizeof(uint16_t);

    equalizer_update(&p->peripheral);
    switch (offset) {
        case TEAK_EQ_CONF1:
            equalizer_select_external(state, value);
            break;

        case TEAK_EQ_CONF2:
            if ((value & TEAK_EQ_CONF2_RES_ALL) != 0) {
                equalizer_reset_registers(state);
            } else {
                bool enabled = (value & TEAK_EQ_CONF2_HW_ENA_EQ) != 0;
                bool start_requested = (value & TEAK_EQ_CONF2_EQ_ON) != 0;

                state->config2 = (value & ~TEAK_EQ_CONF2_RES_EQ);

                if ((value & TEAK_EQ_CONF2_RES_EQ) != 0)
                    equalizer_reset_operation(state);
                if (enabled && start_requested)
                    equalizer_start(state);
            }
            break;

        case TEAK_EQ_CONF_CNT:
            state->configured_count = (value & TEAK_EQ_CONF_CNT_C_EQ);
            break;

        case TEAK_EQ_SC_SOUT:
            state->soft_scale = value;
            break;
    }

    equalizer_arm(p);
    dsp_peripheral_debug_io(&p->peripheral, offset, value, true);
}

static const MemoryRegionOps equalizer_mmio_ops = {
    .read = equalizer_read,
    .write = equalizer_write,
    .endianness = DEVICE_LITTLE_ENDIAN,
    .valid = {
        .min_access_size = 2,
        .max_access_size = 2,
    },
};

static uint64_t equalizer_external_read(void *opaque, hwaddr _address, unsigned _size) {
    IfxDspEqualizer *p = opaque;
    EqualizerState *state = &p->state;

    equalizer_update(&p->peripheral);

    size_t word_count;
    uint16_t *ram16 = equalizer_external_ram16(state, &word_count);

    if (ram16 != NULL) {
        bool packed = (state->config2 & TEAK_EQ_CONF2_PC_EQ_1) != 0;
        bool combined = state->external_target == EQUALIZER_EXTERNAL_SOUT &&
            (state->config2 & TEAK_EQ_CONF2_S_COMB) != 0;
        uint16_t value;

        if (combined)
            return equalizer_combined_read(p, state->external_pointer++);
        if (state->external_pointer >= word_count)
            return 0;

        value = ram16[state->external_pointer];
        if (!packed) {
            state->external_pointer++;
            return value;
        }
        value = state->external_high ? (value >> 8) : (value & UINT8_MAX);
        state->external_high = !state->external_high;
        if (!state->external_high)
            state->external_pointer++;
        return (uint16_t) (int16_t) (int8_t) value;
    }

    size_t working_word_base;

    if (equalizer_external_working(state, &working_word_base, &word_count)) {
        bool packed = (state->config2 & TEAK_EQ_CONF2_PC_EQ_0) != 0;
        size_t halfword;

        if (state->external_pointer >= word_count)
            return 0;
        if (packed) {
            halfword = working_word_base * 2 + state->external_pointer++;
            return equalizer_working_read(state, state->external_bank, halfword);
        }

        size_t word = working_word_base + state->external_pointer++;

        if (word >= EQUALIZER_WORKING_WORDS)
            return 0;
        return state->working[state->external_bank].words[word];
    }

    uint32_t *ram32 = equalizer_external_ram32(state, &word_count);
    bool packed = (state->config2 & TEAK_EQ_CONF2_PC_EQ_0) != 0;
    uint32_t value;

    if (ram32 == NULL || state->external_pointer >= word_count)
        return 0;
    value = ram32[state->external_pointer];
    if (!packed) {
        state->external_pointer++;
        return value;
    }
    value = state->external_high ? (value >> 16) : (value & UINT16_MAX);
    state->external_high = !state->external_high;
    if (!state->external_high)
        state->external_pointer++;
    return value;
}

static void equalizer_external_write(void *opaque, hwaddr _address, uint64_t value, unsigned _size) {
    IfxDspEqualizer *p = opaque;
    EqualizerState *state = &p->state;

    equalizer_update(&p->peripheral);

    size_t word_count;
    uint16_t *ram16 = equalizer_external_ram16(state, &word_count);

    if (ram16 != NULL) {
        bool packed = (state->config2 & TEAK_EQ_CONF2_PC_EQ_1) != 0;

        if (state->external_pointer >= word_count)
            return;

        if (!packed) {
            ram16[state->external_pointer++] = value;
            return;
        }

        if (state->external_high) {
            ram16[state->external_pointer] &= UINT8_MAX;
            ram16[state->external_pointer] |= ((value & UINT8_MAX) << 8);
        } else {
            ram16[state->external_pointer] = (value & UINT8_MAX);
        }
        state->external_high = !state->external_high;
        if (!state->external_high)
            state->external_pointer++;
        return;
    }

    size_t working_word_base;

    if (equalizer_external_working(state, &working_word_base, &word_count)) {
        bool packed = (state->config2 & TEAK_EQ_CONF2_PC_EQ_0) != 0;
        size_t halfword;

        if (state->external_pointer >= word_count)
            return;

        if (packed) {
            halfword = working_word_base * 2 + state->external_pointer++;
            equalizer_working_write(state, state->external_bank, halfword, value);
            return;
        }

        size_t word = working_word_base + state->external_pointer++;

        if (word >= EQUALIZER_WORKING_WORDS)
            return;
        state->working[state->external_bank].words[word] = value;
        return;
    }

    uint32_t *ram32 = equalizer_external_ram32(state, &word_count);
    bool packed = (state->config2 & TEAK_EQ_CONF2_PC_EQ_0) != 0;

    if (ram32 == NULL || state->external_pointer >= word_count)
        return;

    if (!packed) {
        ram32[state->external_pointer++] = value;
        return;
    }
    if (state->external_high) {
        ram32[state->external_pointer] &= UINT16_MAX;
        ram32[state->external_pointer] |= ((uint32_t) value << 16);
    } else {
        ram32[state->external_pointer] = value;
    }
    state->external_high = !state->external_high;
    if (!state->external_high)
        state->external_pointer++;
}

static const MemoryRegionOps equalizer_external_ops = {
    .read = equalizer_external_read,
    .write = equalizer_external_write,
    .endianness = DEVICE_LITTLE_ENDIAN,
    .valid = {
        .min_access_size = 2,
        .max_access_size = 2,
    },
};

static void equalizer_reset(DeviceState *dev) {
    equalizer_reset_state(&IFX_DSP_EQUALIZER(dev)->state);
}

static const Property equalizer_properties[] = {
    /* The soft bits of EDGE fill three of every four combined words. */
    DEFINE_PROP_BOOL("edge-packed-output", IfxDspEqualizer, edge_packed_output, false),
};

static void equalizer_init(Object *obj) {
    qdev_init_gpio_out_named(DEVICE(obj), &IFX_DSP_EQUALIZER(obj)->irq, "IRQ", 1);
}

static void equalizer_class_init(ObjectClass *klass, const void *_data) {
    DspPeripheralClass *class = IFX_DSP_PERIPHERAL_CLASS(klass);

    class->mmio_ops = &equalizer_mmio_ops;
    class->external_ops = &equalizer_external_ops;
    class->external_count = 1;
    class->update = equalizer_update;
    class->is_active = equalizer_is_active;
    device_class_set_legacy_reset(DEVICE_CLASS(klass), equalizer_reset);
    device_class_set_props(DEVICE_CLASS(klass), equalizer_properties);
}

static const TypeInfo equalizer_info = {
    .name = TYPE_IFX_DSP_EQUALIZER,
    .parent = TYPE_IFX_DSP_PERIPHERAL,
    .instance_size = sizeof(IfxDspEqualizer),
    .instance_init = equalizer_init,
    .class_init = equalizer_class_init,
};

static void equalizer_register_types(void) {
    type_register_static(&equalizer_info);
}
type_init(equalizer_register_types)
