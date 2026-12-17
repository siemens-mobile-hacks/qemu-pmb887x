/* SPDX-License-Identifier: GPL-2.0-or-later */
#include "qemu/osdep.h"
#include "qapi/error.h"
#include "qemu/option.h"
#include "qemu/cutils.h"
#include "qemu/bswap.h"
#include "qemu/error-report.h"
#include "qemu/main-loop.h"
#include "qemu/module.h"
#include "chardev/char.h"
#include "hw/bluetooth/hci-transport.h"
#include "hw/bluetooth/bt-hci.h"
#include "hw/bluetooth/bt-classic.h"

#define TYPE_HCI_VIRTUAL_CHARDEV "chardev-hci-virtual"
OBJECT_DECLARE_SIMPLE_TYPE(HCIVirtualChardev, HCI_VIRTUAL_CHARDEV)

struct HCIVirtualChardev {
    HCIChardev parent_obj;
    BTClassic *controller;
    GQueue incoming;
    QEMUBH *deliver;
    bool overflow;
};

static void hci_virtual_deliver(void *opaque) {
    HCIVirtualChardev *s = opaque;
    HCITransport *transport = s->parent_obj.transport;
    if (!transport)
        return;
    while (s->incoming.head) {
        GList *item = s->incoming.head;
        if (transport->can_receive) {
            while (item) {
                BTQueuedPacket *packet = item->data;
                if (transport->can_receive(transport->opaque, packet->bytes[0]))
                    break;
                item = item->next;
            }
            if (!item)
                return;
        } else if (transport->capacity(transport->opaque) <= 0) {
            return;
        }
        g_autofree BTQueuedPacket *frame = item->data;
        g_queue_delete_link(&s->incoming, item);
        const HCIComplete *event = (const void *) frame->bytes;
        if (transport->address_opcode && frame->size >= sizeof(*event) && event->type == HCI_EVENT_PKT &&
            event->event == HCI_EV_CMD_COMPLETE) {
            uint16_t opcode = le16_to_cpu(event->opcode);
            if (opcode == transport->address_opcode || opcode == HCI_OP_RESET)
                transport->address_opcode = 0;
        }
        transport->receive(transport->opaque, frame->bytes, frame->size);
        if (frame->link_id)
            bt_classic_acl_delivered(s->controller, frame->bytes, frame->link_id);
    }
    if (s->overflow && transport->capacity(transport->opaque) > 0) {
        static const uint8_t error[] = { HCI_EVENT_PKT, HCI_EV_HARDWARE_ERROR, 1, 0 };
        s->overflow = false;
        transport->receive(transport->opaque, error, sizeof(error));
    }
}

static void hci_virtual_flush_acl(void *opaque, uint16_t handle) {
    HCIVirtualChardev *s = opaque;
    GList *item = s->incoming.head;
    while (item) {
        GList *next = item->next;
        BTQueuedPacket *frame = item->data;
        if (frame->link_id && (lduw_le_p(frame->bytes + 1) & HCI_ACL_HANDLE_MASK) == handle) {
            g_queue_delete_link(&s->incoming, item);
            g_free(frame);
        }
        item = next;
    }
    HCITransport *transport = s->parent_obj.transport;
    if (transport && transport->flush_acl)
        transport->flush_acl(transport->opaque, handle);
    if (s->incoming.head)
        qemu_bh_schedule(s->deliver);
}

static void hci_virtual_accept_input(Chardev *chr) {
    HCIVirtualChardev *s = HCI_VIRTUAL_CHARDEV(chr);
    if (s->incoming.head || s->overflow)
        qemu_bh_schedule(s->deliver);
}

static void hci_virtual_receive(void *opaque, const uint8_t *packet, size_t size, uint32_t link_id) {
    HCIVirtualChardev *s = opaque;
    if (s->overflow)
        return;
    if (s->incoming.length >= BT_QUEUE_DEPTH) {
        s->overflow = true;
        error_report("Bluetooth controller input queue full");
    } else {
        bt_queue_packet(&s->incoming, packet, size, link_id);
    }
    qemu_bh_schedule(s->deliver);
}

static enum hci_send_result hci_virtual_send(HCIChardev *controller, const uint8_t *packet, size_t size) {
    HCIVirtualChardev *s = HCI_VIRTUAL_CHARDEV(controller);
    return bt_classic_send(s->controller, packet, size);
}

static bool hci_virtual_can_send_acl(HCIChardev *controller, const uint8_t *packet, size_t size) {
    HCIVirtualChardev *s = HCI_VIRTUAL_CHARDEV(controller);
    return bt_classic_can_send_acl(s->controller, packet, size);
}

static bool hci_virtual_set_address(HCIChardev *controller, uint16_t opcode, const uint8_t address[6]) {
    HCIVirtualChardev *s = HCI_VIRTUAL_CHARDEV(controller);
    return bt_classic_set_address(s->controller, opcode, address);
}

static void hci_virtual_parse(QemuOpts *opts, ChardevBackend *backend, Error **errp) {
    const char *port = qemu_opt_get(opts, "port");
    unsigned int number = 0;
    if (port && (qemu_strtoui(port, NULL, 10, &number) || !number || number > UINT16_MAX)) {
        error_setg(errp, "Expected a Bluetooth discovery port from 1 to 65535");
        return;
    }
    ChardevHciVirtual *dev = g_new0(ChardevHciVirtual, 1);
    qemu_chr_parse_common(opts, qapi_ChardevHciVirtual_base(dev));
    dev->has_random_address = qemu_opt_get(opts, "random-address") != NULL;
    dev->random_address = qemu_opt_get_bool(opts, "random-address", false);
    dev->has_port = port != NULL;
    dev->port = number;
    dev->host = g_strdup(qemu_opt_get(opts, "host"));
    backend->type = CHARDEV_BACKEND_KIND_HCI_VIRTUAL;
    backend->u.hci_virtual.data = dev;
}

static bool hci_virtual_open(Chardev *chr, ChardevBackend *backend, Error **errp) {
    HCIVirtualChardev *s = HCI_VIRTUAL_CHARDEV(chr);
    ChardevHciVirtual *dev = backend->u.hci_virtual.data;
    s->controller = bt_classic_new(dev->host, dev->port, dev->random_address,
        hci_virtual_receive, hci_virtual_flush_acl, s, errp);
    if (!s->controller)
        return false;
    s->deliver = qemu_bh_new(hci_virtual_deliver, s);
    qemu_chr_be_event(chr, CHR_EVENT_OPENED);
    return true;
}

static void hci_virtual_finalize(Object *obj) {
    HCIVirtualChardev *s = HCI_VIRTUAL_CHARDEV(obj);
    if (!s->controller)
        return;
    bt_classic_free(s->controller);
    qemu_bh_delete(s->deliver);
    g_queue_clear_full(&s->incoming, g_free);
}

static void hci_virtual_class_init(ObjectClass *oc, const void *_data) {
    ChardevClass *cc = CHARDEV_CLASS(oc);
    cc->chr_parse = hci_virtual_parse;
    cc->chr_open = hci_virtual_open;
    HCIChardevClass *hc = HCI_CHARDEV_CLASS(oc);
    hc->send = hci_virtual_send;
    hc->can_send_acl = hci_virtual_can_send_acl;
    hc->set_address = hci_virtual_set_address;
    cc->chr_accept_input = hci_virtual_accept_input;
}

static const TypeInfo hci_virtual_types[] = {
    {
        .name = TYPE_HCI_VIRTUAL_CHARDEV,
        .parent = TYPE_HCI_CHARDEV,
        .instance_size = sizeof(HCIVirtualChardev),
        .instance_finalize = hci_virtual_finalize,
        .class_init = hci_virtual_class_init,
    },
};

DEFINE_TYPES(hci_virtual_types)
