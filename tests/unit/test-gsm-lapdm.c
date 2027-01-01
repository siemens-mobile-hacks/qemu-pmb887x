/* SPDX-License-Identifier: GPL-2.0-or-later */
#include "qemu/osdep.h"
#include "hw/gsm/lapdm.h"

#define FRAME_BYTES 23
#define SDCCH_FRAMES 51

typedef struct Harness Harness;

struct Harness {
    GSMLapdm lapdm;
    uint32_t frame_number;
    int established;
    int released;
    int failed;
    int received;
    uint8_t message[GSM_LAPDM_MESSAGE_MAX];
    size_t length;
};

static void handle_established(GSMLapdm *lapdm, GSMLapdmSapi _sapi, const uint8_t *message, size_t length) {
    Harness *h = container_of(lapdm, Harness, lapdm);

    h->established++;
    if (length > 0)
        memcpy(h->message, message, length);
    h->length = length;
}

static void handle_received(GSMLapdm *lapdm, GSMLapdmSapi _sapi, const uint8_t *message, size_t length) {
    Harness *h = container_of(lapdm, Harness, lapdm);

    h->received++;
    memcpy(h->message, message, length);
    h->length = length;
}

static void handle_released(GSMLapdm *lapdm, GSMLapdmSapi _sapi) {
    container_of(lapdm, Harness, lapdm)->released++;
}

static void handle_failed(GSMLapdm *lapdm, GSMLapdmSapi _sapi) {
    container_of(lapdm, Harness, lapdm)->failed++;
}

static const GSMLapdmOps ops = {
    .established = handle_established,
    .received = handle_received,
    .released = handle_released,
    .failed = handle_failed,
};

static void harness_init(Harness *h, GSMLapdmRole role) {
    *h = (Harness) { 0 };
    gsm_lapdm_init(&h->lapdm, role, &ops);
    gsm_lapdm_reset(&h->lapdm, GSM_LAPDM_SDCCH);
}

/* Receive the frame of @address, @control and @length_octet with @info octets counting up from @first. */
static void receive(Harness *h, uint8_t address, uint8_t control, uint8_t length_octet, uint8_t first) {
    uint8_t frame[FRAME_BYTES] = { address, control, length_octet };

    for (size_t i = 0; i < GSM_LAPDM_N201; i++)
        frame[GSM_LAPDM_HEADER_BYTES + i] = first + i;
    gsm_lapdm_receive(&h->lapdm, frame, sizeof(frame));
}

/* The next SDCCH block must start with these octets. */
static void expect_frame(Harness *h, uint8_t address, uint8_t control, uint8_t length_octet) {
    uint8_t frame[FRAME_BYTES];

    gsm_lapdm_transmit_dcch(&h->lapdm, h->frame_number, frame, sizeof(frame));
    h->frame_number += SDCCH_FRAMES;
    g_assert_cmphex(frame[0], ==, address);
    g_assert_cmphex(frame[1], ==, control);
    g_assert_cmphex(frame[2], ==, length_octet);
}

/* 01 3F 0D: SABM of a mobile on SAPI 0, P = 1, with 3 octets; 01 73 0D: UA of the network, F = 1. */
static void open_contention(Harness *h) {
    harness_init(h, GSM_LAPDM_NETWORK);
    receive(h, 0x01, 0x3F, 0x0D, 0x50);
    g_assert_cmpint(h->established, ==, 1);
    g_assert_cmpuint(h->length, ==, 3);
    g_assert_cmphex(h->message[2], ==, 0x52);
    expect_frame(h, 0x01, 0x73, 0x0D);
}

/* 44.006 8.4.1.4: only the mobile that opened the contention gets UA again, until its first I or S frame. */
static void test_contention(void) {
    Harness h;

    open_contention(&h);
    receive(&h, 0x01, 0x3F, 0x0D, 0x60);
    expect_frame(&h, 0x03, 0x03, 0x01);
    receive(&h, 0x01, 0x3F, 0x0D, 0x50);
    expect_frame(&h, 0x01, 0x73, 0x0D);
    g_assert_cmpint(h.established, ==, 1);

    receive(&h, 0x03, 0x01, 0x01, 0);
    receive(&h, 0x01, 0x3F, 0x0D, 0x50);
    expect_frame(&h, 0x03, 0x03, 0x01);
}

/* 44.006 8.5.1 and 8.5.2: segments of 20 octets with the M bit, one outstanding at a time. */
static void test_segments(void) {
    uint8_t message[25];
    Harness h;

    open_contention(&h);
    for (size_t i = 0; i < sizeof(message); i++)
        message[i] = i;
    g_assert_true(gsm_lapdm_send(&h.lapdm, GSM_LAPDM_SAPI_0, message, sizeof(message)));
    expect_frame(&h, 0x03, 0x00, 0x53);
    receive(&h, 0x03, 0x21, 0x01, 0);
    expect_frame(&h, 0x03, 0x02, 0x15);
    receive(&h, 0x03, 0x41, 0x01, 0);
    expect_frame(&h, 0x03, 0x03, 0x01);

    receive(&h, 0x01, 0x40, 0x53, 0x10);
    expect_frame(&h, 0x01, 0x21, 0x01);
    g_assert_cmpint(h.received, ==, 0);
    receive(&h, 0x01, 0x42, 0x09, 0x24);
    expect_frame(&h, 0x01, 0x41, 0x01);
    g_assert_cmpint(h.received, ==, 1);
    g_assert_cmpuint(h.length, ==, 22);
    g_assert_cmphex(h.message[21], ==, 0x25);
}

/* 44.006 8.7.1: a repeated or lost I frame is reported by REJ once, then only polls are answered, by RR. */
static void test_sequence_error(void) {
    Harness h;

    open_contention(&h);
    receive(&h, 0x01, 0x00, 0x05, 0x10);
    expect_frame(&h, 0x01, 0x21, 0x01);
    receive(&h, 0x01, 0x10, 0x05, 0x10);
    expect_frame(&h, 0x01, 0x39, 0x01);
    receive(&h, 0x01, 0x00, 0x05, 0x10);
    expect_frame(&h, 0x03, 0x03, 0x01);
    receive(&h, 0x01, 0x10, 0x05, 0x10);
    expect_frame(&h, 0x01, 0x31, 0x01);
    g_assert_cmpint(h.received, ==, 1);
    receive(&h, 0x01, 0x02, 0x05, 0x10);
    expect_frame(&h, 0x01, 0x41, 0x01);
    g_assert_cmpint(h.received, ==, 2);
}

/* 44.006 8.5.4.1: REJ brings the unacknowledged I frame back at once, without the P bit. */
static void test_reject(void) {
    static const uint8_t message[] = { 0x05, 0x02 };
    Harness h;

    open_contention(&h);
    gsm_lapdm_send(&h.lapdm, GSM_LAPDM_SAPI_0, message, sizeof(message));
    expect_frame(&h, 0x03, 0x00, 0x09);
    receive(&h, 0x03, 0x09, 0x01, 0);
    expect_frame(&h, 0x03, 0x00, 0x09);
}

/*
 * 44.006 8.5.7 and 8.8.2.1: on SDCCH the I frame is repeated with the P bit in every 51-multiframe, 23 times, and only
 * a response with the F bit ends the recovery.
 */
static void test_timer_recovery(void) {
    static const uint8_t message[] = { 0x05, 0x02 };
    Harness h;

    open_contention(&h);
    gsm_lapdm_send(&h.lapdm, GSM_LAPDM_SAPI_0, message, sizeof(message));
    gsm_lapdm_send(&h.lapdm, GSM_LAPDM_SAPI_0, message, 1);
    expect_frame(&h, 0x03, 0x00, 0x09);
    expect_frame(&h, 0x03, 0x10, 0x09);
    receive(&h, 0x03, 0x21, 0x01, 0);
    expect_frame(&h, 0x03, 0x10, 0x09);
    receive(&h, 0x03, 0x31, 0x01, 0);
    expect_frame(&h, 0x03, 0x02, 0x05);

    for (int i = 0; i < 23; i++)
        expect_frame(&h, 0x03, 0x12, 0x05);
    g_assert_cmpint(h.failed, ==, 0);
    expect_frame(&h, 0x03, 0x03, 0x01);
    g_assert_cmpint(h.failed, ==, 1);
}

/* 44.006 6.8.9 and 8.4.5: after a link failure DM carries nothing, also when the contention was still open. */
static void test_failed_contention(void) {
    static const uint8_t message[] = { 0x05, 0x02 };
    Harness h;

    open_contention(&h);
    gsm_lapdm_send(&h.lapdm, GSM_LAPDM_SAPI_0, message, sizeof(message));
    expect_frame(&h, 0x03, 0x00, 0x09);
    for (int i = 0; i < 23; i++)
        expect_frame(&h, 0x03, 0x10, 0x09);
    expect_frame(&h, 0x03, 0x03, 0x01);
    g_assert_cmpint(h.failed, ==, 1);
    receive(&h, 0x01, 0x53, 0x01, 0);
    expect_frame(&h, 0x01, 0x1F, 0x01);
}

/* 44.006 8.4.5, 8.7.4 and annex G. */
static void test_errors(void) {
    Harness h;

    harness_init(&h, GSM_LAPDM_NETWORK);
    receive(&h, 0x01, 0x53, 0x01, 0);
    expect_frame(&h, 0x01, 0x1F, 0x01);
    receive(&h, 0x01, 0x10, 0x05, 0);
    expect_frame(&h, 0x01, 0x1F, 0x01);
    receive(&h, 0x03, 0x3F, 0x0D, 0);
    receive(&h, 0x00, 0x3F, 0x0D, 0);
    receive(&h, 0x01, 0x3F, 0x0C, 0);
    receive(&h, 0x01, 0x3F, 0x0F, 0);
    receive(&h, 0x01, 0x3F, 0x55, 0);
    receive(&h, 0x05, 0x3F, 0x01, 0);
    g_assert_cmpint(h.established, ==, 0);
    expect_frame(&h, 0x03, 0x03, 0x01);

    open_contention(&h);
    receive(&h, 0x01, 0x00, 0x01, 0);
    receive(&h, 0x01, 0x00, 0x07, 0);
    expect_frame(&h, 0x03, 0x03, 0x01);
    receive(&h, 0x03, 0x41, 0x01, 0);
    g_assert_cmpint(h.failed, ==, 1);
}

/* 44.006 8.4.1.2 and 8.4.4.2: SAPI 3 opened by the network and closed by the mobile. */
static void test_sapi3(void) {
    static const uint8_t message[] = { 0x09, 0x01 };
    Harness h;

    open_contention(&h);
    gsm_lapdm_establish(&h.lapdm, GSM_LAPDM_SAPI_3, NULL, 0);
    gsm_lapdm_send(&h.lapdm, GSM_LAPDM_SAPI_3, message, sizeof(message));
    expect_frame(&h, 0x0F, 0x3F, 0x01);
    receive(&h, 0x0F, 0x73, 0x01, 0);
    g_assert_cmpint(h.established, ==, 2);
    expect_frame(&h, 0x0F, 0x00, 0x09);
    receive(&h, 0x0D, 0x53, 0x01, 0);
    g_assert_cmpint(h.released, ==, 1);
    expect_frame(&h, 0x0D, 0x73, 0x01);
    g_assert_true(gsm_lapdm_is_established(&h.lapdm, GSM_LAPDM_SAPI_0));
}

/* 44.006 8.4.1.4, 8.4.1.5 and 8.4.3: the mobile repeats SABM 5 times; a changed UA means it lost the contention. */
static void test_mobile(void) {
    static const uint8_t initial[] = { 0x50, 0x51, 0x52 };
    static const uint8_t message[] = { 0x05, 0x02 };
    Harness h;

    harness_init(&h, GSM_LAPDM_MOBILE);
    gsm_lapdm_establish(&h.lapdm, GSM_LAPDM_SAPI_0, initial, sizeof(initial));
    for (int i = 0; i < 6; i++)
        expect_frame(&h, 0x01, 0x3F, 0x0D);
    expect_frame(&h, 0x01, 0x03, 0x01);
    g_assert_cmpint(h.failed, ==, 1);

    harness_init(&h, GSM_LAPDM_MOBILE);
    gsm_lapdm_establish(&h.lapdm, GSM_LAPDM_SAPI_0, initial, sizeof(initial));
    receive(&h, 0x01, 0x73, 0x0D, 0x60);
    g_assert_cmpint(h.failed, ==, 1);

    harness_init(&h, GSM_LAPDM_MOBILE);
    gsm_lapdm_establish(&h.lapdm, GSM_LAPDM_SAPI_0, initial, sizeof(initial));
    receive(&h, 0x01, 0x73, 0x0D, 0x50);
    g_assert_cmpint(h.established, ==, 1);
    gsm_lapdm_send(&h.lapdm, GSM_LAPDM_SAPI_0, message, sizeof(message));
    expect_frame(&h, 0x01, 0x00, 0x09);
    gsm_lapdm_reestablish(&h.lapdm, GSM_LAPDM_FACCH_F);
    expect_frame(&h, 0x01, 0x3F, 0x01);
    receive(&h, 0x01, 0x73, 0x01, 0);
    expect_frame(&h, 0x01, 0x00, 0x09);
}

int main(int argc, char **argv) {
    g_test_init(&argc, &argv, NULL);
    g_test_add_func("/gsm-lapdm/contention", test_contention);
    g_test_add_func("/gsm-lapdm/segments", test_segments);
    g_test_add_func("/gsm-lapdm/sequence-error", test_sequence_error);
    g_test_add_func("/gsm-lapdm/reject", test_reject);
    g_test_add_func("/gsm-lapdm/timer-recovery", test_timer_recovery);
    g_test_add_func("/gsm-lapdm/failed-contention", test_failed_contention);
    g_test_add_func("/gsm-lapdm/errors", test_errors);
    g_test_add_func("/gsm-lapdm/sapi3", test_sapi3);
    g_test_add_func("/gsm-lapdm/mobile", test_mobile);
    return g_test_run();
}
