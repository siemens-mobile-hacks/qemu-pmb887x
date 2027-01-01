/* SPDX-License-Identifier: GPL-2.0-or-later */
#include "qemu/osdep.h"

#include "hw/gsm/gsm-fr.h"

#define TEST_FRAMES 200
/* 46.011 5.2: 320 ms after the repeated frame the output is silent. */
#define TEST_MUTING_FRAMES 16
#define TEST_SILENCE_PEAK 64
/* SHA-256 of what libgsm 1.0.24 makes of the signal of fr_test_signal(): its frames, then the speech it decodes. */
#define TEST_FRAMES_SHA256 "c1c3b44cd6a3267a3f2aaa926b07d158a037de5e1c5d785d970ec529b33b7db4"
#define TEST_SPEECH_SHA256 "bcc73466b9b1b85ea2a8c064839b28540bf6287d79599e3f21d35786ea74e986"

/* Noise whose level changes every half frame, from silence to full scale, and which repeats like voiced speech. */
static void fr_test_signal(int16_t samples[TEST_FRAMES * GSM_FR_FRAME_SAMPLES]) {
    uint32_t random = 1;

    for (size_t i = 0; i < TEST_FRAMES * GSM_FR_FRAME_SAMPLES; i++) {
        unsigned level = (i / (GSM_FR_FRAME_SAMPLES / 2)) % 17;
        random = random * 1103515245 + 12345;
        int16_t noise = (int16_t) (random >> 16) >> (16 - level);
        samples[i] = i % 400 < 60 ? noise : samples[i - 60] / 8 * 7;
    }
}

static void fr_assert_sha256(const void *data, size_t size, const char *expected) {
    g_autofree char *checksum = g_compute_checksum_for_data(G_CHECKSUM_SHA256, data, size);

    g_assert_cmpstr(checksum, ==, expected);
}

static void test_fr_bit_exact(void) {
    static int16_t samples[TEST_FRAMES * GSM_FR_FRAME_SAMPLES];
    static GSMFrFrame frames[TEST_FRAMES];
    GSMFrEncoder encoder;
    GSMFrDecoder decoder;

    fr_test_signal(samples);
    gsm_fr_encoder_init(&encoder);
    gsm_fr_decoder_init(&decoder);
    for (size_t i = 0; i < TEST_FRAMES; i++) {
        gsm_fr_encode(&encoder, &samples[i * GSM_FR_FRAME_SAMPLES], &frames[i]);
        gsm_fr_decode(&decoder, &frames[i], &samples[i * GSM_FR_FRAME_SAMPLES]);
    }
    fr_assert_sha256(frames, sizeof(frames), TEST_FRAMES_SHA256);
    fr_assert_sha256(samples, sizeof(samples), TEST_SPEECH_SHA256);
}

/* 46.011 5.1 and 5.2: a lost frame sounds like the last one, a run of lost frames fades to silence. */
static void test_fr_lost_frames(void) {
    static int16_t samples[TEST_FRAMES * GSM_FR_FRAME_SAMPLES];
    int16_t speech[GSM_FR_FRAME_SAMPLES];
    GSMFrEncoder encoder;
    GSMFrDecoder decoder;
    GSMFrFrame frame;
    int peaks[TEST_FRAMES] = { 0 };

    for (size_t i = 0; i < ARRAY_SIZE(samples); i++)
        samples[i] = (i / 20) % 2 ? 8000 : -8000;
    gsm_fr_encoder_init(&encoder);
    gsm_fr_decoder_init(&decoder);
    for (size_t i = 0; i < TEST_FRAMES; i++) {
        gsm_fr_encode(&encoder, &samples[i * GSM_FR_FRAME_SAMPLES], &frame);
        if (i < TEST_FRAMES / 2) {
            gsm_fr_decode(&decoder, &frame, speech);
        } else {
            gsm_fr_decode_lost(&decoder, speech);
        }
        for (size_t k = 0; k < GSM_FR_FRAME_SAMPLES; k++)
            peaks[i] = MAX(peaks[i], abs(speech[k]));
    }
    g_assert_cmpint(peaks[TEST_FRAMES / 2], >, peaks[TEST_FRAMES / 2 - 1] / 2);
    g_assert_cmpint(peaks[TEST_FRAMES / 2 + TEST_MUTING_FRAMES], <, TEST_SILENCE_PEAK);
    g_assert_cmpint(peaks[TEST_FRAMES - 1], <, TEST_SILENCE_PEAK);
}

int main(int argc, char **argv) {
    g_test_init(&argc, &argv, NULL);
    g_test_add_func("/gsm-fr/bit-exact", test_fr_bit_exact);
    g_test_add_func("/gsm-fr/lost-frames", test_fr_lost_frames);
    return g_test_run();
}
