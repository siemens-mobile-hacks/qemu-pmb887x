/* SPDX-License-Identifier: GPL-2.0-or-later */
#include "qemu/osdep.h"
#include "qapi/error.h"
#include "qemu/iov.h"
#include "qemu/error-report.h"
#include "qemu/main-loop.h"
#include "qemu/module.h"
#include "chardev/char.h"
#include "hw/bluetooth/hci-transport.h"
#include "hw/bluetooth/bt-hci.h"
#include "btdev.h"
#include "monitor/bt.h"
#include "vhci.h"

#define BTVIRT_BREDR_ID 0x42
#define BTVIRT_QUEUE_DEPTH 64
#define TYPE_BTVIRT_CHARDEV "chardev-btvirt"
#define TYPE_BTVIRT_VHCI_CHARDEV "chardev-btvirt-vhci"
OBJECT_DECLARE_SIMPLE_TYPE(BTVirtChardev, BTVIRT_CHARDEV)

struct BTVirtChardev {
    HCIChardev parent_obj;
    struct btdev *controller;
    struct vhci *host;
    GQueue incoming;
    GHashTable *requests;
    GHashTable *roles;
    QEMUBH *deliver;
    bool overflow;
};

static void btvirt_deliver(void *opaque) {
    BTVirtChardev *s = opaque;
    HCITransport *transport = s->parent_obj.transport;
    if (!transport)
        return;
    while (s->incoming.head && transport->capacity(transport->opaque) > 0) {
        g_autoptr(GBytes) frame = g_queue_pop_head(&s->incoming);
        size_t size;
        const uint8_t *bytes = g_bytes_get_data(frame, &size);
        transport->receive(transport->opaque, bytes, size);
    }
    if (s->overflow && transport->capacity(transport->opaque) > 0) {
        static const uint8_t error[] = { HCI_EVENT_PKT, HCI_EV_HARDWARE_ERROR, 1, 0 };
        s->overflow = false;
        transport->receive(transport->opaque, error, sizeof(error));
    }
}

static void btvirt_accept_input(Chardev *chr) {
    BTVirtChardev *s = BTVIRT_CHARDEV(chr);
    if (s->incoming.head || s->overflow)
        qemu_bh_schedule(s->deliver);
}

static void btvirt_link_event(BTVirtChardev *s, uint8_t event, const void *data, size_t size) {
    switch (event) {
        case BT_HCI_EVT_CONN_REQUEST: {
            const struct bt_hci_evt_conn_request *request = data;
            if (size == sizeof(*request) && request->link_type == ACL_LINK)
                g_hash_table_add(s->requests, g_bytes_new(request->bdaddr, sizeof(request->bdaddr)));
            break;
        }
        case BT_HCI_EVT_CONN_COMPLETE: {
            const struct bt_hci_evt_conn_complete *link = data;
            if (size != sizeof(*link) || link->link_type != ACL_LINK)
                return;
            g_autoptr(GBytes) peer = g_bytes_new_static(link->bdaddr, sizeof(link->bdaddr));
            bool incoming = g_hash_table_remove(s->requests, peer);
            if (!link->status) {
                uint32_t role = incoming ? HCI_ROLE_SLAVE : HCI_ROLE_MASTER;
                g_hash_table_insert(s->roles, GUINT_TO_POINTER(link->handle), GUINT_TO_POINTER(role));
            }
            break;
        }
        case BT_HCI_EVT_DISCONNECT_COMPLETE: {
            const struct bt_hci_evt_disconnect_complete *end = data;
            if (size == sizeof(*end) && !end->status)
                g_hash_table_remove(s->roles, GUINT_TO_POINTER(end->handle));
            break;
        }
    }
}

static void btvirt_command(uint16_t opcode, const void *data, uint8_t size, btdev_callback callback, void *opaque) {
    BTVirtChardev *s = opaque;
    switch (opcode) {
        case BT_HCI_CMD_RESET:
            g_hash_table_remove_all(s->requests);
            g_hash_table_remove_all(s->roles);
            break;
        case BT_HCI_CMD_CREATE_CONN: {
            const struct bt_hci_cmd_create_conn *cmd = data;
            if (size == sizeof(*cmd)) {
                g_autoptr(GBytes) peer = g_bytes_new_static(cmd->bdaddr, sizeof(cmd->bdaddr));
                g_hash_table_remove(s->requests, peer);
            }
            break;
        }
        case BT_HCI_CMD_REJECT_CONN_REQUEST: {
            const struct bt_hci_cmd_reject_conn_request *cmd = data;
            if (size != sizeof(*cmd)) {
                btdev_command_status(callback, HCI_ERROR_INVALID_PARAMETERS);
                return;
            }
            g_autoptr(GBytes) peer = g_bytes_new_static(cmd->bdaddr, sizeof(cmd->bdaddr));
            if (!g_hash_table_contains(s->requests, peer))
                break;
            struct bt_hci_evt_conn_complete end = { .status = cmd->reason, .link_type = ACL_LINK };
            memcpy(end.bdaddr, cmd->bdaddr, sizeof(end.bdaddr));
            btdev_command_default(callback);
            if (g_hash_table_contains(s->requests, peer))
                btdev_send_event(s->controller, BT_HCI_EVT_CONN_COMPLETE, &end, sizeof(end));
            return;
        }
        case BT_HCI_CMD_READ_RSSI: {
            const struct bt_hci_cmd_read_rssi *cmd = data;
            struct bt_hci_rsp_read_rssi reply = { 0 };
            if (size != sizeof(*cmd)) {
                reply.status = HCI_ERROR_INVALID_PARAMETERS;
            } else {
                if (g_hash_table_contains(s->roles, GUINT_TO_POINTER(cmd->handle)))
                    break;
                reply.handle = cmd->handle;
                reply.status = HCI_ERROR_UNKNOWN_CONN_ID;
            }
            btdev_command_complete(callback, &reply, sizeof(reply));
            return;
        }
        case BT_HCI_CMD_ROLE_DISCOVERY: {
            const struct bt_hci_cmd_role_discovery *cmd = data;
            struct bt_hci_rsp_role_discovery reply = { 0 };
            if (size != sizeof(*cmd)) {
                reply.status = HCI_ERROR_INVALID_PARAMETERS;
            } else {
                reply.handle = cmd->handle;
                void *role;
                if (g_hash_table_lookup_extended(s->roles, GUINT_TO_POINTER(cmd->handle), NULL, &role)) {
                    reply.role = GPOINTER_TO_UINT(role);
                } else {
                    reply.status = HCI_ERROR_UNKNOWN_CONN_ID;
                }
            }
            btdev_command_complete(callback, &reply, sizeof(reply));
            return;
        }
    }
    btdev_command_default(callback);
}

static void btvirt_receive(const struct iovec *iov, int count, void *opaque) {
    BTVirtChardev *s = opaque;
    if (s->overflow)
        return;
    size_t size = iov_size(iov, count);
    if (size > HCI_MAX_FRAME_SIZE || s->incoming.length >= BTVIRT_QUEUE_DEPTH) {
        s->overflow = true;
        qemu_bh_schedule(s->deliver);
        error_report("Bluetooth controller cannot queue %zu-byte HCI packet", size);
        return;
    }
    uint8_t *bytes = g_malloc(size);
    iov_to_buf(iov, count, 0, bytes, size);
    if (size >= 3 && bytes[0] == HCI_EVENT_PKT)
        btvirt_link_event(s, bytes[1], bytes + 3, size - 3);
    g_queue_push_tail(&s->incoming, g_bytes_new_take(bytes, size));
    qemu_bh_schedule(s->deliver);
}

static bool btvirt_send(HCIChardev *controller, const uint8_t *packet, size_t size) {
    BTVirtChardev *s = BTVIRT_CHARDEV(controller);
    btdev_receive_h4(s->controller, packet, size);
    return true;
}

static bool btvirt_set_address(HCIChardev *controller, const uint8_t address[6]) {
    BTVirtChardev *s = BTVIRT_CHARDEV(controller);
    return btdev_set_bdaddr(s->controller, address);
}

static char *btvirt_get_filename(Chardev *chr) {
    BTVirtChardev *s = BTVIRT_CHARDEV(chr);
    if (!s->host)
        return g_strdup("btvirt");
    const uint8_t *addr = btdev_get_bdaddr(vhci_get_btdev(s->host));
    return g_strdup_printf("vhci:%02X:%02X:%02X:%02X:%02X:%02X", addr[5], addr[4], addr[3], addr[2], addr[1], addr[0]);
}

static bool btvirt_open(Chardev *chr, ChardevBackend *_backend, Error **errp) {
    BTVirtChardev *s = BTVIRT_CHARDEV(chr);
    if (object_dynamic_cast(OBJECT(chr), TYPE_BTVIRT_VHCI_CHARDEV)) {
        s->host = vhci_open(BTDEV_TYPE_BREDR);
        if (!s->host) {
            error_setg_errno(errp, errno, "Cannot create Bluetooth adapter on /dev/vhci");
            return false;
        }
    }
    s->controller = btdev_create(BTDEV_TYPE_BREDR, BTVIRT_BREDR_ID);
    if (!s->controller) {
        error_setg(errp, "Cannot create Bluetooth controller");
        return false;
    }
    s->deliver = qemu_bh_new(btvirt_deliver, s);
    s->requests = g_hash_table_new_full(g_bytes_hash, g_bytes_equal, (GDestroyNotify) g_bytes_unref, NULL);
    s->roles = g_hash_table_new(g_direct_hash, g_direct_equal);
    btdev_set_command_handler(s->controller, btvirt_command, s);
    btdev_set_send_handler(s->controller, btvirt_receive, s);
    qemu_chr_be_event(chr, CHR_EVENT_OPENED);
    return true;
}

static void btvirt_finalize(Object *obj) {
    BTVirtChardev *s = BTVIRT_CHARDEV(obj);
    if (s->controller) {
        btdev_destroy(s->controller);
        g_hash_table_unref(s->requests);
        g_hash_table_unref(s->roles);
        qemu_bh_delete(s->deliver);
        g_queue_clear_full(&s->incoming, (GDestroyNotify) g_bytes_unref);
    }
    if (s->host)
        vhci_close(s->host);
}

static void btvirt_class_init(ObjectClass *oc, const void *_data) {
    ChardevClass *cc = CHARDEV_CLASS(oc);
    cc->chr_open = btvirt_open;
    cc->chr_get_filename = btvirt_get_filename;
    HCIChardevClass *hc = HCI_CHARDEV_CLASS(oc);
    hc->send = btvirt_send;
    hc->set_address = btvirt_set_address;
    cc->chr_accept_input = btvirt_accept_input;
}

static const TypeInfo btvirt_types[] = {
    {
        .name = TYPE_BTVIRT_CHARDEV,
        .parent = TYPE_HCI_CHARDEV,
        .instance_size = sizeof(BTVirtChardev),
        .instance_finalize = btvirt_finalize,
        .class_init = btvirt_class_init,
    }, {
        .name = TYPE_BTVIRT_VHCI_CHARDEV,
        .parent = TYPE_BTVIRT_CHARDEV,
    }
};

DEFINE_TYPES(btvirt_types)
