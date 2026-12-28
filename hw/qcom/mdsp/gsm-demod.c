/* SPDX-License-Identifier: GPL-2.0-or-later */
#include "qemu/osdep.h"
#include "gsm-demod.h"

/* The modulator delays the middle of the first bit by this number of quarter symbols from the start of the timeslot. */
#define GSM_DEMOD_FIRST_BIT 11

/* 45.002 5.2.4: the number of fixed bits. */
#define GSM_TONE_SYMBOLS 142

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
    size_t training_start,
    size_t training_bits
) {
    GsmCorrelation sum = { 0, 0 };

    for (size_t bit = training_start; bit < training_start + training_bits; bit++) {
        GsmCorrelation value = gsm_demod_get_bit(samples, bit);
        int sign = reference->bits[bit] ? 1 : -1;

        sum.real += sign * value.real;
        sum.imaginary += sign * value.imaginary;
    }
    return sum;
}

size_t gsm_demod_burst(
    const IQSample *samples,
    size_t starts_count,
    const GSMBurst *reference,
    size_t training_start,
    size_t training_bits,
    GSMBurst *burst
) {
    GsmCorrelation carrier = { 0, 0 };
    int64_t best_power = -1;
    size_t best_start = 0;

    for (size_t start = 0; start < starts_count; start++) {
        GsmCorrelation sum = gsm_demod_correlate(&samples[start], reference, training_start, training_bits);
        int64_t power = sum.real * sum.real + sum.imaginary * sum.imaginary;

        if (power > best_power) {
            best_power = power;
            best_start = start;
            carrier = sum;
        }
    }

    for (size_t bit = 0; bit < GSM_BURST_BITS; bit++) {
        GsmCorrelation value = gsm_demod_get_bit(&samples[best_start], bit);

        burst->bits[bit] = value.real * carrier.real + value.imaginary * carrier.imaginary > 0;
    }
    return best_start;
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
