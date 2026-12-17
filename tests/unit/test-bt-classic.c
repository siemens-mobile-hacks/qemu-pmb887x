/* SPDX-License-Identifier: GPL-2.0-or-later */
#include "qemu/osdep.h"
#include "crypto/random.h"
#include "qemu/timer.h"
#include "qapi/error.h"
#include "system/cpu-timers.h"
#include "hw/bluetooth/bt-radio.h"

struct BTRadio {
    BTReceive *receive;
    void *opaque;
    enum bt_message sent;
    uint32_t id;
    uint32_t closed;
    BTAddress candidate;
};

static BTRadio radio;
static int64_t clock_ns;
static const BTAddress PEER = { .bytes = { 2, 3, 4, 5, 6, 7 } };
static const uint8_t CONNECTED[] = { 4, 3, 11, 0, 1, 0, 2, 3, 4, 5, 6, 7, 1, 0 };

int64_t cpus_get_virtual_clock(void) {
    return clock_ns;
}

void cpus_set_virtual_clock(int64_t new_time) {
    clock_ns = new_time;
}

static void finish_probe(void) {
    for (int i = 0; i < 2; i++) {
        clock_ns += 5000000;
        qemu_clock_run_timers(QEMU_CLOCK_VIRTUAL);
    }
}

BTRadio *bt_radio_new(
    const char *_host,
    uint16_t _port,
    BTAddress *_address,
    BTReceive *receive,
    void *opaque,
    Error **_errp
) {
    radio = (BTRadio) { .receive = receive, .opaque = opaque };
    return &radio;
}

void bt_radio_free(BTRadio *_r) {
}

void bt_radio_close(BTRadio *r, BTAddress _peer, uint32_t id) {
    r->closed = id;
}

void bt_radio_query(BTRadio *r, BTAddress peer, uint32_t id, enum bt_message type, const void *data, size_t len) {
    if (type == BT_ADDRESS_PROBE || type == BT_ADDRESS_BUSY || type == BT_RESULT) {
        r->sent = type;
        r->id = id;
        if (type == BT_ADDRESS_PROBE) {
            g_assert_cmpuint(len, ==, sizeof(r->candidate));
            memcpy(&r->candidate, data, len);
        }
        return;
    }
    g_assert_cmpint(type, ==, BT_LOCATE);
    const uint8_t timeout[] = { 0x40, 0x1f };
    BTMessage found = { peer, id, BT_FOUND, timeout, sizeof(timeout), NULL };
    r->receive(r->opaque, &found);
}

bool bt_radio_page(BTRadio *r, const BTMessage *found, const BTPage *_page) {
    r->sent = BT_PAGE;
    r->id = found->id;
    return true;
}

bool bt_radio_send(BTRadio *r, BTAddress _peer, uint32_t id, enum bt_message type, const void *_data, size_t _len) {
    r->sent = type;
    r->id = id;
    return true;
}

static void peer_send(uint32_t id, enum bt_message type, const uint8_t *data, size_t len) {
    BTMessage message = { PEER, id, type, data, len, NULL };
    radio.receive(radio.opaque, &message);
}

static void receive_event(void *opaque, const uint8_t *packet, size_t size, uint32_t _link_id) {
    g_byte_array_append(opaque, packet, size);
}

static uint32_t start_page(BTClassic *s, GByteArray *events, BTAddress peer) {
    uint8_t create[] = { 1, 5, 4, 13, 0, 0, 0, 0, 0, 0, 0x18, 0xcc, 1, 0, 0, 0, 1 };
    memcpy(create + offsetof(HCICommand, data), peer.bytes, sizeof(peer.bytes));
    g_assert_cmpint(bt_classic_send(s, create, sizeof(create)), ==, HCI_SEND_OK);
    g_assert_cmpint(radio.sent, ==, BT_PAGE);
    g_byte_array_set_size(events, 0);
    return radio.id;
}

static void test_collision(gconstpointer data) {
    g_autoptr(GByteArray) events = g_byte_array_new();
    BTClassic *s = bt_classic_new(NULL, 0, false, receive_event, NULL, events, &error_abort);
    bool keep_outgoing = GPOINTER_TO_INT(data);
    uint8_t local[] = { keep_outgoing ? 1 : 3, 3, 4, 5, 6, 7 };
    g_assert_true(bt_classic_set_address(s, 0xfc06, local));
    finish_probe();
    const uint8_t scan[] = { 1, 0x1a, 0x0c, 1, 2 };
    g_assert_cmpint(bt_classic_send(s, scan, sizeof(scan)), ==, HCI_SEND_OK);

    uint32_t outgoing = start_page(s, events, PEER);
    uint32_t incoming = outgoing == 1 ? 2 : 1;
    const uint8_t page[] = { 0, 0, 0, 0 };
    if (!keep_outgoing)
        peer_send(outgoing, BT_PAGE_COLLISION, NULL, 0);
    peer_send(incoming, BT_PAGE, page, sizeof(page));
    if (keep_outgoing) {
        g_assert_cmpint(radio.sent, ==, BT_PAGE_COLLISION);
        g_assert_cmpuint(radio.closed, ==, incoming);
        const uint8_t accept[] = { 1, 0 };
        peer_send(outgoing, BT_ACCEPT, accept, sizeof(accept));
    } else {
        g_assert_cmpint(radio.sent, ==, BT_ACCEPT);
        g_assert_cmpuint(radio.id, ==, incoming);
        g_assert_cmpuint(radio.closed, ==, outgoing);
    }
    g_assert_cmpmem(events->data, events->len, CONNECTED, sizeof(CONNECTED));
    bt_classic_free(s);
}

static void test_acl_credits(void) {
    g_autoptr(GByteArray) events = g_byte_array_new();
    BTClassic *s = bt_classic_new(NULL, 0, false, receive_event, NULL, events, &error_abort);
    const uint8_t accept[] = { 1, 0 };
    const uint8_t reason = 0x13;
    const uint8_t acl[5 + 1021] = { 2, 1, 0x20, 0xfd, 3 };
    uint32_t old = start_page(s, events, PEER);
    peer_send(old, BT_ACCEPT, accept, sizeof(accept));
    g_assert_cmpint(bt_classic_send(s, acl, sizeof(acl)), ==, HCI_SEND_OK);
    peer_send(old, BT_DISCONNECT, &reason, 1);
    uint32_t current = start_page(s, events, PEER);
    peer_send(current, BT_ACCEPT, accept, sizeof(accept));
    g_assert_cmpmem(events->data, events->len, CONNECTED, sizeof(CONNECTED));
    g_byte_array_set_size(events, 0);

    bt_classic_acl_delivered(s, acl, old);
    g_assert_cmpint(radio.sent, !=, BT_ACK);
    bt_classic_acl_delivered(s, acl, current);
    g_assert_cmpint(radio.sent, ==, BT_ACK);
    g_assert_cmpuint(radio.id, ==, current);

    const uint8_t oversized[] = { 2, 1, 0x20, 0xfe, 3 };
    g_assert_false(bt_classic_can_send_acl(s, oversized, sizeof(oversized)));
    g_assert_true(bt_classic_can_send_acl(s, acl, sizeof(acl)));
    for (int i = 0; i < 8; i++)
        g_assert_cmpint(bt_classic_send(s, acl, sizeof(acl)), ==, HCI_SEND_OK);
    peer_send(old, BT_ACK, NULL, 0);
    g_assert_cmpint(bt_classic_send(s, acl, sizeof(acl)), ==, HCI_SEND_RETRY);
    peer_send(current, BT_ACK, NULL, 0);
    const uint8_t completed[] = { 4, 0x13, 5, 1, 1, 0, 1, 0 };
    g_assert_cmpmem(events->data, events->len, completed, sizeof(completed));
    g_assert_cmpint(bt_classic_send(s, acl, sizeof(acl)), ==, HCI_SEND_OK);
    bt_classic_free(s);
}

static void test_shared_acl_credits(void) {
    g_autoptr(GByteArray) events = g_byte_array_new();
    BTClassic *s = bt_classic_new(NULL, 0, false, receive_event, NULL, events, &error_abort);
    const uint8_t accept[] = { 1, 0 };
    uint32_t first = start_page(s, events, PEER);
    peer_send(first, BT_ACCEPT, accept, sizeof(accept));
    BTAddress peer = { .bytes = { 8, 3, 4, 5, 6, 7 } };
    uint32_t id = start_page(s, events, peer);
    BTMessage second = { peer, id, BT_ACCEPT, accept, sizeof(accept), NULL };
    radio.receive(radio.opaque, &second);

    const uint8_t a[] = { 2, 1, 0x20, 1, 0, 0xaa };
    const uint8_t b[] = { 2, 2, 0x20, 1, 0, 0xbb };
    for (int i = 0; i < 4; i++) {
        g_assert_cmpint(bt_classic_send(s, a, sizeof(a)), ==, HCI_SEND_OK);
        g_assert_cmpint(bt_classic_send(s, b, sizeof(b)), ==, HCI_SEND_OK);
    }
    g_assert_cmpint(bt_classic_send(s, b, sizeof(b)), ==, HCI_SEND_RETRY);
    peer_send(first, BT_ACK, NULL, 0);
    g_assert_cmpint(bt_classic_send(s, b, sizeof(b)), ==, HCI_SEND_OK);
    g_assert_cmpint(bt_classic_send(s, a, sizeof(a)), ==, HCI_SEND_RETRY);

    const uint8_t reason = 0x13;
    peer_send(first, BT_DISCONNECT, &reason, 1);
    for (int i = 0; i < 3; i++)
        g_assert_cmpint(bt_classic_send(s, b, sizeof(b)), ==, HCI_SEND_OK);
    g_assert_cmpint(bt_classic_send(s, b, sizeof(b)), ==, HCI_SEND_RETRY);
    bt_classic_free(s);
}

static void test_address(gconstpointer data) {
    g_autoptr(GByteArray) events = g_byte_array_new();
    BTClassic *s = bt_classic_new(NULL, 0, false, receive_event, NULL, events, &error_abort);
    const uint8_t requested[] = { 0x47, 1, 0x28, 0x41, 0x0d, 0 };
    const uint8_t complete[] = { 4, 0x0e, 4, 1, 6, 0xfc, 0 };
    g_assert_true(bt_classic_set_address(s, 0xfc06, requested));
    g_assert_cmpmem(radio.candidate.bytes, 6, requested, 6);
    uint32_t id = radio.id;
    if (data) {
        peer_send(id + 1, BT_ADDRESS_PROBE, requested, sizeof(requested));
        g_assert_cmpint(radio.sent, ==, BT_ADDRESS_BUSY);
        g_assert_cmpuint(radio.id, ==, id + 1);
        peer_send(id - 1, BT_ADDRESS_PROBE, requested, sizeof(requested));
    } else {
        peer_send(id, BT_ADDRESS_BUSY, NULL, 0);
    }
    g_assert_cmpint(radio.sent, ==, BT_ADDRESS_PROBE);
    g_assert_cmphex(radio.candidate.bytes[5], ==, 2);
    BTAddress assigned = radio.candidate;
    peer_send(id, BT_ADDRESS_BUSY, NULL, 0);
    g_assert_cmpuint(events->len, ==, 0);
    finish_probe();
    g_assert_cmpmem(events->data, events->len, complete, sizeof(complete));

    g_byte_array_set_size(events, 0);
    g_assert_true(bt_classic_set_address(s, 0xfc06, requested));
    g_assert_cmpmem(events->data, events->len, complete, sizeof(complete));
    g_byte_array_set_size(events, 0);
    const uint8_t read[] = { 1, 9, 0x10, 0 };
    g_assert_cmpint(bt_classic_send(s, read, sizeof(read)), ==, HCI_SEND_OK);
    g_assert_cmpuint(events->len, ==, 13);
    g_assert_cmpmem(events->data + 7, 6, assigned.bytes, 6);

    peer_send(42, BT_ADDRESS_PROBE, assigned.bytes, 6);
    g_assert_cmpint(radio.sent, ==, BT_ADDRESS_BUSY);
    g_assert_cmpuint(radio.id, ==, 42);
    bt_classic_free(s);
}

static void test_inquiry_access_code(void) {
    g_autoptr(GByteArray) events = g_byte_array_new();
    BTClassic *s = bt_classic_new(NULL, 0, false, receive_event, NULL, events, &error_abort);
    const uint8_t scan[] = { 1, 0x1a, 0x0c, 1, 1 };
    const uint8_t limited[] = { 1, 0x3a, 0x0c, 4, 1, 0, 0x8b, 0x9e };
    const uint8_t giac[] = { 0x33, 0x8b, 0x9e };
    const uint8_t liac[] = { 0, 0x8b, 0x9e };
    g_assert_cmpint(bt_classic_send(s, scan, sizeof(scan)), ==, HCI_SEND_OK);
    peer_send(1, BT_INQUIRY, giac, sizeof(giac));
    g_assert_cmpuint(radio.id, ==, 1);
    g_assert_cmpint(bt_classic_send(s, limited, sizeof(limited)), ==, HCI_SEND_OK);
    peer_send(2, BT_INQUIRY, giac, sizeof(giac));
    g_assert_cmpuint(radio.id, ==, 1);
    peer_send(3, BT_INQUIRY, liac, sizeof(liac));
    g_assert_cmpuint(radio.id, ==, 3);
    bt_classic_free(s);
}

static void test_random_address(void) {
    g_autoptr(GByteArray) events = g_byte_array_new();
    BTClassic *s = bt_classic_new(NULL, 0, true, receive_event, NULL, events, &error_abort);
    g_autofree char *original = bt_classic_format_address(s);
    const uint8_t requested[] = { 0x47, 1, 0x28, 0x41, 0x0d, 0 };
    const uint8_t reset[] = { 1, 3, 0x0c, 0 };
    const uint8_t complete[] = { 4, 0x0e, 4, 1, 6, 0xfc, 0 };
    g_assert_true(bt_classic_set_address(s, 0xfc06, requested));
    g_assert_cmpmem(events->data, events->len, complete, sizeof(complete));
    g_assert_cmpint(bt_classic_send(s, reset, sizeof(reset)), ==, HCI_SEND_OK);
    g_byte_array_set_size(events, 0);
    g_assert_true(bt_classic_set_address(s, 0xfc06, requested));
    g_assert_cmpmem(events->data, events->len, complete, sizeof(complete));
    g_autofree char *current = bt_classic_format_address(s);
    g_assert_cmpstr(current, ==, original);
    bt_classic_free(s);
}

static void test_address_reset(void) {
    g_autoptr(GByteArray) events = g_byte_array_new();
    BTClassic *s = bt_classic_new(NULL, 0, false, receive_event, NULL, events, &error_abort);
    g_autofree char *original = bt_classic_format_address(s);
    g_assert_true(bt_classic_set_address(s, 0xfc06, PEER.bytes));
    const uint8_t reset[] = { 1, 3, 0x0c, 0 };
    g_assert_cmpint(bt_classic_send(s, reset, sizeof(reset)), ==, HCI_SEND_OK);
    finish_probe();
    const uint8_t complete[] = { 4, 0x0e, 4, 1, 3, 0x0c, 0 };
    g_assert_cmpmem(events->data, events->len, complete, sizeof(complete));
    g_autofree char *current = bt_classic_format_address(s);
    g_assert_cmpstr(current, ==, original);
    bt_classic_free(s);
}

static void test_notify(void *_opaque, QEMUClockType _type) {
}

int main(int argc, char **argv) {
    g_test_init(&argc, &argv, NULL);
    qcrypto_random_init(&error_abort);
    qemu_virtual_timers_on_vcpu = true;
    qemu_init_clocks(test_notify);
    qemu_clock_enable(QEMU_CLOCK_VIRTUAL, true);
    qemu_clock_set_virtual_timers_thread();
    g_test_add_func("/bt-classic/inquiry-access-code", test_inquiry_access_code);
    g_test_add_func("/bt-classic/random-address", test_random_address);
    g_test_add_func("/bt-classic/address-reset", test_address_reset);
    g_test_add_data_func("/bt-classic/address-busy", NULL, test_address);
    g_test_add_data_func("/bt-classic/address-race", GINT_TO_POINTER(1), test_address);
    g_test_add_data_func("/bt-classic/outgoing-wins", GINT_TO_POINTER(1), test_collision);
    g_test_add_data_func("/bt-classic/incoming-wins", NULL, test_collision);
    g_test_add_func("/bt-classic/acl-credits", test_acl_credits);
    g_test_add_func("/bt-classic/shared-acl-credits", test_shared_acl_credits);
    return g_test_run();
}
