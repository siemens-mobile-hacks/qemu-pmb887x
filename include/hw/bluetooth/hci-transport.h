/* SPDX-License-Identifier: GPL-2.0-or-later */
#pragma once

#include "chardev/char.h"
#include "chardev/char-fe.h"
#include "qemu/fifo8.h"

#define HCI_MAX_FRAME_SIZE 1030

typedef struct HCICommand {
    uint8_t type;
    uint16_t opcode;
    uint8_t length;
    uint8_t data[255];
} QEMU_PACKED HCICommand;

typedef struct HCIComplete {
    uint8_t type;
    uint8_t event;
    uint8_t length;
    uint8_t credits;
    uint16_t opcode;
    uint8_t status;
} QEMU_PACKED HCIComplete;

_Static_assert(offsetof(HCICommand, data) == 4, "H4 command header size");
_Static_assert(sizeof(HCIComplete) == 7, "H4 command complete header and status size");

typedef struct HCITransport HCITransport;
typedef void HCIReceive(void *opaque, const uint8_t *packet, size_t size);

#define TYPE_HCI_CHARDEV "chardev-hci"
OBJECT_DECLARE_TYPE(HCIChardev, HCIChardevClass, HCI_CHARDEV)

struct HCIChardev {
    Chardev parent_obj;
    HCITransport *transport;
};

struct HCIChardevClass {
    ChardevClass parent_class;
    bool (*send)(HCIChardev *controller, const uint8_t *packet, size_t size);
    bool (*set_address)(HCIChardev *controller, const uint8_t address[6]);
};

struct HCITransport {
    CharFrontend chr;
    Fifo8 outgoing;
    guint watch;
    HCIChardev *controller;
    bool address_extension;
    uint16_t address_opcode;
    uint8_t remote[HCI_MAX_FRAME_SIZE];
    size_t remote_used;
    size_t discard;
    void *opaque;
    HCIReceive *receive;
    IOCanReadHandler *capacity;
};

/** Return the H4 frame size, zero for an incomplete header or -1 for an unknown type. */
int hci_packet_size(const uint8_t *packet, size_t available);
void hci_transport_init(HCITransport *s, void *opaque, HCIReceive *receive, IOCanReadHandler *capacity);
void hci_transport_cleanup(HCITransport *s);
bool hci_transport_send(HCITransport *s, const uint8_t *packet, size_t size);
bool hci_transport_set_address(HCITransport *s, uint16_t opcode, const uint8_t address[6]);
