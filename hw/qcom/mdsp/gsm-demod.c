/* SPDX-License-Identifier: GPL-2.0-or-later */
#include "qemu/osdep.h"
#include "gsm-demod.h"

/* The modulator delays the middle of the first bit by this number of quarter symbols from the start of the timeslot. */
#define GSM_DEMOD_FIRST_BIT 11

/* 45.002 5.2.4: the number of fixed bits. */
#define GSM_TONE_SYMBOLS 142

/* One wrong bit in this number of training bits is accepted. */
#define GSM_DEMOD_TRAINING_BITS_PER_ERROR 8

typedef struct GsmCorrelation GsmCorrelation;

struct GsmCorrelation {
    int64_t real;
    int64_t imaginary;
};

/*
 * GMSK turns the carrier by a quarter turn per bit, on the I/Q bus clockwise. Without that rotation the bits are two
 * opposite points, and the neighbours of a bit only add to the other axis.
 */
static GsmCorrelation gsm_demod_derotate(IQSample sample, size_t bit) {
    switch (bit % 4) {
        case 0:
            return (GsmCorrelation) { sample.i, sample.q };
        case 1:
            return (GsmCorrelation) { -sample.q, sample.i };
        case 2:
            return (GsmCorrelation) { -sample.i, -sample.q };
        default:
            return (GsmCorrelation) { sample.q, -sample.i };
    }
}

static GsmCorrelation gsm_demod_get_bit(const IQSample *samples, size_t bit) {
    return gsm_demod_derotate(samples[GSM_DEMOD_FIRST_BIT + bit * GSM_QUARTERS_PER_SYMBOL], bit);
}

static GsmCorrelation gsm_demod_correlate(
    const IQSample *samples,
    const GSMBurst *reference,
    const GsmTraining *training
) {
    GsmCorrelation sum = { 0, 0 };

    for (size_t bit = training->start; bit < training->start + training->count; bit++) {
        GsmCorrelation value = gsm_demod_get_bit(samples, bit);
        int sign = reference->bits[bit] ? 1 : -1;

        sum.real += sign * value.real;
        sum.imaginary += sign * value.imaginary;
    }
    return sum;
}

static bool gsm_demod_is_training_received(
    const GSMBurst *burst,
    const GSMBurst *reference,
    const GsmTraining *training
) {
    size_t errors = 0;

    for (size_t bit = training->start; bit < training->start + training->count; bit++)
        errors += burst->bits[bit] != reference->bits[bit];
    return errors <= training->count / GSM_DEMOD_TRAINING_BITS_PER_ERROR;
}

bool gsm_demod_burst(
    const IQSample *samples,
    size_t starts_count,
    const GSMBurst *reference,
    const GsmTraining *training,
    GSMBurst *burst,
    size_t *start
) {
    GsmCorrelation carrier = { 0, 0 };
    int64_t best_power = -1;

    *start = 0;
    for (size_t i = 0; i < starts_count; i++) {
        GsmCorrelation sum = gsm_demod_correlate(&samples[i], reference, training);
        int64_t power = sum.real * sum.real + sum.imaginary * sum.imaginary;

        if (power > best_power) {
            best_power = power;
            *start = i;
            carrier = sum;
        }
    }

    for (size_t bit = 0; bit < GSM_BURST_BITS; bit++) {
        GsmCorrelation value = gsm_demod_get_bit(&samples[*start], bit);

        burst->bits[bit] = value.real * carrier.real + value.imaginary * carrier.imaginary > 0;
    }
    return gsm_demod_is_training_received(burst, reference, training);
}

/* All bits of the burst are zero, so the carrier makes a quarter turn clockwise in every symbol. */
bool gsm_tone_detector_put(GsmToneDetector *detector, IQSample sample) {
    IQSample previous = detector->previous;
    int64_t along = (int64_t) sample.i * previous.i + (int64_t) sample.q * previous.q;
    int64_t across = (int64_t) sample.i * previous.q - (int64_t) sample.q * previous.i;

    detector->previous = sample;
    if (across <= 2 * llabs(along)) {
        detector->tone_symbols = 0;
        return false;
    }
    detector->tone_symbols++;
    return detector->tone_symbols == GSM_TONE_SYMBOLS;
}

uint16_t gsm_get_quality(
    const uint8_t received[][GSM_BURST_DATA_BITS],
    const uint8_t expected[][GSM_BURST_DATA_BITS],
    int bursts_count
) {
    int64_t sum = 0;
    int bits_count = 0;

    for (int burst = 0; burst < bursts_count; burst++) {
        for (int bit = 0; bit < GSM_BURST_DATA_BITS; bit++) {
            int value = 2 * received[burst][bit] - GSM_SOFT_BIT_ONE;

            if (expected[burst][bit] == GSM_SOFT_BIT_UNKNOWN)
                continue;
            sum += expected[burst][bit] ? value : -value;
            bits_count++;
        }
    }
    return MAX(sum, 0) * GSM_QUALITY_MAX / (bits_count * GSM_SOFT_BIT_ONE);
}
