/* SPDX-License-Identifier: GPL-2.0-or-later */
#include "qemu/osdep.h"
#include "qemu/bswap.h"
#include "crypto/random.h"
#include "qapi/error.h"
#include "qemu/timer.h"
#include "hw/bluetooth/bt-hci.h"
#include "hw/bluetooth/bt-radio.h"

#define BT_ACL_MTU 1021
#define BT_ACL_BUFFERS 8
#define BT_SCO_MTU 64
#define BT_SCO_BUFFERS 8
#define BT_SCO_HANDLE_OFFSET 0x100
#define BT_PROBE_INTERVAL_US 5000
#define BT_ADDRESS_ATTEMPTS 3
#define BT_RSSI (-20)
#define BT_SLOT_US 625
#define BT_PAGE_RETRY_US 100000
#define BT_AUTH_TIMEOUT_MS 30000

enum bt_command_group {
    BT_LINK_CONTROL = 1,
    BT_LINK_POLICY,
    BT_BASEBAND,
    BT_INFORMATION,
    BT_STATUS,
};

enum bt_link_state {
    BT_IDLE,
    BT_SEARCH,
    BT_OUTGOING,
    BT_INCOMING,
    BT_PAIRING,
    BT_CONNECTED,
};

enum bt_sco_state {
    BT_SCO_NONE,
    BT_SCO_OUTGOING,
    BT_SCO_INCOMING,
    BT_SCO_CONNECTED,
};

enum bt_auth_phase {
    BT_AUTH_IDLE,
    BT_WAIT_HOST,
    BT_WAIT_PEER,
};

enum bt_secret {
    BT_SECRET_NONE,
    BT_SECRET_KEY,
    BT_SECRET_PIN,
};

typedef struct BTLink {
    BTClassic *controller;
    BTAddress peer;
    uint32_t id;
    uint16_t handle;
    uint16_t policy;
    uint16_t supervision;
    uint8_t pending;
    enum bt_link_state state;
    enum bt_sco_state sco;
    enum bt_auth_phase auth_phase;
    bool initiator;
    bool authenticated;
    uint8_t proof[32];
    uint8_t pending_key[HCI_LINK_KEY_SIZE];
    uint8_t role;
    uint8_t encryption;
    QEMUTimer *timer;
    QEMUTimer *auth_timer;
    int64_t deadline_us;
    bool require_auth;
    bool auth_requested;
    enum bt_secret secret;
    enum bt_secret peer_secret;
} BTLink;

typedef struct BTSettings {
    uint8_t name[HCI_MAX_NAME_LENGTH];
    uint8_t device_class[3];
    uint8_t scan;
    uint8_t inquiry_mode;
    uint8_t auth;
    uint8_t accept_timeout[2];
    uint8_t page_timeout[2];
    uint8_t policy[2];
    uint8_t iac[7];
    uint8_t mask[8];
    uint8_t filter[7];
} BTSettings;

struct BTClassic {
    BTAddress address;
    BTAddress requested;
    BTAddress pending_address;
    BTAddress candidate;
    QEMUTimer *probe_timer;
    uint32_t probe_id;
    uint16_t address_opcode;
    uint8_t attempts;
    bool probe_repeated;
    bool random_address;
    BTRadio *radio;
    BTOutput *receive;
    BTFlushACL *flush_acl;
    void *opaque;
    BTSettings config;
    BTLink links[7];
    QEMUTimer *inquiry_timer;
    uint32_t inquiry;
    uint8_t lap[3];
    int64_t inquiry_end_ms;
    uint8_t limit;
    uint8_t count;
    BTAddress results[255];
    QEMUTimer *name_timer;
    uint32_t name_request;
    int64_t name_deadline_us;
    BTAddress remote;
};

typedef struct BTEvent {
    uint8_t type;
    uint8_t code;
    uint8_t length;
    uint8_t data[HCI_MAX_EVENT_PLEN];
} BTEvent;

typedef struct BTInquiry {
    uint8_t lap[3];
    uint8_t duration;
    uint8_t limit;
} BTInquiry;

typedef struct BTCommandStatus {
    uint8_t status;
    uint8_t credits;
    uint16_t opcode;
} QEMU_PACKED BTCommandStatus;

typedef struct BTCommandResult {
    uint8_t credits;
    uint16_t opcode;
    uint8_t status;
    uint8_t data[HCI_MAX_EVENT_PLEN - 4];
} QEMU_PACKED BTCommandResult;

typedef struct BTInquiryResult {
    uint8_t count;
    BTAddress peer;
    uint8_t repetition;
    uint8_t reserved;
    union BTInquiryData {
        struct BTStandardResult {
            uint8_t scan_mode;
            uint8_t device_class[3];
            uint8_t clock[2];
        } standard;
        struct BTRSSIResult {
            uint8_t device_class[3];
            uint8_t clock[2];
            int8_t rssi;
        } rssi;
    } data;
} BTInquiryResult;

typedef struct BTHandleValue {
    uint16_t handle;
    uint8_t value;
} QEMU_PACKED BTHandleValue;

typedef struct BTLinkSetting {
    uint16_t handle;
    uint16_t value;
} QEMU_PACKED BTLinkSetting;

typedef struct BTLinkEvent {
    uint8_t status;
    uint16_t handle;
    uint8_t value;
} QEMU_PACKED BTLinkEvent;

typedef struct BTRoleChange {
    uint8_t status;
    BTAddress peer;
    uint8_t role;
} BTRoleChange;

typedef struct BTCompleted {
    uint8_t count;
    uint16_t handle;
    uint16_t packets;
} QEMU_PACKED BTCompleted;

typedef struct BTBuffers {
    uint16_t acl_size;
    uint8_t sco_size;
    uint16_t acl_count;
    uint16_t sco_count;
} QEMU_PACKED BTBuffers;

typedef struct BTVersion {
    uint8_t lmp;
    uint16_t manufacturer;
    uint16_t subversion;
} QEMU_PACKED BTVersion;

typedef struct BTLocalVersion {
    uint8_t hci;
    uint16_t revision;
    BTVersion version;
} QEMU_PACKED BTLocalVersion;

typedef struct BTFeaturePage {
    uint8_t page;
    uint8_t maximum;
    uint8_t features[8];
} BTFeaturePage;

typedef struct BTRemoteInfo {
    uint8_t status;
    uint16_t handle;
    union BTRemoteData {
        BTVersion version;
        BTFeaturePage extended;
        uint8_t features[8];
        uint16_t clock;
    } data;
} QEMU_PACKED BTRemoteInfo;

typedef struct BTConnection {
    uint8_t status;
    uint16_t handle;
    BTAddress peer;
    uint8_t type;
    uint8_t encryption;
} QEMU_PACKED BTConnection;

typedef struct BTAccept {
    uint8_t role;
    uint8_t auth;
} BTAccept;

typedef struct BTRequest {
    BTAddress peer;
    uint8_t device_class[3];
    uint8_t type;
} BTRequest;

typedef struct BTName {
    uint8_t status;
    BTAddress peer;
    uint8_t name[HCI_MAX_NAME_LENGTH];
} BTName;

typedef struct BTPeerValue {
    BTAddress peer;
    uint8_t value;
} BTPeerValue;

typedef struct BTPinReply {
    BTAddress peer;
    uint8_t length;
    uint8_t pin[16];
} BTPinReply;

typedef struct BTKeyReply {
    BTAddress peer;
    uint8_t key[HCI_LINK_KEY_SIZE];
} BTKeyReply;

typedef struct BTKey {
    BTAddress peer;
    uint8_t key[HCI_LINK_KEY_SIZE];
    uint8_t type;
} BTKey;

typedef struct BTACL {
    uint8_t type;
    uint16_t handle;
    uint16_t length;
    uint8_t data[BT_ACL_MTU];
} QEMU_PACKED BTACL;

typedef struct BTSCO {
    uint8_t type;
    uint16_t handle;
    uint8_t length;
    uint8_t data[BT_SCO_MTU];
} QEMU_PACKED BTSCO;

typedef struct BTAddSCO {
    uint16_t handle;
    uint16_t packet_types;
} QEMU_PACKED BTAddSCO;

_Static_assert(sizeof(BTHandleValue) == 3, "HCI handle and parameter");
_Static_assert(sizeof(BTLinkSetting) == 4, "HCI handle and link setting");
_Static_assert(sizeof(BTPeerValue) == 7, "HCI address and parameter");
_Static_assert(sizeof(BTPinReply) == 23, "HCI PIN Code Request Reply");
_Static_assert(sizeof(BTKeyReply) == 22, "HCI Link Key Request Reply");
_Static_assert(sizeof(BTInquiryResult) == 15, "HCI Inquiry Result");
_Static_assert(sizeof(BTBuffers) == 7, "HCI Read Buffer Size");
_Static_assert(sizeof(BTCompleted) == 5, "HCI Number Of Completed Packets");
_Static_assert(sizeof(BTLocalVersion) == 8, "HCI Read Local Version");
_Static_assert(offsetof(BTRemoteInfo, data) == 3, "HCI remote information header");
_Static_assert(sizeof(BTConnection) == 11, "HCI Connection Complete");
_Static_assert(sizeof(BTName) == HCI_MAX_EVENT_PLEN, "HCI Remote Name Request Complete");
_Static_assert(offsetof(BTACL, data) == 5, "HCI ACL header");
_Static_assert(offsetof(BTSCO, data) == 4, "HCI SCO header");
_Static_assert(sizeof(BTAddSCO) == 4, "HCI Add SCO Connection");

static const uint8_t features[8] = { 0x27, 0x28, 0x01, 0x40 };
static const BTLocalVersion version = {
    .hci = 3,
    .revision = const_le16(1),
    .version = { .lmp = 3, .manufacturer = const_le16(0xffff), .subversion = const_le16(1) },
};
static const uint8_t commands[64] = {
    0xb3, 0xbf, 0xf9, 0x01, 0x80, 0xdf, 0xa1, 0xff, 0x30, 0x07, 0, 0x1f, 0xc0, 0, 0xf8, 0x32,
    [20] = 0x10,
};

typedef struct BTSetting {
    uint16_t read;
    uint16_t write;
    size_t offset;
    size_t size;
    uint8_t max;
} BTSetting;

static const BTSetting settings[] = {
    { 0, HCI_OP_SET_EVENT_MASK, offsetof(BTSettings, mask), 8 },
    { HCI_OP_READ_LOCAL_NAME, HCI_OP_WRITE_LOCAL_NAME, offsetof(BTSettings, name), HCI_MAX_NAME_LENGTH },
    { HCI_OP_READ_CLASS_OF_DEV, HCI_OP_WRITE_CLASS_OF_DEV, offsetof(BTSettings, device_class), 3 },
    { HCI_OP_READ_SCAN_ENABLE, HCI_OP_WRITE_SCAN_ENABLE, offsetof(BTSettings, scan), 1, 3 },
    { HCI_OP_READ_INQUIRY_MODE, HCI_OP_WRITE_INQUIRY_MODE, offsetof(BTSettings, inquiry_mode), 1, HCI_INQUIRY_RSSI },
    { HCI_OP_READ_AUTH_ENABLE, HCI_OP_WRITE_AUTH_ENABLE, offsetof(BTSettings, auth), 1, 1 },
    { HCI_OP_READ_CON_ACCEPT_TIMEOUT, HCI_OP_WRITE_CA_TIMEOUT, offsetof(BTSettings, accept_timeout), 2 },
    { HCI_OP_READ_PAGE_TIMEOUT, HCI_OP_WRITE_PG_TIMEOUT, offsetof(BTSettings, page_timeout), 2 },
    { HCI_OP_READ_DEF_LINK_POLICY, HCI_OP_WRITE_DEF_LINK_POLICY, offsetof(BTSettings, policy), 2 },
};

void bt_queue_packet(GQueue *queue, const uint8_t *packet, size_t size, uint32_t link_id) {
    BTQueuedPacket *frame = g_malloc(sizeof(*frame) + size);
    frame->link_id = link_id;
    frame->size = size;
    memcpy(frame->bytes, packet, size);
    g_queue_push_tail(queue, frame);
}

static uint32_t bt_id(void) {
    uint32_t id;
    do {
        id = g_random_int();
    } while (!id);
    return id;
}

static void bt_event(BTClassic *s, uint8_t code, const void *data, size_t len) {
    assert(len <= HCI_MAX_EVENT_PLEN);
    if (code != HCI_EV_CMD_COMPLETE && code != HCI_EV_CMD_STATUS && code != HCI_EV_NUM_COMP_PKTS &&
        !(ldq_le_p(s->config.mask) & (1ULL << (code - 1)))) {
        return;
    }
    BTEvent event = { .type = HCI_EVENT_PKT, .code = code, .length = len };
    memcpy(event.data, data, len);
    s->receive(s->opaque, (uint8_t *) &event, offsetof(BTEvent, data) + len, 0);
}

static void bt_complete(BTClassic *s, uint16_t op, uint8_t status, const void *data, size_t len) {
    BTCommandResult reply = { .credits = 1, .opcode = cpu_to_le16(op), .status = status };
    assert(len <= sizeof(reply.data));
    if (len)
        memcpy(reply.data, data, len);
    bt_event(s, HCI_EV_CMD_COMPLETE, &reply, offsetof(BTCommandResult, data) + len);
}

static void bt_status(BTClassic *s, uint16_t op, uint8_t status) {
    BTCommandStatus reply = { status, 1, cpu_to_le16(op) };
    bt_event(s, HCI_EV_CMD_STATUS, &reply, sizeof(reply));
}

static BTLink *bt_find(BTClassic *s, BTAddress peer) {
    for (size_t i = 0; i < ARRAY_SIZE(s->links); i++) {
        BTLink *link = &s->links[i];
        if (link->state && !memcmp(&link->peer, &peer, sizeof(peer)))
            return link;
    }
    return NULL;
}

static BTLink *bt_handle(BTClassic *s, uint16_t handle) {
    if (!handle || handle > ARRAY_SIZE(s->links))
        return NULL;
    BTLink *link = &s->links[handle - 1];
    return link->state == BT_CONNECTED ? link : NULL;
}

static BTLink *bt_sco_find(BTClassic *s, uint16_t handle) {
    BTLink *link = bt_handle(s, handle - BT_SCO_HANDLE_OFFSET);
    return link && link->sco == BT_SCO_CONNECTED ? link : NULL;
}

static void bt_sco_complete(BTLink *link, uint8_t status) {
    link->sco = status ? BT_SCO_NONE : BT_SCO_CONNECTED;
    BTConnection event = {
        .status = status,
        .handle = cpu_to_le16(link->handle + BT_SCO_HANDLE_OFFSET),
        .peer = link->peer,
        .type = SCO_LINK,
    };
    bt_event(link->controller, HCI_EV_CONN_COMPLETE, &event, sizeof(event));
}

static void bt_sco_end(BTLink *link, uint8_t reason) {
    bool connected = link->sco == BT_SCO_CONNECTED;
    link->sco = BT_SCO_NONE;
    if (!connected)
        return;
    BTLinkEvent event = { 0, cpu_to_le16(link->handle + BT_SCO_HANDLE_OFFSET), reason };
    bt_event(link->controller, HCI_EV_DISCONN_COMPLETE, &event, sizeof(event));
}

static BTLink *bt_link_new(BTClassic *s, BTAddress peer, uint32_t id, enum bt_link_state state) {
    if (s->probe_id)
        return NULL;
    for (size_t i = 0; i < ARRAY_SIZE(s->links); i++) {
        BTLink *link = &s->links[i];
        if (link->state)
            continue;
        *link = (BTLink) {
            .controller = s,
            .peer = peer,
            .id = id,
            .handle = i + 1,
            .policy = lduw_le_p(s->config.policy),
            .supervision = 0x7d00,
            .state = state,
            .require_auth = s->config.auth,
            .timer = link->timer,
            .auth_timer = link->auth_timer,
        };
        uint16_t slots = lduw_le_p(state == BT_INCOMING ? s->config.accept_timeout : s->config.page_timeout);
        link->deadline_us = qemu_clock_get_us(QEMU_CLOCK_VIRTUAL) + slots * BT_SLOT_US;
        if (state == BT_INCOMING)
            timer_mod(link->timer, link->deadline_us);
        return link;
    }
    return NULL;
}

static void bt_link_release(BTLink *link) {
    timer_del(link->timer);
    timer_del(link->auth_timer);
    bt_radio_close(link->controller->radio, link->peer, link->id);
    bool connected = link->state == BT_CONNECTED;
    link->pending = 0;
    link->state = BT_IDLE;
    link->sco = BT_SCO_NONE;
    if (connected && link->controller->flush_acl)
        link->controller->flush_acl(link->controller->opaque, link->handle);
}

static void bt_link_activity(BTLink *link) {
    if (!link->supervision) {
        timer_del(link->timer);
        return;
    }
    int64_t now = qemu_clock_get_us(QEMU_CLOCK_VIRTUAL);
    int64_t timeout_us = link->supervision * BT_SLOT_US;
    link->deadline_us = now + timeout_us;
    timer_mod(link->timer, now + timeout_us / 2);
}

static void bt_link_complete(BTLink *link, uint8_t status) {
    BTConnection event = {
        .status = status,
        .handle = status ? 0 : cpu_to_le16(link->handle),
        .peer = link->peer,
        .type = ACL_LINK,
    };
    if (status) {
        bt_link_release(link);
    } else {
        link->state = BT_CONNECTED;
        bt_link_activity(link);
    }
    bt_event(link->controller, HCI_EV_CONN_COMPLETE, &event, sizeof(event));
}

static void bt_link_end(BTLink *link, uint8_t reason) {
    if (link->state != BT_CONNECTED) {
        bt_link_complete(link, reason);
        return;
    }
    bt_sco_end(link, reason);
    BTLinkEvent event = { 0, cpu_to_le16(link->handle), reason };
    bt_link_release(link);
    bt_event(link->controller, HCI_EV_DISCONN_COMPLETE, &event, sizeof(event));
}

static bool bt_link_send(BTLink *link, enum bt_message type, const void *data, size_t len) {
    if (bt_radio_send(link->controller->radio, link->peer, link->id, type, data, len))
        return true;
    bt_link_end(link, HCI_ERROR_CONN_TIMEOUT);
    return false;
}

static void bt_link_timer(void *opaque) {
    BTLink *link = opaque;
    int64_t now = qemu_clock_get_us(QEMU_CLOCK_VIRTUAL);
    if (link->state == BT_CONNECTED) {
        if (now >= link->deadline_us) {
            bt_link_end(link, HCI_ERROR_CONN_TIMEOUT);
        } else {
            timer_mod(link->timer, link->deadline_us);
            bt_link_send(link, BT_PING, NULL, 0);
        }
        return;
    }
    if (link->state == BT_SEARCH && now < link->deadline_us) {
        timer_mod(link->timer, MIN(now + BT_PAGE_RETRY_US, link->deadline_us));
        bt_radio_query(link->controller->radio, link->peer, link->id, BT_LOCATE, NULL, 0);
        return;
    }
    uint8_t reason = HCI_ERROR_PAGE_TIMEOUT;
    if (link->state == BT_INCOMING) {
        reason = HCI_ERROR_ACCEPT_TIMEOUT;
    } else if (link->state == BT_OUTGOING) {
        reason = HCI_ERROR_CONN_TIMEOUT;
    }
    if (link->state != BT_SEARCH)
        bt_radio_send(link->controller->radio, link->peer, link->id, BT_DISCONNECT, &reason, 1);
    bt_link_end(link, reason);
}

static void bt_reset(BTClassic *s) {
    timer_del(s->probe_timer);
    s->probe_id = 0;
    s->inquiry = 0;
    s->name_request = 0;
    timer_del(s->inquiry_timer);
    timer_del(s->name_timer);
    for (size_t i = 0; i < ARRAY_SIZE(s->links); i++) {
        BTLink *link = &s->links[i];
        if (!link->state)
            continue;
        uint8_t reason = HCI_ERROR_REMOTE_POWER_OFF;
        bt_radio_send(s->radio, link->peer, link->id, BT_DISCONNECT, &reason, 1);
        bt_link_release(link);
    }
    s->config = (BTSettings) {
        .name = "QEMU",
        .accept_timeout = { 0x40, 0x1f },
        .page_timeout = { 0, 0x20 },
        .iac = { 1, 0x33, 0x8b, 0x9e },
    };
    memset(s->config.mask, 0xff, sizeof(s->config.mask));
}

static void bt_inquiry_complete(BTClassic *s) {
    uint8_t status = 0;
    s->inquiry = 0;
    timer_del(s->inquiry_timer);
    bt_event(s, HCI_EV_INQUIRY_COMPLETE, &status, 1);
}

static void bt_inquiry_tick(void *opaque) {
    BTClassic *s = opaque;
    int64_t now = qemu_clock_get_ms(QEMU_CLOCK_VIRTUAL);
    if (now >= s->inquiry_end_ms) {
        bt_inquiry_complete(s);
        return;
    }
    timer_mod(s->inquiry_timer, MIN(s->inquiry_end_ms, now + 640));
    bt_radio_query(s->radio, (BTAddress) { 0 }, s->inquiry, BT_INQUIRY, s->lap, sizeof(s->lap));
}

static void bt_inquiry_result(BTClassic *s, BTAddress peer, const uint8_t *device_class) {
    const uint8_t *filter = s->config.filter;
    if (filter[0] == HCI_INQ_RESULT_RETURN_BDADDR && memcmp(filter + 1, &peer, sizeof(peer)))
        return;
    if (filter[0] == HCI_INQ_RESULT_RETURN_CLASS) {
        for (size_t i = 0; i < 3; i++) {
            if ((device_class[i] ^ filter[1 + i]) & filter[4 + i])
                return;
        }
    }
    for (size_t i = 0; i < s->count; i++) {
        if (!memcmp(&s->results[i], &peer, sizeof(peer)))
            return;
    }
    s->results[s->count++] = peer;
    BTInquiryResult result = { .count = 1, .peer = peer, .repetition = HCI_PAGE_SCAN_R1 };
    if (s->config.inquiry_mode == HCI_INQUIRY_RSSI) {
        memcpy(result.data.rssi.device_class, device_class, 3);
        result.data.rssi.rssi = BT_RSSI;
        bt_event(s, HCI_EV_INQUIRY_RESULT_WITH_RSSI, &result, sizeof(result));
    } else {
        memcpy(result.data.standard.device_class, device_class, 3);
        bt_event(s, HCI_EV_INQUIRY_RESULT, &result, sizeof(result));
    }
    if (s->count == s->limit || s->count == ARRAY_SIZE(s->results))
        bt_inquiry_complete(s);
}

static void bt_name_complete(BTClassic *s, uint8_t status, const uint8_t *name) {
    BTName event = { .status = status, .peer = s->remote };
    if (name)
        memcpy(event.name, name, sizeof(event.name));
    timer_del(s->name_timer);
    s->name_request = 0;
    bt_event(s, HCI_EV_REMOTE_NAME, &event, sizeof(event));
}

static void bt_name_timer(void *opaque) {
    BTClassic *s = opaque;
    int64_t now = qemu_clock_get_us(QEMU_CLOCK_VIRTUAL);
    if (now >= s->name_deadline_us) {
        bt_name_complete(s, HCI_ERROR_PAGE_TIMEOUT, NULL);
        return;
    }
    timer_mod(s->name_timer, MIN(now + BT_PAGE_RETRY_US, s->name_deadline_us));
    bt_radio_query(s->radio, s->remote, s->name_request, BT_NAME, NULL, 0);
}

static void bt_auth_complete(BTLink *link, uint8_t status) {
    timer_del(link->auth_timer);
    bool paired = link->secret == BT_SECRET_PIN;
    bool requested = link->auth_requested;
    link->auth_phase = BT_AUTH_IDLE;
    if (!status)
        link->authenticated = true;
    link->peer_secret = BT_SECRET_NONE;
    link->secret = BT_SECRET_NONE;
    link->auth_requested = false;
    if (!status && paired) {
        BTKey key = { .peer = link->peer, .type = HCI_LK_COMBINATION };
        memcpy(key.key, link->pending_key, sizeof(key.key));
        bt_event(link->controller, HCI_EV_LINK_KEY_NOTIFY, &key, sizeof(key));
    }
    if (requested) {
        BTLinkEvent event = { .status = status, .handle = cpu_to_le16(link->handle) };
        bt_event(link->controller, HCI_EV_AUTH_COMPLETE, &event, offsetof(BTLinkEvent, value));
    }
    if (link->state == BT_PAIRING)
        bt_link_complete(link, status);
}

static void bt_auth_timeout(void *opaque) {
    BTLink *link = opaque;
    uint8_t status = HCI_ERROR_AUTH_FAILURE;
    if (bt_link_send(link, BT_AUTH_RESULT, &status, 1))
        bt_auth_complete(link, status);
}

static void bt_auth_request(BTLink *link, enum bt_secret secret) {
    link->auth_phase = BT_WAIT_HOST;
    link->secret = secret;
    timer_mod(link->auth_timer, qemu_clock_get_ms(QEMU_CLOCK_VIRTUAL) + BT_AUTH_TIMEOUT_MS);
    uint8_t event = secret == BT_SECRET_PIN ? HCI_EV_PIN_CODE_REQ : HCI_EV_LINK_KEY_REQ;
    bt_event(link->controller, event, &link->peer, sizeof(link->peer));
}

static void bt_auth_challenge(BTLink *link, enum bt_secret secret, const uint8_t *proof) {
    if (link->auth_phase == BT_WAIT_PEER) {
        bool match = secret == link->secret && !memcmp(link->proof, proof, sizeof(link->proof));
        bt_auth_complete(link, match ? 0 : HCI_ERROR_AUTH_FAILURE);
        return;
    }
    if (link->peer_secret)
        return;
    memcpy(link->proof, proof, sizeof(link->proof));
    link->peer_secret = secret;
    if (link->auth_phase != BT_WAIT_HOST)
        bt_auth_request(link, secret);
}

static void bt_auth_reply(BTLink *link, const uint8_t *secret, size_t len) {
    bool pin = link->secret == BT_SECRET_PIN;
    if (!secret) {
        if (!pin && link->peer_secret != BT_SECRET_KEY) {
            bt_auth_request(link, BT_SECRET_PIN);
            return;
        }
        uint8_t status = pin ? HCI_ERROR_PAIRING_NOT_ALLOWED : HCI_ERROR_KEY_MISSING;
        if ((link->peer_secret || link->state == BT_PAIRING) && !bt_link_send(link, BT_AUTH_RESULT, &status, 1))
            return;
        bt_auth_complete(link, status);
        return;
    }
    BTAddress local = link->controller->address;
    GChecksum *hash = g_checksum_new(G_CHECKSUM_SHA256);
    uint32_t id = htonl(link->id);
    g_checksum_update(hash, (void *) &id, sizeof(id));
    bool first = memcmp(local.bytes, link->peer.bytes, sizeof(local)) < 0;
    g_checksum_update(hash, first ? local.bytes : link->peer.bytes, sizeof(local));
    g_checksum_update(hash, first ? link->peer.bytes : local.bytes, sizeof(local));
    g_checksum_update(hash, secret, len);
    uint8_t digest[32];
    size_t size = sizeof(digest);
    g_checksum_get_digest(hash, digest, &size);
    memcpy(link->pending_key, digest, sizeof(link->pending_key));
    g_checksum_reset(hash);
    g_checksum_update(hash, digest, size);
    g_checksum_get_digest(hash, digest, &size);
    g_checksum_free(hash);
    if (link->peer_secret) {
        bool match = link->secret == link->peer_secret && !memcmp(digest, link->proof, size);
        uint8_t status = match ? 0 : HCI_ERROR_AUTH_FAILURE;
        if (bt_link_send(link, BT_AUTH_RESULT, &status, 1))
            bt_auth_complete(link, status);
    } else {
        memcpy(link->proof, digest, size);
        link->auth_phase = BT_WAIT_PEER;
        bt_link_send(link, pin ? BT_PIN : BT_KEY, digest, size);
    }
}

static void bt_link_change(BTLink *link, enum bt_message type, uint8_t value, bool local) {
    if (local || link->initiator) {
        if (!bt_link_send(link, type, &value, sizeof(value)))
            return;
        if (!link->initiator)
            return;
    }
    if (type == BT_ROLE) {
        link->role = value;
        BTRoleChange event = { .peer = link->peer, .role = value };
        bt_event(link->controller, HCI_EV_ROLE_CHANGE, &event, sizeof(event));
    } else {
        link->encryption = value;
        BTLinkEvent event = { 0, cpu_to_le16(link->handle), value };
        bt_event(link->controller, HCI_EV_ENCRYPT_CHANGE, &event, sizeof(event));
    }
}

static void bt_link_accept(BTLink *link, uint8_t role) {
    link->role = role;
    BTAccept accept = { role, link->require_auth };
    if (!bt_link_send(link, BT_ACCEPT, &accept, sizeof(accept)))
        return;
    if (link->require_auth) {
        timer_del(link->timer);
        link->state = BT_PAIRING;
        timer_mod(link->auth_timer, qemu_clock_get_ms(QEMU_CLOCK_VIRTUAL) + BT_AUTH_TIMEOUT_MS);
    } else {
        bt_link_complete(link, 0);
    }
}

static void bt_page(BTClassic *s, BTAddress peer, uint32_t id, const BTPage *page) {
    BTLink *link = bt_find(s, peer);
    if (link && (s->config.scan & HCI_SCAN_PAGE) && (link->state == BT_SEARCH || link->state == BT_OUTGOING)) {
        if (link->state == BT_OUTGOING && memcmp(s->address.bytes, peer.bytes, sizeof(peer)) < 0) {
            bt_radio_send(s->radio, peer, id, BT_PAGE_COLLISION, NULL, 0);
            bt_radio_close(s->radio, peer, id);
            return;
        }
        bt_radio_close(s->radio, peer, link->id);
        link->id = id;
        link->require_auth |= page->auth;
        bt_link_accept(link, HCI_ROLE_SLAVE);
        return;
    }
    uint8_t reason = link ? HCI_ERROR_CONN_EXISTS : HCI_ERROR_CONN_LIMIT;
    if (!link && (s->config.scan & HCI_SCAN_PAGE)) {
        link = bt_link_new(s, peer, id, BT_INCOMING);
        if (link) {
            link->require_auth |= page->auth;
            BTRequest event = { .peer = peer, .type = ACL_LINK };
            memcpy(event.device_class, page->device_class, sizeof(event.device_class));
            bt_event(s, HCI_EV_CONN_REQUEST, &event, sizeof(event));
            return;
        }
    }
    bt_radio_send(s->radio, peer, id, BT_REJECT, &reason, 1);
    bt_radio_close(s->radio, peer, id);
}

void bt_classic_acl_delivered(BTClassic *s, const uint8_t *packet, uint32_t link_id) {
    const BTACL *acl = (const void *) packet;
    BTLink *link = bt_handle(s, le16_to_cpu(acl->handle) & HCI_ACL_HANDLE_MASK);
    if (link && link->id == link_id)
        bt_link_send(link, BT_ACK, NULL, 0);
}

static BTAddress bt_random_address(void) {
    BTAddress address;
    qcrypto_random_bytes(address.bytes, sizeof(address.bytes), &error_fatal);
    address.bytes[5] = 0x02;
    return address;
}

static void bt_address_probe(BTClassic *s) {
    timer_mod(s->probe_timer, qemu_clock_get_us(QEMU_CLOCK_VIRTUAL) + BT_PROBE_INTERVAL_US);
    BTAddress candidate = s->candidate;
    bt_radio_query(s->radio, (BTAddress) { 0 }, s->probe_id, BT_ADDRESS_PROBE, &candidate, sizeof(candidate));
}

static void bt_address_try(BTClassic *s, BTAddress candidate) {
    s->candidate = candidate;
    s->attempts++;
    s->probe_id = bt_id();
    s->probe_repeated = false;
    bt_address_probe(s);
}

static void bt_address_timeout(void *opaque) {
    BTClassic *s = opaque;
    if (!s->probe_repeated) {
        s->probe_repeated = true;
        bt_address_probe(s);
        return;
    }
    s->requested = s->pending_address;
    s->address = s->candidate;
    s->probe_id = 0;
    bt_complete(s, s->address_opcode, 0, NULL, 0);
}

static void bt_address_conflict(BTClassic *s) {
    if (s->attempts == BT_ADDRESS_ATTEMPTS) {
        timer_del(s->probe_timer);
        s->probe_id = 0;
        bt_complete(s, s->address_opcode, HCI_ERROR_DISALLOWED, NULL, 0);
        return;
    }
    bt_address_try(s, bt_random_address());
}

static void bt_receive(void *opaque, const BTMessage *message) {
    BTAddress peer = message->peer;
    uint32_t id = message->id;
    enum bt_message type = message->type;
    const uint8_t *data = message->data;
    size_t len = message->len;
    BTClassic *s = opaque;
    BTLink *link = bt_find(s, peer);
    BTSettings *cfg = &s->config;
    switch (type) {
        case BT_ADDRESS_PROBE:
            if (len != sizeof(BTAddress))
                return;
            if (!memcmp(data, &s->address, len)) {
                bt_radio_query(s->radio, peer, id, BT_ADDRESS_BUSY, NULL, 0);
            } else if (s->probe_id && !memcmp(data, &s->candidate, len)) {
                if (id < s->probe_id || (id == s->probe_id && memcmp(&peer, &s->address, len) < 0)) {
                    bt_address_conflict(s);
                } else {
                    bt_radio_query(s->radio, peer, id, BT_ADDRESS_BUSY, NULL, 0);
                }
            }
            return;
        case BT_ADDRESS_BUSY:
            if (!len && s->probe_id && id == s->probe_id)
                bt_address_conflict(s);
            return;
        case BT_INQUIRY:
            if (len != 3 || !(cfg->scan & HCI_SCAN_INQUIRY))
                return;
            for (size_t i = 0; i < cfg->iac[0]; i++) {
                if (!memcmp(data, cfg->iac + 1 + i * 3, 3)) {
                    bt_radio_query(s->radio, peer, id, BT_RESULT, cfg->device_class, 3);
                    break;
                }
            }
            return;
        case BT_RESULT:
            if (id == s->inquiry && len == 3)
                bt_inquiry_result(s, peer, data);
            return;
        case BT_NAME:
            if (!len && ((cfg->scan & HCI_SCAN_PAGE) || (link && link->state == BT_CONNECTED)))
                bt_radio_query(s->radio, peer, id, BT_NAME_RESULT, cfg->name, sizeof(cfg->name));
            return;
        case BT_NAME_RESULT:
            if (s->name_request == id && !memcmp(&s->remote, &peer, sizeof(peer)) && len == sizeof(cfg->name))
                bt_name_complete(s, 0, data);
            return;
        case BT_LOCATE:
            if (!len && (cfg->scan & HCI_SCAN_PAGE))
                bt_radio_query(s->radio, peer, id, BT_FOUND, cfg->accept_timeout, sizeof(cfg->accept_timeout));
            return;
        case BT_PAGE: {
            const BTPage *page = (const void *) data;
            if (len == sizeof(*page) && page->auth <= 1) {
                bt_page(s, peer, id, page);
            } else {
                bt_radio_close(s->radio, peer, id);
            }
            return;
        }
        default:
            break;
    }
    if (!link || link->id != id)
        return;
    if (type == BT_LOST) {
        bt_link_end(link, HCI_ERROR_CONN_TIMEOUT);
        return;
    }
    if (type == BT_DISCONNECT && len == 1) {
        bt_link_end(link, data[0] ? data[0] : HCI_ERROR_REMOTE_USER_TERM);
        return;
    }
    if (link->state == BT_SEARCH && type == BT_FOUND && len == sizeof(cfg->accept_timeout)) {
        link->state = BT_OUTGOING;
        int64_t accept_us = lduw_le_p(data) * BT_SLOT_US;
        timer_mod(link->timer, qemu_clock_get_us(QEMU_CLOCK_VIRTUAL) + BT_CONNECT_TIMEOUT_US + accept_us);
        BTPage page = { .auth = link->require_auth };
        memcpy(page.device_class, cfg->device_class, sizeof(page.device_class));
        if (!bt_radio_page(s->radio, message, &page))
            bt_link_end(link, HCI_ERROR_CONN_TIMEOUT);
        return;
    }
    if (link->state == BT_OUTGOING) {
        const BTAccept *accept = (const void *) data;
        if (type == BT_ACCEPT && len == sizeof(*accept) && accept->role <= HCI_ROLE_SLAVE && accept->auth <= 1) {
            link->initiator = true;
            link->role = accept->role ^ 1;
            if (link->require_auth || accept->auth) {
                timer_del(link->timer);
                link->state = BT_PAIRING;
                bt_auth_request(link, BT_SECRET_KEY);
            } else {
                bt_link_complete(link, 0);
            }
        } else if (type == BT_PAGE_COLLISION && !len && memcmp(s->address.bytes, peer.bytes, sizeof(peer)) > 0) {
            bt_radio_close(s->radio, peer, id);
        } else if (type == BT_REJECT && len == 1 && data[0]) {
            bt_link_complete(link, data[0]);
        }
        return;
    }
    if (link->state != BT_CONNECTED && link->state != BT_PAIRING)
        return;
    if (link->state == BT_CONNECTED)
        bt_link_activity(link);
    if (type == BT_PIN || type == BT_KEY) {
        if (len == sizeof(link->proof))
            bt_auth_challenge(link, type == BT_PIN ? BT_SECRET_PIN : BT_SECRET_KEY, data);
        return;
    }
    if (type == BT_AUTH_RESULT && len == 1) {
        if (link->auth_phase == BT_WAIT_PEER || (data[0] && timer_pending(link->auth_timer)))
            bt_auth_complete(link, data[0]);
        return;
    }
    if (link->state == BT_PAIRING)
        return;

    switch (type) {
        case BT_PING:
            bt_link_send(link, BT_PONG, NULL, 0);
            break;
        case BT_SCO_REQUEST: {
            if (len || link->sco != BT_SCO_NONE)
                return;
            link->sco = BT_SCO_INCOMING;
            BTRequest request = { .peer = link->peer, .type = SCO_LINK };
            bt_event(s, HCI_EV_CONN_REQUEST, &request, sizeof(request));
            break;
        }
        case BT_SCO_ACCEPT:
            if (!len && link->sco == BT_SCO_OUTGOING)
                bt_sco_complete(link, 0);
            break;
        case BT_SCO_REJECT:
            if (len == 1 && data[0] && link->sco == BT_SCO_OUTGOING)
                bt_sco_complete(link, data[0]);
            break;
        case BT_SCO_DISCONNECT:
            if (len == 1 && link->sco == BT_SCO_CONNECTED)
                bt_sco_end(link, data[0] ? data[0] : HCI_ERROR_REMOTE_USER_TERM);
            break;
        case BT_SCO_DATA: {
            if (len > BT_SCO_MTU || link->sco != BT_SCO_CONNECTED)
                return;
            BTSCO packet = {
                .type = HCI_SCODATA_PKT,
                .handle = cpu_to_le16(link->handle + BT_SCO_HANDLE_OFFSET),
                .length = len,
            };
            memcpy(packet.data, data, len);
            s->receive(s->opaque, (void *) &packet, offsetof(BTSCO, data) + len, id);
            break;
        }
        case BT_ACL: {
            if (len < 1 || len > BT_ACL_MTU + 1 || data[0] > 3)
                return;
            uint16_t flags = data[0] == 1 ? HCI_ACL_CONTINUATION : HCI_ACL_START;
            BTACL packet = {
                .type = HCI_ACLDATA_PKT,
                .handle = cpu_to_le16(link->handle | flags),
                .length = cpu_to_le16(len - 1),
            };
            memcpy(packet.data, data + 1, len - 1);
            s->receive(s->opaque, (void *) &packet, offsetof(BTACL, data) + len - 1, id);
            break;
        }
        case BT_ACK: {
            if (len || !link->pending)
                return;
            link->pending--;
            BTCompleted completed = { 1, cpu_to_le16(link->handle), cpu_to_le16(1) };
            bt_event(s, HCI_EV_NUM_COMP_PKTS, &completed, sizeof(completed));
            break;
        }
        case BT_ENCRYPT:
            if (len == 1 && data[0] <= 1 && link->authenticated)
                bt_link_change(link, BT_ENCRYPT, data[0], false);
            break;
        case BT_ROLE:
            if (len == 1 && data[0] <= HCI_ROLE_SLAVE)
                bt_link_change(link, BT_ROLE, data[0] ^ 1, false);
            break;
        default:
            break;
    }
}

static void bt_information(BTClassic *s, uint16_t op, const uint8_t *p, size_t len) {
    BTFeaturePage page = { 0 };
    BTBuffers buffers = {
        .acl_size = cpu_to_le16(BT_ACL_MTU),
        .sco_size = BT_SCO_MTU,
        .acl_count = cpu_to_le16(BT_ACL_BUFFERS),
        .sco_count = cpu_to_le16(BT_SCO_BUFFERS),
    };
    const void *value;
    size_t size;
    switch (op) {
        case HCI_OP_READ_LOCAL_VERSION:
            value = &version;
            size = sizeof(version);
            break;
        case HCI_OP_READ_LOCAL_COMMANDS:
            value = commands;
            size = sizeof(commands);
            break;
        case HCI_OP_READ_LOCAL_FEATURES:
            value = features;
            size = sizeof(features);
            break;
        case HCI_OP_READ_LOCAL_EXT_FEATURES:
            if (len != 1 || p[0]) {
                bt_complete(s, op, HCI_ERROR_INVALID_PARAMETERS, NULL, 0);
                return;
            }
            memcpy(page.features, features, sizeof(features));
            bt_complete(s, op, 0, &page, sizeof(page));
            return;
        case HCI_OP_READ_BD_ADDR:
            value = &s->address;
            size = sizeof(s->address);
            break;
        case HCI_OP_READ_BUFFER_SIZE:
            value = &buffers;
            size = sizeof(buffers);
            break;
        default:
            bt_complete(s, op, HCI_ERROR_UNKNOWN_COMMAND, NULL, 0);
            return;
    }
    if (len) {
        bt_complete(s, op, HCI_ERROR_INVALID_PARAMETERS, NULL, 0);
    } else {
        bt_complete(s, op, 0, value, size);
    }
}

static void bt_controller_setting(BTClassic *s, uint16_t op, const uint8_t *p, size_t len) {
    BTSettings *cfg = &s->config;
    for (size_t i = 0; i < ARRAY_SIZE(settings); i++) {
        const BTSetting *setting = &settings[i];
        uint8_t *value = (uint8_t *) cfg + setting->offset;
        if (setting->read && op == setting->read) {
            bt_complete(s, op, len ? HCI_ERROR_INVALID_PARAMETERS : 0, value, setting->size);
            return;
        }
        if (op == setting->write) {
            if (len != setting->size || (setting->max && p[0] > setting->max)) {
                bt_complete(s, op, HCI_ERROR_INVALID_PARAMETERS, NULL, 0);
                return;
            }
            memcpy(value, p, len);
            bt_complete(s, op, 0, NULL, 0);
            return;
        }
    }
    bt_complete(s, op, HCI_ERROR_UNKNOWN_COMMAND, NULL, 0);
}

static void bt_link_setting(BTClassic *s, uint16_t op, const uint8_t *p, size_t len) {
    const BTLinkSetting *setting = (const void *) p;
    bool write = op == HCI_OP_WRITE_LINK_POLICY || op == HCI_OP_WRITE_LINK_SUPERVISION_TIMEOUT;
    if (len != (write ? sizeof(*setting) : sizeof(setting->handle))) {
        bt_complete(s, op, HCI_ERROR_INVALID_PARAMETERS, NULL, 0);
        return;
    }
    BTLink *link = bt_handle(s, le16_to_cpu(setting->handle));
    BTLinkSetting result = { .handle = setting->handle };
    if (link) {
        switch (op) {
            case HCI_OP_READ_LINK_POLICY:
                result.value = cpu_to_le16(link->policy);
                break;
            case HCI_OP_WRITE_LINK_POLICY:
                link->policy = le16_to_cpu(setting->value);
                break;
            case HCI_OP_READ_LINK_SUPERVISION_TIMEOUT:
                result.value = cpu_to_le16(link->supervision);
                break;
            case HCI_OP_WRITE_LINK_SUPERVISION_TIMEOUT:
                link->supervision = le16_to_cpu(setting->value);
                bt_link_activity(link);
                break;
        }
    }
    bt_complete(s, op, link ? 0 : HCI_ERROR_UNKNOWN_CONN_ID, &result, write ? sizeof(result.handle) : sizeof(result));
}

static void bt_baseband(BTClassic *s, uint16_t op, const uint8_t *p, size_t len) {
    BTSettings *cfg = &s->config;
    uint8_t result[4] = { 0 };
    switch (op) {
        case HCI_OP_READ_LINK_SUPERVISION_TIMEOUT:
        case HCI_OP_WRITE_LINK_SUPERVISION_TIMEOUT:
            bt_link_setting(s, op, p, len);
            return;
        case HCI_OP_RESET:
            if (len)
                break;
            bt_reset(s);
            bt_complete(s, op, 0, NULL, 0);
            return;
        case HCI_OP_READ_VOICE_SETTING:
            if (len)
                break;
            stw_le_p(result, 0x60);
            bt_complete(s, op, 0, result, 2);
            return;
        case HCI_OP_READ_STORED_LINK_KEY:
        case HCI_OP_DELETE_STORED_LINK_KEY:
            if (len != 7)
                break;
            bt_complete(s, op, 0, result, op == HCI_OP_READ_STORED_LINK_KEY ? 4 : 2);
            return;
        case HCI_OP_SET_EVENT_FLT:
            if (len == 1 && p[0] == HCI_FLT_CLEAR_ALL) {
                memset(cfg->filter, 0, sizeof(cfg->filter));
            } else if (len == 2 && p[0] == HCI_FLT_INQ_RESULT && p[1] == HCI_INQ_RESULT_RETURN_ALL) {
                cfg->filter[0] = HCI_INQ_RESULT_RETURN_ALL;
            } else if (len == 8 && p[0] == HCI_FLT_INQ_RESULT &&
                (p[1] == HCI_INQ_RESULT_RETURN_BDADDR || p[1] == HCI_INQ_RESULT_RETURN_CLASS)) {
                memcpy(cfg->filter, p + 1, sizeof(cfg->filter));
            } else {
                break;
            }
            bt_complete(s, op, 0, NULL, 0);
            return;
        case HCI_OP_READ_NUM_SUPPORTED_IAC:
            if (len)
                break;
            result[0] = 2;
            bt_complete(s, op, 0, result, 1);
            return;
        case HCI_OP_READ_CURRENT_IAC_LAP:
            if (len)
                break;
            bt_complete(s, op, 0, cfg->iac, 1 + 3 * cfg->iac[0]);
            return;
        case HCI_OP_WRITE_CURRENT_IAC_LAP:
            if (!len || !p[0] || p[0] > 2 || len != 1 + 3 * p[0])
                break;
            memcpy(cfg->iac, p, len);
            bt_complete(s, op, 0, NULL, 0);
            return;
        default:
            bt_controller_setting(s, op, p, len);
            return;
    }
    bt_complete(s, op, HCI_ERROR_INVALID_PARAMETERS, NULL, 0);
}

static void bt_link_policy(BTClassic *s, uint16_t op, const uint8_t *p, size_t len) {
    switch (op) {
        case HCI_OP_SWITCH_ROLE: {
            const BTPeerValue *param = (const void *) p;
            if (len != sizeof(*param) || param->value > 1) {
                bt_status(s, op, HCI_ERROR_INVALID_PARAMETERS);
                return;
            }
            BTLink *link = bt_find(s, param->peer);
            if (!link || link->state != BT_CONNECTED) {
                bt_status(s, op, HCI_ERROR_UNKNOWN_CONN_ID);
                return;
            }
            bt_status(s, op, 0);
            bt_link_change(link, BT_ROLE, param->value, true);
            return;
        }
        case HCI_OP_ROLE_DISCOVERY: {
            if (len != sizeof(uint16_t)) {
                bt_complete(s, op, HCI_ERROR_INVALID_PARAMETERS, NULL, 0);
                return;
            }
            uint16_t handle = lduw_le_p(p);
            BTLink *link = bt_handle(s, handle);
            BTHandleValue result = { .handle = cpu_to_le16(handle) };
            if (link)
                result.value = link->role;
            bt_complete(s, op, link ? 0 : HCI_ERROR_UNKNOWN_CONN_ID, &result, sizeof(result));
            return;
        }
        case HCI_OP_READ_LINK_POLICY:
        case HCI_OP_WRITE_LINK_POLICY:
            bt_link_setting(s, op, p, len);
            return;
        default:
            bt_controller_setting(s, op, p, len);
    }
}

static void bt_status_parameter(BTClassic *s, uint16_t op, const uint8_t *p, size_t len) {
    uint16_t handle = len == sizeof(uint16_t) ? lduw_le_p(p) : 0;
    BTLink *link = bt_handle(s, handle);
    BTHandleValue result = { .handle = cpu_to_le16(handle) };
    switch (op) {
        case HCI_OP_READ_RSSI:
            result.value = BT_RSSI;
            break;
        case HCI_OP_READ_LINK_QUALITY:
            result.value = 255;
            break;
        case HCI_OP_READ_ENCRYPTION_KEY_SIZE:
            if (link && link->encryption)
                result.value = HCI_LINK_KEY_SIZE;
            break;
        default:
            bt_complete(s, op, HCI_ERROR_UNKNOWN_COMMAND, NULL, 0);
            return;
    }
    if (len != sizeof(handle)) {
        bt_complete(s, op, HCI_ERROR_INVALID_PARAMETERS, NULL, 0);
        return;
    }
    bt_complete(s, op, link ? 0 : HCI_ERROR_UNKNOWN_CONN_ID, &result, sizeof(result));
}

static void bt_remote_info(BTClassic *s, uint16_t op, const uint8_t *p, size_t len) {
    const BTHandleValue *param = (const void *) p;
    bool extended = op == HCI_OP_READ_REMOTE_EXT_FEATURES;
    size_t expected = extended ? sizeof(*param) : sizeof(param->handle);
    if (len != expected || (extended && param->value)) {
        bt_status(s, op, HCI_ERROR_INVALID_PARAMETERS);
        return;
    }
    uint16_t handle = le16_to_cpu(param->handle);
    if (!bt_handle(s, handle)) {
        bt_status(s, op, HCI_ERROR_UNKNOWN_CONN_ID);
        return;
    }
    bt_status(s, op, 0);
    BTRemoteInfo event = { .handle = cpu_to_le16(handle) };
    size_t header = offsetof(BTRemoteInfo, data);
    switch (op) {
        case HCI_OP_READ_REMOTE_VERSION:
            event.data.version = version.version;
            bt_event(s, HCI_EV_REMOTE_VERSION, &event, header + sizeof(event.data.version));
            break;
        case HCI_OP_READ_REMOTE_FEATURES:
            memcpy(event.data.features, features, sizeof(features));
            bt_event(s, HCI_EV_REMOTE_FEATURES, &event, header + sizeof(event.data.features));
            break;
        case HCI_OP_READ_REMOTE_EXT_FEATURES:
            memcpy(event.data.extended.features, features, sizeof(features));
            bt_event(s, HCI_EV_REMOTE_EXT_FEATURES, &event, header + sizeof(event.data.extended));
            break;
        case HCI_OP_READ_CLOCK_OFFSET:
            bt_event(s, HCI_EV_CLOCK_OFFSET, &event, header + sizeof(event.data.clock));
            break;
    }
}

static void bt_handle_command(BTClassic *s, uint16_t op, const uint8_t *p, size_t len) {
    const BTHandleValue *param = (const void *) p;
    size_t expected = op == HCI_OP_AUTH_REQUESTED ? sizeof(param->handle) : sizeof(*param);
    if (len != expected || (op == HCI_OP_SET_CONN_ENCRYPT && param->value > 1)) {
        bt_status(s, op, HCI_ERROR_INVALID_PARAMETERS);
        return;
    }
    BTLink *sco = op == HCI_OP_DISCONNECT ? bt_sco_find(s, le16_to_cpu(param->handle)) : NULL;
    if (sco) {
        bt_status(s, op, 0);
        if (bt_link_send(sco, BT_SCO_DISCONNECT, &param->value, 1))
            bt_sco_end(sco, HCI_ERROR_LOCAL_HOST_TERM);
        return;
    }
    BTLink *link = bt_handle(s, le16_to_cpu(param->handle));
    if (!link) {
        bt_status(s, op, HCI_ERROR_UNKNOWN_CONN_ID);
        return;
    }
    switch (op) {
        case HCI_OP_DISCONNECT:
            bt_status(s, op, 0);
            if (bt_link_send(link, BT_DISCONNECT, &param->value, 1))
                bt_link_end(link, HCI_ERROR_LOCAL_HOST_TERM);
            return;
        case HCI_OP_AUTH_REQUESTED:
            if (link->auth_phase != BT_AUTH_IDLE)
                break;
            bt_status(s, op, 0);
            link->auth_requested = true;
            bt_auth_request(link, BT_SECRET_KEY);
            return;
        case HCI_OP_SET_CONN_ENCRYPT:
            if (!link->authenticated)
                break;
            bt_status(s, op, 0);
            bt_link_change(link, BT_ENCRYPT, param->value, true);
            return;
    }
    bt_status(s, op, HCI_ERROR_DISALLOWED);
}

static void bt_peer_command(BTClassic *s, uint16_t op, const uint8_t *p, size_t len) {
    BTAddress peer = { 0 };
    BTLink *link = NULL;
    if (len >= sizeof(peer)) {
        memcpy(&peer, p, sizeof(peer));
        link = bt_find(s, peer);
    }
    const BTPeerValue *param = (const void *) p;
    switch (op) {
        case HCI_OP_REMOTE_NAME_REQ:
            if (len != 10) {
                bt_status(s, op, HCI_ERROR_INVALID_PARAMETERS);
                return;
            }
            if (s->name_request) {
                bt_status(s, op, HCI_ERROR_DISALLOWED);
                return;
            }
            s->remote = peer;
            s->name_request = bt_id();
            bt_status(s, op, 0);
            s->name_deadline_us = qemu_clock_get_us(QEMU_CLOCK_VIRTUAL) + lduw_le_p(s->config.page_timeout) * BT_SLOT_US;
            bt_name_timer(s);
            return;
        case HCI_OP_REMOTE_NAME_CANCEL:
            if (len != sizeof(peer))
                break;
            if (!s->name_request || memcmp(&s->remote, &peer, sizeof(peer))) {
                bt_complete(s, op, HCI_ERROR_UNKNOWN_CONN_ID, &peer, sizeof(peer));
                return;
            }
            bt_complete(s, op, 0, &peer, sizeof(peer));
            bt_name_complete(s, HCI_ERROR_UNKNOWN_CONN_ID, NULL);
            return;
        case HCI_OP_CREATE_CONN:
            if (len != 13 || !memcmp(&peer, &s->address, sizeof(peer))) {
                bt_status(s, op, HCI_ERROR_INVALID_PARAMETERS);
                return;
            }
            if (link) {
                bt_status(s, op, HCI_ERROR_CONN_EXISTS);
                return;
            }
            link = bt_link_new(s, peer, bt_id(), BT_SEARCH);
            bt_status(s, op, link ? 0 : HCI_ERROR_CONN_LIMIT);
            if (link)
                bt_link_timer(link);
            return;
        case HCI_OP_CREATE_CONN_CANCEL: {
            if (len != sizeof(peer))
                break;
            if (!link || (link->state != BT_SEARCH && link->state != BT_OUTGOING)) {
                bt_complete(s, op, HCI_ERROR_UNKNOWN_CONN_ID, &peer, sizeof(peer));
                return;
            }
            bt_complete(s, op, 0, &peer, sizeof(peer));
            uint8_t reason = HCI_ERROR_UNKNOWN_CONN_ID;
            if (link->state == BT_OUTGOING)
                bt_radio_send(s->radio, peer, link->id, BT_DISCONNECT, &reason, 1);
            bt_link_complete(link, HCI_ERROR_UNKNOWN_CONN_ID);
            return;
        }
        case HCI_OP_ACCEPT_CONN_REQ:
        case HCI_OP_REJECT_CONN_REQ:
            if (len != sizeof(*param) || (op == HCI_OP_ACCEPT_CONN_REQ ? param->value > 1 : !param->value)) {
                bt_status(s, op, HCI_ERROR_INVALID_PARAMETERS);
                return;
            }
            if (link && link->sco == BT_SCO_INCOMING) {
                bt_status(s, op, 0);
                if (op == HCI_OP_ACCEPT_CONN_REQ) {
                    bt_link_send(link, BT_SCO_ACCEPT, NULL, 0);
                    bt_sco_complete(link, 0);
                } else {
                    bt_link_send(link, BT_SCO_REJECT, &param->value, 1);
                    bt_sco_complete(link, param->value);
                }
                return;
            }
            if (!link || link->state != BT_INCOMING) {
                bt_status(s, op, HCI_ERROR_UNKNOWN_CONN_ID);
                return;
            }
            bt_status(s, op, 0);
            if (op == HCI_OP_ACCEPT_CONN_REQ) {
                bt_link_accept(link, param->value);
            } else if (bt_link_send(link, BT_REJECT, &param->value, 1)) {
                bt_link_complete(link, param->value);
            }
            return;
        case HCI_OP_LINK_KEY_REPLY:
        case HCI_OP_LINK_KEY_NEG_REPLY:
        case HCI_OP_PIN_CODE_REPLY:
        case HCI_OP_PIN_CODE_NEG_REPLY: {
            enum bt_secret secret = BT_SECRET_KEY;
            const uint8_t *value = NULL;
            size_t size = 0;
            if (op == HCI_OP_PIN_CODE_REPLY) {
                const BTPinReply *reply = (const void *) p;
                if (len != sizeof(*reply) || !reply->length || reply->length > sizeof(reply->pin))
                    break;
                secret = BT_SECRET_PIN;
                value = reply->pin;
                size = reply->length;
            } else if (op == HCI_OP_LINK_KEY_REPLY) {
                const BTKeyReply *reply = (const void *) p;
                if (len != sizeof(*reply))
                    break;
                value = reply->key;
                size = sizeof(reply->key);
            } else {
                if (len != sizeof(peer))
                    break;
                if (op == HCI_OP_PIN_CODE_NEG_REPLY)
                    secret = BT_SECRET_PIN;
            }
            if (!link || link->auth_phase != BT_WAIT_HOST || link->secret != secret) {
                bt_complete(s, op, HCI_ERROR_UNKNOWN_CONN_ID, &peer, sizeof(peer));
                return;
            }
            bt_complete(s, op, 0, &peer, sizeof(peer));
            bt_auth_reply(link, value, size);
            return;
        }
        default:
            bt_complete(s, op, HCI_ERROR_UNKNOWN_COMMAND, NULL, 0);
            return;
    }
    bt_complete(s, op, HCI_ERROR_INVALID_PARAMETERS, NULL, 0);
}

static void bt_link_control(BTClassic *s, uint16_t op, const uint8_t *p, size_t len) {
    switch (op) {
        case HCI_OP_INQUIRY: {
            const BTInquiry *inquiry = (const void *) p;
            if (len != sizeof(*inquiry) || !inquiry->duration || inquiry->duration > 0x30) {
                bt_status(s, op, HCI_ERROR_INVALID_PARAMETERS);
                return;
            }
            if (s->inquiry) {
                bt_status(s, op, HCI_ERROR_DISALLOWED);
                return;
            }
            s->inquiry = bt_id();
            s->limit = inquiry->limit;
            s->count = 0;
            bt_status(s, op, 0);
            memcpy(s->lap, inquiry->lap, sizeof(s->lap));
            s->inquiry_end_ms = qemu_clock_get_ms(QEMU_CLOCK_VIRTUAL) + 1280 * inquiry->duration;
            bt_inquiry_tick(s);
            return;
        }
        case HCI_OP_INQUIRY_CANCEL:
            if (len) {
                bt_complete(s, op, HCI_ERROR_INVALID_PARAMETERS, NULL, 0);
                return;
            }
            bt_complete(s, op, s->inquiry ? 0 : HCI_ERROR_DISALLOWED, NULL, 0);
            s->inquiry = 0;
            timer_del(s->inquiry_timer);
            return;
        case HCI_OP_DISCONNECT:
        case HCI_OP_AUTH_REQUESTED:
        case HCI_OP_SET_CONN_ENCRYPT:
            bt_handle_command(s, op, p, len);
            return;
        case HCI_OP_ADD_SCO: {
            const BTAddSCO *add = (const void *) p;
            if (len != sizeof(*add)) {
                bt_status(s, op, HCI_ERROR_INVALID_PARAMETERS);
                return;
            }
            BTLink *link = bt_handle(s, le16_to_cpu(add->handle));
            if (!link) {
                bt_status(s, op, HCI_ERROR_UNKNOWN_CONN_ID);
                return;
            }
            if (link->sco != BT_SCO_NONE) {
                bt_status(s, op, HCI_ERROR_DISALLOWED);
                return;
            }
            bt_status(s, op, 0);
            link->sco = BT_SCO_OUTGOING;
            bt_link_send(link, BT_SCO_REQUEST, NULL, 0);
            return;
        }
        case HCI_OP_READ_REMOTE_VERSION:
        case HCI_OP_READ_REMOTE_FEATURES:
        case HCI_OP_READ_REMOTE_EXT_FEATURES:
        case HCI_OP_READ_CLOCK_OFFSET:
            bt_remote_info(s, op, p, len);
            return;
        default:
            bt_peer_command(s, op, p, len);
    }
}

static void bt_command(BTClassic *s, uint16_t op, const uint8_t *p, size_t len) {
    switch (op >> 10) {
        case BT_LINK_CONTROL:
            bt_link_control(s, op, p, len);
            return;
        case BT_LINK_POLICY:
            bt_link_policy(s, op, p, len);
            return;
        case BT_BASEBAND:
            bt_baseband(s, op, p, len);
            return;
        case BT_INFORMATION:
            bt_information(s, op, p, len);
            return;
        case BT_STATUS:
            bt_status_parameter(s, op, p, len);
            return;
        default:
            bt_complete(s, op, HCI_ERROR_UNKNOWN_COMMAND, NULL, 0);
    }
}

bool bt_classic_can_send_acl(BTClassic *s, const uint8_t *packet, size_t size) {
    const BTACL *acl = (const void *) packet;
    if (size >= offsetof(BTACL, data) && le16_to_cpu(acl->length) > BT_ACL_MTU)
        return false;
    if (size <= offsetof(BTACL, handle))
        return false;
    uint16_t handle = packet[offsetof(BTACL, handle)];
    if (size >= offsetof(BTACL, length))
        handle = le16_to_cpu(acl->handle) & HCI_ACL_HANDLE_MASK;
    return bt_handle(s, handle) != NULL;
}

enum hci_send_result bt_classic_send(BTClassic *s, const uint8_t *packet, size_t size) {
    if (!size)
        return HCI_SEND_FAILED;
    if (packet[0] == HCI_COMMAND_PKT) {
        const HCICommand *cmd = (const void *) packet;
        if (size < offsetof(HCICommand, data) || size != offsetof(HCICommand, data) + cmd->length)
            return HCI_SEND_FAILED;
        bt_command(s, le16_to_cpu(cmd->opcode), cmd->data, cmd->length);
        return HCI_SEND_OK;
    }
    if (packet[0] == HCI_SCODATA_PKT) {
        const BTSCO *sco = (const void *) packet;
        if (size < offsetof(BTSCO, data) || size != offsetof(BTSCO, data) + sco->length || sco->length > BT_SCO_MTU)
            return HCI_SEND_FAILED;
        BTLink *link = bt_sco_find(s, le16_to_cpu(sco->handle) & HCI_ACL_HANDLE_MASK);
        if (!link)
            return HCI_SEND_FAILED;
        return bt_link_send(link, BT_SCO_DATA, sco->data, sco->length) ? HCI_SEND_OK : HCI_SEND_FAILED;
    }
    if (packet[0] != HCI_ACLDATA_PKT || size < offsetof(BTACL, data) || size > sizeof(BTACL))
        return HCI_SEND_FAILED;
    const BTACL *acl = (const void *) packet;
    uint16_t length = le16_to_cpu(acl->length);
    if (size != offsetof(BTACL, data) + length)
        return HCI_SEND_FAILED;
    uint16_t flags = le16_to_cpu(acl->handle);
    BTLink *link = bt_handle(s, flags & HCI_ACL_HANDLE_MASK);
    if (!link)
        return HCI_SEND_FAILED;
    size_t pending = 0;
    for (size_t i = 0; i < ARRAY_SIZE(s->links); i++)
        pending += s->links[i].pending;
    if (pending >= BT_ACL_BUFFERS)
        return HCI_SEND_RETRY;
    uint8_t data[BT_ACL_MTU + 1] = { (flags & HCI_ACL_BOUNDARY_MASK) >> 12 };
    memcpy(data + 1, acl->data, length);
    link->pending++;
    return bt_link_send(link, BT_ACL, data, length + 1) ? HCI_SEND_OK : HCI_SEND_FAILED;
}

BTClassic *bt_classic_new(
    const char *host,
    uint16_t port,
    bool random_address,
    BTOutput *receive,
    BTFlushACL *flush_acl,
    void *opaque,
    Error **errp
) {
    BTClassic *s = g_new0(BTClassic, 1);
    s->random_address = random_address;
    s->address = bt_random_address();
    s->requested = s->address;
    s->radio = bt_radio_new(host, port, &s->address, bt_receive, s, errp);
    if (!s->radio) {
        g_free(s);
        return NULL;
    }
    s->receive = receive;
    s->flush_acl = flush_acl;
    s->opaque = opaque;
    s->probe_timer = timer_new_us(QEMU_CLOCK_VIRTUAL, bt_address_timeout, s);
    s->inquiry_timer = timer_new_ms(QEMU_CLOCK_VIRTUAL, bt_inquiry_tick, s);
    s->name_timer = timer_new_us(QEMU_CLOCK_VIRTUAL, bt_name_timer, s);
    for (size_t i = 0; i < ARRAY_SIZE(s->links); i++) {
        BTLink *link = &s->links[i];
        link->timer = timer_new_us(QEMU_CLOCK_VIRTUAL, bt_link_timer, link);
        link->auth_timer = timer_new_ms(QEMU_CLOCK_VIRTUAL, bt_auth_timeout, link);
    }
    bt_reset(s);
    return s;
}

void bt_classic_free(BTClassic *s) {
    bt_reset(s);
    bt_radio_free(s->radio);
    for (size_t i = 0; i < ARRAY_SIZE(s->links); i++) {
        timer_free(s->links[i].timer);
        timer_free(s->links[i].auth_timer);
    }
    timer_free(s->name_timer);
    timer_free(s->probe_timer);
    timer_free(s->inquiry_timer);
    g_free(s);
}

bool bt_classic_set_address(BTClassic *s, uint16_t opcode, const uint8_t address[6]) {
    if (s->probe_id)
        return false;
    if (s->random_address || !memcmp(&s->requested, address, sizeof(s->requested)) ||
        !memcmp(&s->address, address, sizeof(s->address))) {
        bt_complete(s, opcode, 0, NULL, 0);
        return true;
    }
    for (size_t i = 0; i < ARRAY_SIZE(s->links); i++) {
        if (s->links[i].state)
            return false;
    }
    memcpy(&s->pending_address, address, sizeof(s->pending_address));
    s->address_opcode = opcode;
    s->attempts = 0;
    bt_address_try(s, s->pending_address);
    return true;
}

char *bt_classic_format_address(const BTClassic *s) {
    const uint8_t *addr = s->address.bytes;
    return g_strdup_printf("%02X:%02X:%02X:%02X:%02X:%02X", addr[5], addr[4], addr[3], addr[2], addr[1], addr[0]);
}
