/* SPDX-License-Identifier: GPL-2.0-or-later */
#include "qemu/osdep.h"
#include "qemu/bswap.h"
#include "qemu/module.h"
#include "qemu/error-report.h"
#include "chardev/char-socket.h"
#include "hw/bluetooth/bt-hci.h"
#include "hw/bluetooth/hci-transport.h"

#define HCI_OUTGOING_SIZE 16384
#define ROOTCANAL_OPCODE 0xFC01
#define ROOTCANAL_WRITE_BD_ADDR 0x03

static gboolean hci_transport_writable(void *_opaque, GIOCondition condition, void *data);

static bool hci_transport_flush(HCITransport *s) {
    while (!s->watch && !fifo8_is_empty(&s->outgoing)) {
        uint32_t size;
        const uint8_t *bytes = fifo8_peek_bufptr(&s->outgoing, fifo8_num_used(&s->outgoing), &size);
        int n = qemu_chr_fe_write(&s->chr, bytes, size);
        if (!qemu_chr_fe_backend_open(&s->chr))
            return false;
        if (n < 0 && errno != EAGAIN && errno != EWOULDBLOCK) {
            error_report("HCI write failed: %s", strerror(errno));
            fifo8_reset(&s->outgoing);
            return false;
        }
        if (n <= 0) {
            s->watch = qemu_chr_fe_add_watch(&s->chr, G_IO_OUT | G_IO_HUP, hci_transport_writable, s);
            if (!s->watch) {
                error_report("HCI transport unavailable");
                fifo8_reset(&s->outgoing);
                return false;
            }
            return true;
        }
        fifo8_drop(&s->outgoing, n);
    }
    return true;
}

static gboolean hci_transport_writable(void *_opaque, GIOCondition condition, void *data) {
    HCITransport *s = data;
    s->watch = 0;
    if (condition & G_IO_HUP) {
        fifo8_reset(&s->outgoing);
    } else {
        hci_transport_flush(s);
    }
    return G_SOURCE_REMOVE;
}

enum hci_send_result hci_transport_send(HCITransport *s, const uint8_t *packet, size_t size) {
    if (!qemu_chr_fe_backend_open(&s->chr))
        return HCI_SEND_FAILED;
    if (s->controller)
        return HCI_CHARDEV_GET_CLASS(s->controller)->send(s->controller, packet, size);
    if (size > fifo8_num_free(&s->outgoing))
        return HCI_SEND_RETRY;
    fifo8_push_all(&s->outgoing, packet, size);
    return hci_transport_flush(s) ? HCI_SEND_OK : HCI_SEND_FAILED;
}

bool hci_transport_can_send_acl(HCITransport *s, const uint8_t *acl, size_t size) {
    if (!s->controller)
        return true;
    HCIChardevClass *hc = HCI_CHARDEV_GET_CLASS(s->controller);
    return !hc->can_send_acl || hc->can_send_acl(s->controller, acl, size);
}

bool hci_transport_set_address(HCITransport *s, uint16_t opcode, const uint8_t address[6]) {
    if (s->controller) {
        HCIChardevClass *hc = HCI_CHARDEV_GET_CLASS(s->controller);
        if (!hc->set_address)
            return true;
        if (!hc->set_address(s->controller, opcode, address))
            return false;
        s->address_opcode = opcode;
        return true;
    }
    if (!s->address_extension)
        return true;
    if (s->address_opcode)
        return false;
    HCICommand command = {
        .type = HCI_COMMAND_PKT,
        .opcode = cpu_to_le16(ROOTCANAL_OPCODE),
        .length = 7,
        .data = { ROOTCANAL_WRITE_BD_ADDR },
    };
    memcpy(command.data + 1, address, command.length - 1);
    if (hci_transport_send(s, (const uint8_t *) &command, offsetof(HCICommand, data) + command.length) != HCI_SEND_OK)
        return false;
    s->address_opcode = opcode;
    return true;
}

static int hci_transport_capacity(void *opaque) {
    HCITransport *s = opaque;
    return MIN(s->capacity(s->opaque), sizeof(s->remote) - s->remote_used);
}

int hci_packet_size(const uint8_t *packet, size_t available) {
    if (!available)
        return 0;
    switch (packet[0]) {
        case HCI_EVENT_PKT:
            return available < 3 ? 0 : 3 + packet[2];
        case HCI_ACLDATA_PKT:
            return available < 5 ? 0 : 5 + lduw_le_p(packet + 3);
        case HCI_SCODATA_PKT:
            return available < 4 ? 0 : 4 + packet[3];
    }
    return -1;
}

static void hci_transport_receive(void *opaque, const uint8_t *buf, int size) {
    HCITransport *s = opaque;
    for (int i = 0; i < size; i++) {
        if (s->discard) {
            s->discard--;
            continue;
        }
        uint8_t *packet = s->remote;
        packet[s->remote_used++] = buf[i];
        int length = hci_packet_size(packet, s->remote_used);
        if (!length)
            continue;
        if (length < 0) {
            error_report("Unexpected controller packet %02x", packet[0]);
            s->remote_used = 0;
            continue;
        }
        if (length > sizeof(s->remote)) {
            s->discard = length - s->remote_used;
            s->remote_used = 0;
            error_report("Oversized controller packet");
            continue;
        }
        if (s->remote_used == length) {
            s->remote_used = 0;
            if (s->address_opcode && length >= sizeof(HCIComplete) && packet[0] == HCI_EVENT_PKT) {
                HCIComplete *event = (HCIComplete *) packet;
                if (event->event == HCI_EV_CMD_COMPLETE && le16_to_cpu(event->opcode) == ROOTCANAL_OPCODE) {
                    event->opcode = cpu_to_le16(s->address_opcode);
                    s->address_opcode = 0;
                    event->length = sizeof(*event) - offsetof(HCIComplete, credits);
                    length = sizeof(*event);
                }
            }
            s->receive(s->opaque, packet, length);
        }
    }

    if (s->remote_used)
        qemu_chr_socket_quickack(qemu_chr_fe_get_driver(&s->chr));
}

static void hci_transport_reset_stream(HCITransport *s) {
    if (s->watch)
        g_source_remove(s->watch);
    s->watch = 0;
    fifo8_reset(&s->outgoing);
    s->remote_used = 0;
    s->discard = 0;
    s->address_opcode = 0;
}

static void hci_transport_event(void *opaque, QEMUChrEvent event) {
    HCITransport *s = opaque;
    if (event == CHR_EVENT_CLOSED && !s->controller)
        hci_transport_reset_stream(s);
}

void hci_transport_init(HCITransport *s, void *opaque, HCIReceive *receive, IOCanReadHandler *capacity) {
    Chardev *driver = qemu_chr_fe_get_driver(&s->chr);
    s->controller = (HCIChardev *) object_dynamic_cast(OBJECT(driver), TYPE_HCI_CHARDEV);
    if (s->controller) {
        s->controller->transport = s;
    } else {
        fifo8_create(&s->outgoing, HCI_OUTGOING_SIZE);
    }
    s->opaque = opaque;
    s->receive = receive;
    s->capacity = capacity;
    qemu_chr_fe_set_handlers(&s->chr, hci_transport_capacity, hci_transport_receive, hci_transport_event,
        NULL, s, NULL, true);
}

void hci_transport_cleanup(HCITransport *s) {
    if (!s->receive)
        return;
    qemu_chr_fe_set_handlers(&s->chr, NULL, NULL, NULL, NULL, NULL, NULL, true);
    if (s->controller) {
        s->controller->transport = NULL;
        s->controller = NULL;
    } else {
        hci_transport_reset_stream(s);
        fifo8_destroy(&s->outgoing);
    }
    s->receive = NULL;
    s->capacity = NULL;
    s->opaque = NULL;
}

static const TypeInfo hci_chardev_types[] = {
    {
        .name = TYPE_HCI_CHARDEV,
        .parent = TYPE_CHARDEV,
        .instance_size = sizeof(HCIChardev),
        .class_size = sizeof(HCIChardevClass),
        .abstract = true,
    },
};

DEFINE_TYPES(hci_chardev_types)
