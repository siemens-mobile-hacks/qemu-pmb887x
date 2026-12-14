/* SPDX-License-Identifier: GPL-2.0-or-later */
#pragma once

#include "qemu/typedefs.h"
#include "hw/bluetooth/bt-hci.h"

#define BT_QUEUE_DEPTH 64

typedef struct BTQueuedPacket {
    uint32_t link_id;
    size_t size;
    uint8_t bytes[];
} BTQueuedPacket;

typedef struct BTClassic BTClassic;
typedef struct BTAddress {
    uint8_t bytes[6];
} BTAddress;

typedef void BTOutput(void *opaque, const uint8_t *packet, size_t size, uint32_t link_id);

typedef void BTFlushACL(void *opaque, uint16_t handle);

BTClassic *bt_classic_new(
    const char *host,
    uint16_t port,
    bool random_address,
    BTOutput *receive,
    BTFlushACL *flush_acl,
    void *opaque,
    Error **errp
);
void bt_queue_packet(GQueue *queue, const uint8_t *packet, size_t size, uint32_t link_id);
void bt_classic_acl_delivered(BTClassic *s, const uint8_t *packet, uint32_t link_id);
void bt_classic_free(BTClassic *s);
bool bt_classic_can_send_acl(BTClassic *s, const uint8_t *packet, size_t size);
enum hci_send_result bt_classic_send(BTClassic *s, const uint8_t *packet, size_t size);
bool bt_classic_set_address(BTClassic *s, uint16_t opcode, const uint8_t address[6]);
char *bt_classic_format_address(const BTClassic *s);
