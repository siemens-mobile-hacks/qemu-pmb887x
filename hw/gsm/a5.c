/* SPDX-License-Identifier: GPL-2.0-or-later */
#include "qemu/osdep.h"
#include "hw/gsm/a5.h"
#include "hw/gsm/kasumi.h"

/* 43.020 C.1 (reference implementation): the three A5/1 registers. */
#define A51_R1_BITS 19
#define A51_R2_BITS 22
#define A51_R3_BITS 23
#define A51_R1_TAPS 0x072000
#define A51_R2_TAPS 0x300000
#define A51_R3_TAPS 0x700080
#define A51_R1_CLOCK_BIT 0x000100
#define A51_R2_CLOCK_BIT 0x000400
#define A51_R3_CLOCK_BIT 0x000400
#define A51_KEY_BITS 64
#define A51_COUNT_BITS 22
#define A51_MIX_CLOCKS 100

/* 55.216 4.2: A5/3 runs KGCORE with CA = 0x0F, CB = CD = CE = 0 and the key Kc || Kc. */
#define A53_CA 0x0F
#define A53_CA_POSITION 16
#define A53_COUNT_POSITION 32

/* 45.003 4.1.5: the two stealing flags are in the middle of the 116 bits of a normal burst. */
#define STEALING_FLAGS_POSITION 57
#define STEALING_FLAGS 2

typedef struct A51Register A51Register;

struct A51Register {
    uint32_t bits;
    uint32_t mask;
    uint32_t taps;
    uint32_t clock_bit;
    uint32_t output_bit;
};

static void a51_shift(A51Register *r, uint32_t input) {
    uint32_t feedback = __builtin_parity(r->bits & r->taps);

    r->bits = ((r->bits << 1) & r->mask) | (feedback ^ input);
}

/* With @force every register steps; otherwise the ones whose clock bit agrees with the majority. */
static void a51_clock(A51Register r[3], bool force, uint32_t input) {
    uint32_t votes = !!(r[0].bits & r[0].clock_bit) + !!(r[1].bits & r[1].clock_bit) + !!(r[2].bits & r[2].clock_bit);
    bool majority = votes >= 2;

    for (int i = 0; i < 3; i++) {
        if (force || !!(r[i].bits & r[i].clock_bit) == majority)
            a51_shift(&r[i], input);
    }
}

static uint8_t a51_output(const A51Register r[3]) {
    return ((r[0].bits & r[0].output_bit) != 0) ^ ((r[1].bits & r[1].output_bit) != 0) ^
        ((r[2].bits & r[2].output_bit) != 0);
}

static void a51_keystream(
    const uint8_t kc[GSM_KC_BYTES],
    uint32_t count,
    uint8_t downlink[GSM_A5_BURST_BITS],
    uint8_t uplink[GSM_A5_BURST_BITS]
) {
    A51Register r[3] = {
        { 0, (1U << A51_R1_BITS) - 1, A51_R1_TAPS, A51_R1_CLOCK_BIT, 1U << (A51_R1_BITS - 1) },
        { 0, (1U << A51_R2_BITS) - 1, A51_R2_TAPS, A51_R2_CLOCK_BIT, 1U << (A51_R2_BITS - 1) },
        { 0, (1U << A51_R3_BITS) - 1, A51_R3_TAPS, A51_R3_CLOCK_BIT, 1U << (A51_R3_BITS - 1) },
    };

    for (int i = 0; i < A51_KEY_BITS; i++)
        a51_clock(r, true, (kc[GSM_KC_BYTES - 1 - i / 8] >> (i % 8)) & 1);
    for (int i = 0; i < A51_COUNT_BITS; i++)
        a51_clock(r, true, (count >> i) & 1);
    for (int i = 0; i < A51_MIX_CLOCKS; i++)
        a51_clock(r, false, 0);
    for (int i = 0; i < GSM_A5_BURST_BITS; i++) {
        a51_clock(r, false, 0);
        downlink[i] = a51_output(r);
    }
    for (int i = 0; i < GSM_A5_BURST_BITS; i++) {
        a51_clock(r, false, 0);
        uplink[i] = a51_output(r);
    }
}

static void a53_keystream(
    const uint8_t kc[GSM_KC_BYTES],
    uint32_t count,
    uint8_t downlink[GSM_A5_BURST_BITS],
    uint8_t uplink[GSM_A5_BURST_BITS]
) {
    uint8_t key[KASUMI_KEY_BYTES];
    uint64_t input = ((uint64_t) count << A53_COUNT_POSITION) | (A53_CA << A53_CA_POSITION);
    uint8_t byte = 0;
    KGCore kgcore;

    memcpy(key, kc, GSM_KC_BYTES);
    memcpy(&key[GSM_KC_BYTES], kc, GSM_KC_BYTES);
    kgcore_start(&kgcore, input, key);
    for (int i = 0; i < 2 * GSM_A5_BURST_BITS; i++) {
        if (i % 8 == 0)
            byte = kgcore_next_byte(&kgcore);
        uint8_t bit = (byte >> (7 - i % 8)) & 1;
        if (i < GSM_A5_BURST_BITS) {
            downlink[i] = bit;
        } else {
            uplink[i - GSM_A5_BURST_BITS] = bit;
        }
    }
}

void gsm_a5_keystream(
    GSMA5Algorithm algorithm,
    const uint8_t kc[GSM_KC_BYTES],
    uint32_t count,
    uint8_t downlink[GSM_A5_BURST_BITS],
    uint8_t uplink[GSM_A5_BURST_BITS]
) {
    switch (algorithm) {
        case GSM_A5_1:
            a51_keystream(kc, count, downlink, uplink);
            break;
        case GSM_A5_3:
            a53_keystream(kc, count, downlink, uplink);
            break;
    }
}

void gsm_a5_cipher_burst(
    GSMA5Algorithm algorithm,
    const uint8_t kc[GSM_KC_BYTES],
    uint32_t count,
    bool is_uplink,
    uint8_t one,
    uint8_t data[GSM_BURST_DATA_BITS]
) {
    uint8_t downlink[GSM_A5_BURST_BITS];
    uint8_t uplink[GSM_A5_BURST_BITS];
    const uint8_t *keystream = is_uplink ? uplink : downlink;

    gsm_a5_keystream(algorithm, kc, count, downlink, uplink);
    for (size_t i = 0; i < GSM_A5_BURST_BITS; i++) {
        size_t bit = i < STEALING_FLAGS_POSITION ? i : i + STEALING_FLAGS;
        if (keystream[i])
            data[bit] = one - data[bit];
    }
}
