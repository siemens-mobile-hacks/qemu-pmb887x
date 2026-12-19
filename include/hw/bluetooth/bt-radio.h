/* SPDX-License-Identifier: GPL-2.0-or-later */
#pragma once

#include "hw/bluetooth/bt-classic.h"

#define BT_CONNECT_TIMEOUT_US 5000000

typedef struct BTRadio BTRadio;

enum bt_message {
    BT_INQUIRY = 1,
    BT_RESULT,
    BT_NAME,
    BT_NAME_RESULT,
    BT_LOCATE,
    BT_FOUND,
    BT_PAGE,
    BT_ACCEPT,
    BT_REJECT,
    BT_DISCONNECT,
    BT_ACL,
    BT_ACK,
    BT_PIN,
    BT_KEY,
    BT_AUTH_RESULT,
    BT_ENCRYPT,
    BT_ROLE,
    BT_PING,
    BT_PONG,
    BT_PAGE_COLLISION,
    BT_SCO_REQUEST,
    BT_SCO_ACCEPT,
    BT_SCO_REJECT,
    BT_SCO_DISCONNECT,
    BT_SCO_DATA,
    BT_LOST,
    BT_ADDRESS_PROBE,
    BT_ADDRESS_BUSY,
};

typedef struct BTPage {
    uint8_t device_class[3];
    uint8_t auth;
} BTPage;

typedef struct BTMessage {
    BTAddress peer;
    uint32_t id;
    enum bt_message type;
    const uint8_t *data;
    size_t len;
    const struct sockaddr_in *endpoint;
} BTMessage;

typedef void BTReceive(void *opaque, const BTMessage *message);

BTRadio *bt_radio_new(const char *host, uint16_t port, BTAddress *address, BTReceive *receive, void *opaque, Error **errp);
void bt_radio_free(BTRadio *r);
void bt_radio_query(BTRadio *r, BTAddress peer, uint32_t id, enum bt_message type, const void *data, size_t len);
bool bt_radio_page(BTRadio *r, const BTMessage *found, const BTPage *page);
bool bt_radio_send(BTRadio *r, BTAddress peer, uint32_t id, enum bt_message type, const void *data, size_t len);
void bt_radio_close(BTRadio *r, BTAddress peer, uint32_t id);
