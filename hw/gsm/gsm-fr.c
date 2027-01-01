/* SPDX-License-Identifier: GPL-2.0-or-later */
#include "qemu/osdep.h"
#include "qemu/host-utils.h"

#include "hw/gsm/gsm-fr.h"

#define GSM_FR_LAG_MIN GSM_FR_SUBFRAME_SAMPLES
#define GSM_FR_LAG_BITS 7
#define GSM_FR_GAIN_BITS 2
#define GSM_FR_GRID_BITS 2
#define GSM_FR_BLOCK_AMPLITUDE_BITS 6
#define GSM_FR_PULSE_BITS 3
#define GSM_FR_PULSE_SPACING 3
#define GSM_FR_GRIDS 4
#define GSM_FR_GAINS 4
#define GSM_FR_MANTISSAS 8
#define GSM_FR_WEIGHTING_TAPS 11
/* 46.010 5.2.2 and 5.2.3: the coefficients of the offset compensation and the preemphasis, in Q15. */
#define GSM_FR_OFFSET_POLE 32735
#define GSM_FR_PREEMPHASIS 28180
/* 46.011 6: the block amplitude of a repeated frame falls by this step, down to the silence frame. */
#define GSM_FR_MUTING_STEP 4

typedef struct GSMFrLarCoding GSMFrLarCoding;
typedef struct GSMFrSegment GSMFrSegment;
typedef struct GSMFrAmplitude GSMFrAmplitude;

/* 46.010 tables 5.1 and 5.2: the quantizer of a log area ratio. */
struct GSMFrLarCoding {
    uint8_t bits;
    int16_t scale;
    int16_t inverse_scale;
    int16_t offset;
    int8_t minimum;
    int8_t maximum;
};

/* 46.010 table 3.2: the shares of the log area ratios of this frame and of the one before, in quarters. */
struct GSMFrSegment {
    uint8_t length;
    uint8_t quarters;
};

struct GSMFrAmplitude {
    int exponent;
    int mantissa;
};

static const GSMFrLarCoding GSM_FR_LAR_CODINGS[GSM_FR_LAR_COUNT] = {
    { 6, 20480, 13107, 0, -32, 31 },
    { 6, 20480, 13107, 0, -32, 31 },
    { 5, 20480, 13107, 2048, -16, 15 },
    { 5, 20480, 13107, -2560, -16, 15 },
    { 4, 13964, 19223, 94, -8, 7 },
    { 4, 15360, 17476, -1792, -8, 7 },
    { 3, 8534, 31454, -341, -4, 3 },
    { 3, 9036, 29708, -1144, -4, 3 },
};

static const GSMFrSegment GSM_FR_SEGMENTS[] = { { 13, 1 }, { 14, 2 }, { 13, 3 }, { 120, 4 } };
static const int16_t GSM_FR_GAIN_LIMITS[GSM_FR_GAINS - 1] = { 6554, 16384, 26214 };
static const int16_t GSM_FR_GAIN_LEVELS[GSM_FR_GAINS] = { 3277, 11469, 21299, 32767 };
static const int16_t GSM_FR_WEIGHTING[GSM_FR_WEIGHTING_TAPS] = {
    -134, -374, 0, 2054, 5741, 8192, 5741, 2054, 0, -374, -134,
};
static const int16_t GSM_FR_INVERSE_MANTISSAS[GSM_FR_MANTISSAS] = {
    29128, 26215, 23832, 21846, 20165, 18725, 17476, 16384,
};
static const int16_t GSM_FR_MANTISSA_LEVELS[GSM_FR_MANTISSAS] = {
    18431, 20479, 22527, 24575, 26623, 28671, 30719, 32767,
};

/* 46.011 table 1. */
static const GSMFrParameters GSM_FR_SILENCE = {
    .lars = { 42, 39, 21, 10, 9, 4, 3, 2 },
    .subframes = {
        [0 ... GSM_FR_SUBFRAMES - 1] = {
            .lag = GSM_FR_LAG_MIN,
            .grid = 1,
            .pulses = { 3, 4, 3, 4, 4, 3, 3, 3, 3, 4, 4, 3, 3 },
        },
    },
};

/* 46.010 5.1: the saturating 16-bit arithmetic of the codec. */
static int16_t gsm_fr_saturate(int32_t value) {
    return MIN(MAX(value, INT16_MIN), INT16_MAX);
}

static int32_t gsm_fr_saturate_long(int64_t value) {
    return MIN(MAX(value, INT32_MIN), INT32_MAX);
}

static int16_t gsm_fr_add(int16_t a, int16_t b) {
    return gsm_fr_saturate(a + b);
}

static int16_t gsm_fr_sub(int16_t a, int16_t b) {
    return gsm_fr_saturate(a - b);
}

static int16_t gsm_fr_mult(int16_t a, int16_t b) {
    return gsm_fr_saturate((a * b) >> 15);
}

static int16_t gsm_fr_mult_round(int16_t a, int16_t b) {
    return gsm_fr_saturate((a * b + (1 << 14)) >> 15);
}

static int16_t gsm_fr_abs(int16_t value) {
    return gsm_fr_saturate(abs(value));
}

/* 46.010 5.1: the left shift that normalizes a positive 32-bit number. */
static int gsm_fr_norm(int32_t value) {
    return clz32(value) - 1;
}

static int16_t gsm_fr_max_magnitude(const int16_t *samples, size_t count, size_t step) {
    int16_t maximum = 0;

    for (size_t i = 0; i < count; i++)
        maximum = MAX(maximum, gsm_fr_abs(samples[i * step]));
    return maximum;
}

/* 46.010 5.1: @numerator / @denominator in Q15 with 0 <= @numerator <= @denominator. */
static int16_t gsm_fr_divide(int16_t numerator, int16_t denominator) {
    return numerator == denominator ? INT16_MAX : ((int32_t) numerator << 15) / denominator;
}

/* 46.010 5.2.1 to 5.2.3: scaling, offset compensation and preemphasis. */
static void gsm_fr_preprocess(GSMFrEncoder *encoder, const int16_t *samples, int16_t speech[GSM_FR_FRAME_SAMPLES]) {
    for (size_t i = 0; i < GSM_FR_FRAME_SAMPLES; i++) {
        int16_t input = (samples[i] >> 3) * 4;
        int32_t difference = (input - encoder->offset_input) * (1 << 15);
        int16_t high = encoder->offset_output >> 15;
        int16_t low = encoder->offset_output - high * (1 << 15);

        encoder->offset_input = input;
        difference += gsm_fr_mult_round(low, GSM_FR_OFFSET_POLE);
        encoder->offset_output = gsm_fr_saturate_long((int64_t) high * GSM_FR_OFFSET_POLE + difference);

        int16_t emphasis = gsm_fr_mult_round(encoder->preemphasis, -GSM_FR_PREEMPHASIS);
        encoder->preemphasis = gsm_fr_saturate_long((int64_t) encoder->offset_output + (1 << 14)) >> 15;
        speech[i] = gsm_fr_add(encoder->preemphasis, emphasis);
    }
}

/* 46.010 5.2.4. It also drops the low bits of @speech that the scaling loses, as the reference does. */
static void gsm_fr_autocorrelate(int16_t speech[GSM_FR_FRAME_SAMPLES], int32_t acf[GSM_FR_LAR_COUNT + 1]) {
    int16_t maximum = gsm_fr_max_magnitude(speech, GSM_FR_FRAME_SAMPLES, 1);
    int shift = maximum ? MAX(4 - gsm_fr_norm(maximum << 16), 0) : 0;

    if (shift) {
        for (size_t i = 0; i < GSM_FR_FRAME_SAMPLES; i++)
            speech[i] = gsm_fr_mult_round(speech[i], (1 << 14) >> (shift - 1));
    }
    for (size_t lag = 0; lag <= GSM_FR_LAR_COUNT; lag++) {
        acf[lag] = 0;
        for (size_t i = lag; i < GSM_FR_FRAME_SAMPLES; i++)
            acf[lag] += speech[i] * speech[i - lag];
        acf[lag] *= 2;
    }
    if (shift) {
        for (size_t i = 0; i < GSM_FR_FRAME_SAMPLES; i++)
            speech[i] *= 1 << shift;
    }
}

/* 46.010 5.2.5: the Schur recursion. */
static void gsm_fr_reflect(const int32_t acf[GSM_FR_LAR_COUNT + 1], int16_t reflection[GSM_FR_LAR_COUNT]) {
    int16_t p[GSM_FR_LAR_COUNT + 1];
    int16_t k[GSM_FR_LAR_COUNT + 1];

    memset(reflection, 0, GSM_FR_LAR_COUNT * sizeof(*reflection));
    if (!acf[0])
        return;
    int shift = gsm_fr_norm(acf[0]);
    for (size_t i = 0; i <= GSM_FR_LAR_COUNT; i++)
        p[i] = k[i] = (int32_t) ((uint32_t) acf[i] << shift) >> 16;

    for (size_t n = 0; n < GSM_FR_LAR_COUNT; n++) {
        int16_t magnitude = gsm_fr_abs(p[1]);
        if (p[0] < magnitude)
            return;
        int16_t r = gsm_fr_divide(magnitude, p[0]);
        if (p[1] > 0)
            r = -r;
        reflection[n] = r;

        p[0] = gsm_fr_add(p[0], gsm_fr_mult_round(p[1], r));
        for (size_t m = 1; m < GSM_FR_LAR_COUNT - n; m++) {
            p[m] = gsm_fr_add(p[m + 1], gsm_fr_mult_round(k[m], r));
            k[m] = gsm_fr_add(k[m], gsm_fr_mult_round(p[m + 1], r));
        }
    }
}

/* 46.010 5.2.6 and 5.2.7. */
static uint8_t gsm_fr_lar_encode(int16_t reflection, const GSMFrLarCoding *coding) {
    int16_t magnitude = gsm_fr_abs(reflection);
    int16_t lar;

    if (magnitude < 22118) {
        lar = magnitude >> 1;
    } else if (magnitude < 31130) {
        lar = magnitude - 11059;
    } else {
        lar = (magnitude - 26112) * 4;
    }
    if (reflection < 0)
        lar = -lar;
    int16_t scaled = gsm_fr_add(gsm_fr_add(gsm_fr_mult(coding->scale, lar), coding->offset), 256);
    int quantized = scaled >> 9;
    return MIN(MAX(quantized, coding->minimum), coding->maximum) - coding->minimum;
}

/* 46.010 5.2.8. */
static int16_t gsm_fr_lar_decode(uint8_t code, const GSMFrLarCoding *coding) {
    int16_t value = gsm_fr_sub((code + coding->minimum) * (1 << 10), coding->offset * 2);

    value = gsm_fr_mult_round(coding->inverse_scale, value);
    return gsm_fr_add(value, value);
}

/* 46.010 5.2.9.1: the share of a log area ratio in a segment, each quarter and half rounded on its own. */
static int16_t gsm_fr_lar_share(int16_t lar, unsigned quarters) {
    if (quarters == 4)
        return lar;
    return ((quarters & 1) ? lar >> 2 : 0) + ((quarters & 2) ? lar >> 1 : 0);
}

/* 46.010 5.2.9.2. */
static int16_t gsm_fr_lar_to_reflection(int16_t lar) {
    int16_t magnitude = gsm_fr_abs(lar);
    int16_t reflection;

    if (magnitude < 11059) {
        reflection = magnitude * 2;
    } else if (magnitude < 20070) {
        reflection = magnitude + 11059;
    } else {
        reflection = gsm_fr_add(magnitude >> 2, 26112);
    }
    return lar < 0 ? -reflection : reflection;
}

static void gsm_fr_interpolate(
    const int16_t previous[GSM_FR_LAR_COUNT],
    const int16_t current[GSM_FR_LAR_COUNT],
    unsigned quarters,
    int16_t reflection[GSM_FR_LAR_COUNT]
) {
    for (size_t i = 0; i < GSM_FR_LAR_COUNT; i++) {
        reflection[i] = gsm_fr_lar_to_reflection(gsm_fr_add(gsm_fr_lar_share(previous[i], 4 - quarters),
            gsm_fr_lar_share(current[i], quarters)));
    }
}

/* 46.010 5.2.10: replace @samples by the short term residual. */
static void gsm_fr_short_term_analyze(
    int16_t state[GSM_FR_LAR_COUNT],
    const int16_t reflection[GSM_FR_LAR_COUNT],
    int16_t *samples,
    size_t count
) {
    for (size_t k = 0; k < count; k++) {
        int16_t forward = samples[k];
        int16_t delayed = samples[k];

        for (size_t i = 0; i < GSM_FR_LAR_COUNT; i++) {
            int16_t backward = state[i];
            state[i] = delayed;
            delayed = gsm_fr_add(backward, gsm_fr_mult_round(reflection[i], forward));
            forward = gsm_fr_add(forward, gsm_fr_mult_round(reflection[i], backward));
        }
        samples[k] = forward;
    }
}

/* 46.010 5.3.4: replace the residual @samples by speech. */
static void gsm_fr_short_term_synthesize(
    int16_t state[GSM_FR_LAR_COUNT + 1],
    const int16_t reflection[GSM_FR_LAR_COUNT],
    int16_t *samples,
    size_t count
) {
    for (size_t k = 0; k < count; k++) {
        int16_t value = samples[k];

        for (size_t i = GSM_FR_LAR_COUNT; i-- > 0;) {
            value = gsm_fr_sub(value, gsm_fr_mult_round(reflection[i], state[i]));
            state[i + 1] = gsm_fr_add(state[i], gsm_fr_mult_round(reflection[i], value));
        }
        state[0] = value;
        samples[k] = value;
    }
}

/* 46.010 5.2.11: the lag and the gain of the long term predictor for the residual @residual. */
static void gsm_fr_long_term_search(
    const GSMFrLongTerm *long_term,
    const int16_t residual[GSM_FR_SUBFRAME_SAMPLES],
    GSMFrSubframe *subframe
) {
    const int16_t *history = &long_term->residual[GSM_FR_LAG_MAX];
    int16_t maximum = gsm_fr_max_magnitude(residual, GSM_FR_SUBFRAME_SAMPLES, 1);
    int shift = maximum ? MAX(6 - gsm_fr_norm(maximum << 16), 0) : 0;
    int32_t best = 0;

    subframe->lag = GSM_FR_LAG_MIN;
    subframe->gain = 0;
    for (int lag = GSM_FR_LAG_MIN; lag <= GSM_FR_LAG_MAX; lag++) {
        int32_t correlation = 0;
        for (int k = 0; k < GSM_FR_SUBFRAME_SAMPLES; k++)
            correlation += (residual[k] >> shift) * history[k - lag];
        if (correlation > best) {
            best = correlation;
            subframe->lag = lag;
        }
    }
    best = (best * 2) >> (6 - shift);
    if (!best)
        return;

    int32_t power = 0;
    for (int k = 0; k < GSM_FR_SUBFRAME_SAMPLES; k++) {
        int16_t sample = history[k - subframe->lag] >> 3;
        power += sample * sample;
    }
    power *= 2;
    if (best >= power) {
        subframe->gain = GSM_FR_GAINS - 1;
        return;
    }
    int normalization = gsm_fr_norm(power);
    int16_t correlation_high = (best << normalization) >> 16;
    int16_t power_high = (power << normalization) >> 16;
    while (subframe->gain < ARRAY_SIZE(GSM_FR_GAIN_LIMITS) &&
        correlation_high > gsm_fr_mult(power_high, GSM_FR_GAIN_LIMITS[subframe->gain])) {
        subframe->gain++;
    }
}

/* 46.010 5.2.12 and 5.3.2: the prediction of the residual. */
static void gsm_fr_long_term_predict(
    const GSMFrLongTerm *long_term,
    uint8_t lag,
    uint8_t gain,
    int16_t prediction[GSM_FR_SUBFRAME_SAMPLES]
) {
    for (size_t k = 0; k < GSM_FR_SUBFRAME_SAMPLES; k++) {
        prediction[k] = gsm_fr_mult_round(GSM_FR_GAIN_LEVELS[gain],
            long_term->residual[GSM_FR_LAG_MAX + k - lag]);
    }
}

/* 46.010 5.2.18: append the reconstructed residual of a subframe to the history. */
static void gsm_fr_long_term_append(
    GSMFrLongTerm *long_term,
    const int16_t excitation[GSM_FR_SUBFRAME_SAMPLES],
    const int16_t prediction[GSM_FR_SUBFRAME_SAMPLES]
) {
    memmove(long_term->residual, &long_term->residual[GSM_FR_SUBFRAME_SAMPLES],
        (GSM_FR_LAG_MAX - GSM_FR_SUBFRAME_SAMPLES) * sizeof(*long_term->residual));
    for (size_t k = 0; k < GSM_FR_SUBFRAME_SAMPLES; k++) {
        long_term->residual[GSM_FR_LAG_MAX - GSM_FR_SUBFRAME_SAMPLES + k] =
            gsm_fr_add(excitation[k], prediction[k]);
    }
}

/* 46.010 5.2.15: the exponent and the mantissa of a coded block amplitude. */
static GSMFrAmplitude gsm_fr_amplitude_decode(uint8_t code) {
    GSMFrAmplitude amplitude = { .exponent = code > 15 ? (code >> 3) - 1 : 0 };

    amplitude.mantissa = code - (amplitude.exponent << 3);
    if (!amplitude.mantissa)
        return (GSMFrAmplitude) { .exponent = -4, .mantissa = 7 };
    while (amplitude.mantissa <= 7) {
        amplitude.mantissa = (amplitude.mantissa << 1) | 1;
        amplitude.exponent--;
    }
    amplitude.mantissa -= 8;
    return amplitude;
}

static uint8_t gsm_fr_amplitude_encode(int16_t maximum) {
    int exponent = maximum >> 9 ? 32 - clz32(maximum >> 9) : 0;

    return (maximum >> (exponent + 5)) + (exponent << 3);
}

/* 46.010 5.2.13 to 5.2.15: weight the prediction error, choose the grid of pulses with the most energy, code it. */
static void gsm_fr_excitation_encode(const int16_t error[GSM_FR_SUBFRAME_SAMPLES], GSMFrSubframe *subframe) {
    int16_t weighted[GSM_FR_SUBFRAME_SAMPLES];
    int32_t best = 0;

    for (int k = 0; k < GSM_FR_SUBFRAME_SAMPLES; k++) {
        int32_t sum = 1 << 12;
        for (int i = 0; i < GSM_FR_WEIGHTING_TAPS; i++) {
            int position = k + i - GSM_FR_WEIGHTING_TAPS / 2;
            if (position >= 0 && position < GSM_FR_SUBFRAME_SAMPLES)
                sum += error[position] * GSM_FR_WEIGHTING[i];
        }
        weighted[k] = gsm_fr_saturate(sum >> 13);
    }

    subframe->grid = 0;
    for (size_t grid = 0; grid < GSM_FR_GRIDS; grid++) {
        int32_t energy = 0;
        for (size_t i = 0; i < GSM_FR_PULSES; i++) {
            int16_t sample = weighted[grid + i * GSM_FR_PULSE_SPACING] >> 2;
            energy += sample * sample;
        }
        if (energy > best) {
            best = energy;
            subframe->grid = grid;
        }
    }

    const int16_t *pulses = &weighted[subframe->grid];
    subframe->block_amplitude =
        gsm_fr_amplitude_encode(gsm_fr_max_magnitude(pulses, GSM_FR_PULSES, GSM_FR_PULSE_SPACING));
    GSMFrAmplitude amplitude = gsm_fr_amplitude_decode(subframe->block_amplitude);
    for (size_t i = 0; i < GSM_FR_PULSES; i++) {
        int16_t pulse = pulses[i * GSM_FR_PULSE_SPACING] * (1 << (6 - amplitude.exponent));
        subframe->pulses[i] = (gsm_fr_mult(pulse, GSM_FR_INVERSE_MANTISSAS[amplitude.mantissa]) >> 12) + 4;
    }
}

/* 46.010 5.2.16 and 5.2.17. */
static void gsm_fr_excitation_decode(const GSMFrSubframe *subframe, int16_t excitation[GSM_FR_SUBFRAME_SAMPLES]) {
    GSMFrAmplitude amplitude = gsm_fr_amplitude_decode(subframe->block_amplitude);
    int shift = 6 - amplitude.exponent;
    int16_t rounding = shift ? 1 << (shift - 1) : 0;

    memset(excitation, 0, GSM_FR_SUBFRAME_SAMPLES * sizeof(*excitation));
    for (size_t i = 0; i < GSM_FR_PULSES; i++) {
        int16_t pulse = (subframe->pulses[i] * 2 - 7) * (1 << 12);
        pulse = gsm_fr_mult_round(GSM_FR_MANTISSA_LEVELS[amplitude.mantissa], pulse);
        excitation[subframe->grid + i * GSM_FR_PULSE_SPACING] = gsm_fr_add(pulse, rounding) >> shift;
    }
}

static void gsm_fr_put(GSMFrFrame *frame, size_t *position, uint8_t value, size_t bits) {
    while (bits-- > 0) {
        frame->data[*position / 8] |= ((value >> bits) & 1) << (7 - *position % 8);
        (*position)++;
    }
}

static uint8_t gsm_fr_get(const GSMFrFrame *frame, size_t *position, size_t bits) {
    uint8_t value = 0;

    while (bits-- > 0) {
        value = (value << 1) | ((frame->data[*position / 8] >> (7 - *position % 8)) & 1);
        (*position)++;
    }
    return value;
}

static void gsm_fr_pack(const GSMFrParameters *parameters, GSMFrFrame *frame) {
    size_t position = 0;

    memset(frame, 0, sizeof(*frame));
    gsm_fr_put(frame, &position, GSM_FR_SIGNATURE, GSM_FR_SIGNATURE_BITS);
    for (size_t i = 0; i < GSM_FR_LAR_COUNT; i++)
        gsm_fr_put(frame, &position, parameters->lars[i], GSM_FR_LAR_CODINGS[i].bits);
    for (size_t i = 0; i < GSM_FR_SUBFRAMES; i++) {
        const GSMFrSubframe *subframe = &parameters->subframes[i];
        gsm_fr_put(frame, &position, subframe->lag, GSM_FR_LAG_BITS);
        gsm_fr_put(frame, &position, subframe->gain, GSM_FR_GAIN_BITS);
        gsm_fr_put(frame, &position, subframe->grid, GSM_FR_GRID_BITS);
        gsm_fr_put(frame, &position, subframe->block_amplitude, GSM_FR_BLOCK_AMPLITUDE_BITS);
        for (size_t pulse = 0; pulse < GSM_FR_PULSES; pulse++)
            gsm_fr_put(frame, &position, subframe->pulses[pulse], GSM_FR_PULSE_BITS);
    }
}

static void gsm_fr_unpack(const GSMFrFrame *frame, GSMFrParameters *parameters) {
    size_t position = GSM_FR_SIGNATURE_BITS;

    for (size_t i = 0; i < GSM_FR_LAR_COUNT; i++)
        parameters->lars[i] = gsm_fr_get(frame, &position, GSM_FR_LAR_CODINGS[i].bits);
    for (size_t i = 0; i < GSM_FR_SUBFRAMES; i++) {
        GSMFrSubframe *subframe = &parameters->subframes[i];
        subframe->lag = gsm_fr_get(frame, &position, GSM_FR_LAG_BITS);
        subframe->gain = gsm_fr_get(frame, &position, GSM_FR_GAIN_BITS);
        subframe->grid = gsm_fr_get(frame, &position, GSM_FR_GRID_BITS);
        subframe->block_amplitude = gsm_fr_get(frame, &position, GSM_FR_BLOCK_AMPLITUDE_BITS);
        for (size_t pulse = 0; pulse < GSM_FR_PULSES; pulse++)
            subframe->pulses[pulse] = gsm_fr_get(frame, &position, GSM_FR_PULSE_BITS);
    }
}

void gsm_fr_encoder_init(GSMFrEncoder *encoder) {
    *encoder = (GSMFrEncoder) { 0 };
}

void gsm_fr_encode(GSMFrEncoder *encoder, const int16_t samples[GSM_FR_FRAME_SAMPLES], GSMFrFrame *frame) {
    GSMFrParameters parameters;
    int16_t speech[GSM_FR_FRAME_SAMPLES];
    int32_t acf[GSM_FR_LAR_COUNT + 1];
    int16_t reflection[GSM_FR_LAR_COUNT];
    int16_t lars[GSM_FR_LAR_COUNT];
    size_t start = 0;

    gsm_fr_preprocess(encoder, samples, speech);
    gsm_fr_autocorrelate(speech, acf);
    gsm_fr_reflect(acf, reflection);
    for (size_t i = 0; i < GSM_FR_LAR_COUNT; i++) {
        parameters.lars[i] = gsm_fr_lar_encode(reflection[i], &GSM_FR_LAR_CODINGS[i]);
        lars[i] = gsm_fr_lar_decode(parameters.lars[i], &GSM_FR_LAR_CODINGS[i]);
    }
    for (size_t i = 0; i < ARRAY_SIZE(GSM_FR_SEGMENTS); i++) {
        gsm_fr_interpolate(encoder->lars, lars, GSM_FR_SEGMENTS[i].quarters, reflection);
        gsm_fr_short_term_analyze(encoder->short_term, reflection, &speech[start], GSM_FR_SEGMENTS[i].length);
        start += GSM_FR_SEGMENTS[i].length;
    }
    memcpy(encoder->lars, lars, sizeof(lars));

    for (size_t i = 0; i < GSM_FR_SUBFRAMES; i++) {
        GSMFrSubframe *subframe = &parameters.subframes[i];
        const int16_t *residual = &speech[i * GSM_FR_SUBFRAME_SAMPLES];
        int16_t prediction[GSM_FR_SUBFRAME_SAMPLES];
        int16_t error[GSM_FR_SUBFRAME_SAMPLES];
        int16_t excitation[GSM_FR_SUBFRAME_SAMPLES];

        gsm_fr_long_term_search(&encoder->long_term, residual, subframe);
        gsm_fr_long_term_predict(&encoder->long_term, subframe->lag, subframe->gain, prediction);
        for (size_t k = 0; k < GSM_FR_SUBFRAME_SAMPLES; k++)
            error[k] = gsm_fr_sub(residual[k], prediction[k]);
        gsm_fr_excitation_encode(error, subframe);
        gsm_fr_excitation_decode(subframe, excitation);
        gsm_fr_long_term_append(&encoder->long_term, excitation, prediction);
    }
    gsm_fr_pack(&parameters, frame);
}

void gsm_fr_decoder_init(GSMFrDecoder *decoder) {
    *decoder = (GSMFrDecoder) { .lag = GSM_FR_LAG_MIN, .last = GSM_FR_SILENCE };
}

static void gsm_fr_synthesize(
    GSMFrDecoder *decoder,
    const GSMFrParameters *parameters,
    int16_t samples[GSM_FR_FRAME_SAMPLES]
) {
    int16_t reflection[GSM_FR_LAR_COUNT];
    int16_t lars[GSM_FR_LAR_COUNT];
    size_t start = 0;

    for (size_t i = 0; i < GSM_FR_SUBFRAMES; i++) {
        const GSMFrSubframe *subframe = &parameters->subframes[i];
        int16_t excitation[GSM_FR_SUBFRAME_SAMPLES];
        int16_t prediction[GSM_FR_SUBFRAME_SAMPLES];

        if (subframe->lag >= GSM_FR_LAG_MIN && subframe->lag <= GSM_FR_LAG_MAX)
            decoder->lag = subframe->lag;
        gsm_fr_excitation_decode(subframe, excitation);
        gsm_fr_long_term_predict(&decoder->long_term, decoder->lag, subframe->gain, prediction);
        gsm_fr_long_term_append(&decoder->long_term, excitation, prediction);
        memcpy(&samples[i * GSM_FR_SUBFRAME_SAMPLES],
            &decoder->long_term.residual[GSM_FR_LAG_MAX - GSM_FR_SUBFRAME_SAMPLES],
            GSM_FR_SUBFRAME_SAMPLES * sizeof(*samples));
    }

    for (size_t i = 0; i < GSM_FR_LAR_COUNT; i++)
        lars[i] = gsm_fr_lar_decode(parameters->lars[i], &GSM_FR_LAR_CODINGS[i]);
    for (size_t i = 0; i < ARRAY_SIZE(GSM_FR_SEGMENTS); i++) {
        gsm_fr_interpolate(decoder->lars, lars, GSM_FR_SEGMENTS[i].quarters, reflection);
        gsm_fr_short_term_synthesize(decoder->short_term, reflection, &samples[start], GSM_FR_SEGMENTS[i].length);
        start += GSM_FR_SEGMENTS[i].length;
    }
    memcpy(decoder->lars, lars, sizeof(lars));

    /* 46.010 5.3.5 to 5.3.7: deemphasis, upscaling and truncation to 13 bits. */
    for (size_t i = 0; i < GSM_FR_FRAME_SAMPLES; i++) {
        decoder->deemphasis =
            gsm_fr_add(samples[i], gsm_fr_mult_round(decoder->deemphasis, GSM_FR_PREEMPHASIS));
        samples[i] = gsm_fr_add(decoder->deemphasis, decoder->deemphasis) & ~7;
    }
}

void gsm_fr_decode(GSMFrDecoder *decoder, const GSMFrFrame *frame, int16_t samples[GSM_FR_FRAME_SAMPLES]) {
    gsm_fr_unpack(frame, &decoder->last);
    decoder->is_last_lost = false;
    gsm_fr_synthesize(decoder, &decoder->last, samples);
}

void gsm_fr_decode_lost(GSMFrDecoder *decoder, int16_t samples[GSM_FR_FRAME_SAMPLES]) {
    bool is_silent = true;

    if (decoder->is_last_lost) {
        for (size_t i = 0; i < GSM_FR_SUBFRAMES; i++) {
            GSMFrSubframe *subframe = &decoder->last.subframes[i];
            subframe->block_amplitude -= MIN(subframe->block_amplitude, GSM_FR_MUTING_STEP);
            is_silent = is_silent && !subframe->block_amplitude;
        }
        if (is_silent)
            decoder->last = GSM_FR_SILENCE;
    }
    decoder->is_last_lost = true;
    gsm_fr_synthesize(decoder, &decoder->last, samples);
}
