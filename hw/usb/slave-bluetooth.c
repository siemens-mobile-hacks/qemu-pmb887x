/* SPDX-License-Identifier: GPL-2.0-or-later */
#include "qemu/osdep.h"
#include "chardev/char.h"
#include "qemu/bswap.h"
#include "qapi/error.h"
#include "qom/object_interfaces.h"
#include "hw/bluetooth/bt-hci.h"
#include "hw/bluetooth/hci-transport.h"
#include "hw/usb/slave-host.h"

#define TYPE_USB_SLAVE_BLUETOOTH "usb-slave-bluetooth"
OBJECT_DECLARE_SIMPLE_TYPE(USBBluetooth, USB_SLAVE_BLUETOOTH)

#define BT_USB_MPS 64
#define BT_USB_QUEUE_DEPTH 32
#define BT_USB_COMMAND_HEADER (offsetof(HCICommand, data) - 1)

enum bt_usb_endpoint {
    BT_USB_EVENTS = 1,
    BT_USB_ACL = 2,
};

typedef struct BTUSBInput {
    GQueue packets;
    size_t position;
} BTUSBInput;

struct USBBluetooth {
    Object parent_obj;
    USBSlaveHost *host;
    HCITransport hci;
    bool bound;
    USBSlaveSetup setup;
    uint8_t control[sizeof(HCICommand)];
    size_t position;
    size_t length;
    uint8_t configuration;
    uint8_t acl[HCI_MAX_FRAME_SIZE];
    size_t acl_used;
    bool acl_pending;
    BTUSBInput events;
    BTUSBInput data;
};

static const uint8_t device_descriptor[] = {
    18, USB_DT_DEVICE, 0x00, 0x02, 0xE0, 1, 1, BT_USB_MPS,
    0x36, 0x1B, 0x00, 0x00, 0x00, 0x01, 0, 0, 0, 1,
};

static const uint8_t config_descriptor[] = {
    9, USB_DT_CONFIG, 39, 0, 1, 1, 0, 0x80, 50,
    9, USB_DT_INTERFACE, 0, 0, 3, 0xE0, 1, 1, 0,
    7, USB_DT_ENDPOINT, USB_DIR_IN | BT_USB_EVENTS, USB_ENDPOINT_XFER_INT, BT_USB_MPS, 0, 1,
    7, USB_DT_ENDPOINT, USB_DIR_IN | BT_USB_ACL, USB_ENDPOINT_XFER_BULK, BT_USB_MPS, 0, 0,
    7, USB_DT_ENDPOINT, BT_USB_ACL, USB_ENDPOINT_XFER_BULK, BT_USB_MPS, 0, 0,
};

static int bt_usb_capacity(void *opaque) {
    USBBluetooth *s = opaque;
    uint32_t used = MAX(s->events.packets.length, s->data.packets.length);
    return used < BT_USB_QUEUE_DEPTH ? BT_USB_QUEUE_DEPTH - used : 0;
}

static bool bt_usb_can_receive(void *opaque, uint8_t type) {
    USBBluetooth *s = opaque;
    BTUSBInput *input = type == HCI_EVENT_PKT ? &s->events : &s->data;
    return input->packets.length < BT_USB_QUEUE_DEPTH;
}

static void bt_usb_clear_acl_out(USBBluetooth *s) {
    s->acl_used = 0;
    s->acl_pending = false;
}

static void bt_usb_flush_acl(void *opaque, uint16_t handle) {
    USBBluetooth *s = opaque;
    if (s->acl_used && !hci_transport_can_send_acl(&s->hci, s->acl, 1 + s->acl_used))
        bt_usb_clear_acl_out(s);

    BTUSBInput *input = &s->data;
    GList *item = input->packets.head;
    while (item) {
        GList *next = item->next;
        GBytes *frame = item->data;
        const uint8_t *bytes = g_bytes_get_data(frame, NULL);
        if (g_bytes_get_size(frame) && (lduw_le_p(bytes) & HCI_ACL_HANDLE_MASK) == handle) {
            if (item == input->packets.head && input->position) {
                input->position = 0;
                item->data = g_bytes_new(NULL, 0);
            } else {
                g_queue_delete_link(&input->packets, item);
            }
            g_bytes_unref(frame);
        }
        item = next;
    }
}

static void bt_usb_receive(void *opaque, const uint8_t *packet, size_t length) {
    USBBluetooth *s = opaque;
    if (packet[0] == HCI_SCODATA_PKT)
        return;
    if (packet[0] == HCI_EVENT_PKT && length == sizeof(HCIComplete)) {
        const HCIComplete *event = (const void *) packet;
        if (event->event == HCI_EV_CMD_COMPLETE && le16_to_cpu(event->opcode) == HCI_OP_RESET && !event->status)
            bt_usb_clear_acl_out(s);
    }
    BTUSBInput *input = packet[0] == HCI_EVENT_PKT ? &s->events : &s->data;
    g_queue_push_tail(&input->packets, g_bytes_new(packet + 1, length - 1));
}

static int bt_usb_setup(USBBluetooth *s, USBSlavePacket *packet) {
    USBSlaveSetup *setup = &s->setup;
    memcpy(setup, packet->data, sizeof(*setup));
    s->position = 0;
    s->length = le16_to_cpu(setup->length);
    uint16_t value = le16_to_cpu(setup->value);
    if (setup->type == USB_TYPE_CLASS && !setup->request && !value && !setup->index) {
        if (s->length < BT_USB_COMMAND_HEADER || s->length > sizeof(s->control) - 1)
            return USB_RET_STALL;
        s->control[0] = HCI_COMMAND_PKT;
        return USB_RET_SUCCESS;
    }
    switch ((setup->type << 8) | setup->request) {
        case DeviceRequest | USB_REQ_GET_DESCRIPTOR:
            if (value == (USB_DT_DEVICE << 8)) {
                s->length = MIN(s->length, sizeof(device_descriptor));
                memcpy(s->control, device_descriptor, s->length);
            } else if (value == (USB_DT_CONFIG << 8)) {
                s->length = MIN(s->length, sizeof(config_descriptor));
                memcpy(s->control, config_descriptor, s->length);
            } else {
                return USB_RET_STALL;
            }
            break;
        case DeviceRequest | USB_REQ_GET_CONFIGURATION:
            s->control[0] = s->configuration;
            s->length = MIN(s->length, 1);
            break;
        case DeviceRequest | USB_REQ_GET_STATUS:
        case InterfaceRequest | USB_REQ_GET_STATUS:
        case EndpointRequest | USB_REQ_GET_STATUS:
            s->length = MIN(s->length, 2);
            memset(s->control, 0, s->length);
            break;
        case DeviceOutRequest | USB_REQ_SET_CONFIGURATION:
            if (value > 1 || s->length)
                return USB_RET_STALL;
            break;
        case DeviceOutRequest | USB_REQ_SET_ADDRESS:
        case EndpointOutRequest | USB_REQ_CLEAR_FEATURE:
            if (s->length)
                return USB_RET_STALL;
            break;
        default:
            return USB_RET_STALL;
    }
    return USB_RET_SUCCESS;
}

static int bt_usb_control(USBBluetooth *s, USBSlavePacket *packet) {
    if (packet->pid == USB_TOKEN_SETUP)
        return bt_usb_setup(s, packet);
    if (packet->pid == USB_TOKEN_OUT) {
        if (s->setup.type & USB_DIR_IN)
            return packet->length ? USB_RET_STALL : USB_RET_SUCCESS;
        if (s->setup.type != USB_TYPE_CLASS || packet->length > s->length - s->position)
            return USB_RET_STALL;
        if (packet->length)
            memcpy(s->control + 1 + s->position, packet->data, packet->length);
        s->position += packet->length;
        return USB_RET_SUCCESS;
    }
    if (s->setup.type & USB_DIR_IN) {
        packet->length = MIN(packet->length, s->length - s->position);
        if (packet->length)
            memcpy(packet->data, s->control + s->position, packet->length);
        s->position += packet->length;
    } else if (s->setup.type == USB_TYPE_CLASS) {
        if (s->position != s->length || s->length != BT_USB_COMMAND_HEADER + s->control[offsetof(HCICommand, length)])
            return USB_RET_STALL;
        enum hci_send_result result = hci_transport_send(&s->hci, s->control, 1 + s->length);
        if (result != HCI_SEND_OK)
            return result == HCI_SEND_RETRY ? USB_RET_NAK : USB_RET_STALL;
    } else if (s->setup.request == USB_REQ_SET_CONFIGURATION) {
        s->configuration = le16_to_cpu(s->setup.value);
    }
    return USB_RET_SUCCESS;
}

static int bt_usb_acl_out(USBBluetooth *s, USBSlavePacket *packet) {
    if (!packet->length)
        return USB_RET_SUCCESS;
    if (!packet->transfer_start && !s->acl_used)
        return USB_RET_STALL;

    if (!s->acl_pending) {
        if (packet->length > sizeof(s->acl) - 1 - s->acl_used) {
            s->acl_used = 0;
            return USB_RET_STALL;
        }
        s->acl[0] = HCI_ACLDATA_PKT;
        memcpy(s->acl + 1 + s->acl_used, packet->data, packet->length);
        s->acl_used += packet->length;
        size_t expected = hci_packet_size(s->acl, 1 + s->acl_used);
        if (expected > sizeof(s->acl) || (expected && expected < 1 + s->acl_used)) {
            s->acl_used = 0;
            return USB_RET_STALL;
        }
        if (!expected || expected > 1 + s->acl_used) {
            if (hci_transport_can_send_acl(&s->hci, s->acl, 1 + s->acl_used))
                return USB_RET_SUCCESS;
            s->acl_used = 0;
            return USB_RET_STALL;
        }
    }
    enum hci_send_result result = hci_transport_send(&s->hci, s->acl, 1 + s->acl_used);
    s->acl_pending = result == HCI_SEND_RETRY;
    if (s->acl_pending)
        return USB_RET_NAK;
    s->acl_used = 0;
    return result == HCI_SEND_OK ? USB_RET_SUCCESS : USB_RET_STALL;
}

static int bt_usb_packet(void *opaque, USBSlavePacket *packet) {
    USBBluetooth *s = opaque;
    if (!packet->endpoint)
        return bt_usb_control(s, packet);
    if (!s->configuration || (packet->endpoint != BT_USB_ACL && packet->endpoint != BT_USB_EVENTS))
        return USB_RET_STALL;
    if (packet->pid == USB_TOKEN_IN) {
        BTUSBInput *input = packet->endpoint == BT_USB_EVENTS ? &s->events : &s->data;
        GBytes *frame = g_queue_peek_head(&input->packets);
        if (!frame)
            return USB_RET_NAK;
        size_t size;
        const uint8_t *bytes = g_bytes_get_data(frame, &size);
        packet->length = MIN(packet->length, size - input->position);
        if (packet->length)
            memcpy(packet->data, bytes + input->position, packet->length);
        input->position += packet->length;
        if (input->position == size && packet->length < BT_USB_MPS) {
            input->position = 0;
            g_bytes_unref(g_queue_pop_head(&input->packets));
            qemu_chr_fe_accept_input(&s->hci.chr);
        }
        return USB_RET_SUCCESS;
    }
    if (packet->endpoint != BT_USB_ACL || packet->pid != USB_TOKEN_OUT)
        return USB_RET_STALL;
    return bt_usb_acl_out(s, packet);
}

static void bt_usb_cancel(void *opaque, uint8_t endpoint) {
    if (endpoint == BT_USB_ACL)
        bt_usb_clear_acl_out(opaque);
}

static void bt_usb_reset(void *opaque) {
    USBBluetooth *s = opaque;
    s->configuration = 0;
    bt_usb_clear_acl_out(s);
    s->data.position = 0;
    s->events.position = 0;
    g_queue_clear_full(&s->data.packets, (GDestroyNotify) g_bytes_unref);
    g_queue_clear_full(&s->events.packets, (GDestroyNotify) g_bytes_unref);
    if (s->hci.receive)
        qemu_chr_fe_accept_input(&s->hci.chr);
}

static void bt_usb_sof(void *_opaque, uint16_t _frame) {
}

static const USBSlaveOps bt_usb_ops = {
    .reset = bt_usb_reset,
    .sof = bt_usb_sof,
    .packet = bt_usb_packet,
    .cancel = bt_usb_cancel,
};

static void bt_usb_set_host(Object *obj, const char *path, Error **errp) {
    USBBluetooth *s = USB_SLAVE_BLUETOOTH(obj);
    if (s->host) {
        error_setg(errp, "Bluetooth USB host already set");
        return;
    }
    Object *host = object_resolve_and_typecheck(path, "host", TYPE_USB_SLAVE_HOST, errp);
    if (host)
        s->host = USB_SLAVE_HOST(object_ref(host));
}

static void bt_usb_set_chardev(Object *obj, const char *id, Error **errp) {
    USBBluetooth *s = USB_SLAVE_BLUETOOTH(obj);
    Chardev *chr = qemu_chr_find(id);
    if (!chr || qemu_chr_fe_backend_connected(&s->hci.chr)) {
        error_setg(errp, "Invalid Bluetooth HCI chardev '%s'", id);
        return;
    }
    qemu_chr_fe_init(&s->hci.chr, chr, errp);
}

static void bt_usb_complete(UserCreatable *uc, Error **errp) {
    USBBluetooth *s = USB_SLAVE_BLUETOOTH(uc);
    if (!s->host || !qemu_chr_fe_backend_connected(&s->hci.chr)) {
        error_setg(errp, "Bluetooth USB requires a host and an HCI chardev");
        return;
    }
    if (!usb_slave_bind(s->host, &bt_usb_ops, s, errp))
        return;
    s->bound = true;
    hci_transport_init(&s->hci, s, bt_usb_receive, bt_usb_capacity);
    s->hci.can_receive = bt_usb_can_receive;
    s->hci.flush_acl = bt_usb_flush_acl;
    usb_slave_set_attached(s->host, true);
}

static void bt_usb_finalize(Object *obj) {
    USBBluetooth *s = USB_SLAVE_BLUETOOTH(obj);
    if (s->bound)
        usb_slave_unbind(s->host);
    hci_transport_cleanup(&s->hci);
    qemu_chr_fe_deinit(&s->hci.chr, false);
    bt_usb_reset(s);
    object_unref(s->host);
}

static void bt_usb_class_init(ObjectClass *klass, const void *_data) {
    USER_CREATABLE_CLASS(klass)->complete = bt_usb_complete;
    object_class_property_add_str(klass, "host", NULL, bt_usb_set_host);
    object_class_property_add_str(klass, "chardev", NULL, bt_usb_set_chardev);
}

static const TypeInfo bt_usb_type = {
    .name = TYPE_USB_SLAVE_BLUETOOTH,
    .parent = TYPE_OBJECT,
    .instance_size = sizeof(USBBluetooth),
    .instance_finalize = bt_usb_finalize,
    .class_init = bt_usb_class_init,
    .interfaces = (const InterfaceInfo[]) {
        { TYPE_USER_CREATABLE },
        { }
    },
};

static void bt_usb_register_types(void) {
    type_register_static(&bt_usb_type);
}

type_init(bt_usb_register_types)
