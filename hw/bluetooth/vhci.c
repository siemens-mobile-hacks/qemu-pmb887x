/* SPDX-License-Identifier: GPL-2.0-or-later */
#include "qemu/osdep.h"
#include "qapi/error.h"
#include "qapi/qapi-builtin-type-infos.h"
#include "qapi/visitor.h"
#include "qemu/error-report.h"
#include "qemu/main-loop.h"
#include "qemu/module.h"
#include "qom/object_interfaces.h"
#include "hw/bluetooth/bt-classic.h"

#define TYPE_BT_VHCI "bt-vhci"
OBJECT_DECLARE_SIMPLE_TYPE(BTVHCI, BT_VHCI)

struct BTVHCI {
    Object parent_obj;
    BTClassic *controller;
    char *host;
    uint16_t port;
    int fd;
    GQueue outgoing;
};

static void vhci_close(BTVHCI *s) {
    qemu_set_fd_handler(s->fd, NULL, NULL, NULL);
    close(s->fd);
    s->fd = -1;
    g_queue_clear_full(&s->outgoing, g_free);
}

static void vhci_read(void *opaque) {
    BTVHCI *s = opaque;
    uint8_t packet[HCI_MAX_FRAME_SIZE];
    ssize_t n = read(s->fd, packet, sizeof(packet));
    if (n < 0 && (errno == EAGAIN || errno == EINTR))
        return;
    if (n <= 0) {
        error_report("Bluetooth VHCI closed");
        vhci_close(s);
        return;
    }
    bt_classic_send(s->controller, packet, n);
}

static void vhci_write(void *opaque) {
    BTVHCI *s = opaque;
    while (s->outgoing.head) {
        BTQueuedPacket *frame = s->outgoing.head->data;
        ssize_t n = write(s->fd, frame->bytes, frame->size);
        if (n < 0 && (errno == EAGAIN || errno == EINTR)) {
            qemu_set_fd_handler(s->fd, vhci_read, vhci_write, s);
            return;
        }
        if (n < 0 || (size_t) n != frame->size) {
            error_report("Cannot write Bluetooth VHCI packet");
            vhci_close(s);
            return;
        }
        g_queue_pop_head(&s->outgoing);
        if (frame->link_id)
            bt_classic_acl_delivered(s->controller, frame->bytes, frame->link_id);
        g_free(frame);
    }
    qemu_set_fd_handler(s->fd, vhci_read, NULL, s);
}

static void vhci_receive(void *opaque, const uint8_t *packet, size_t size, uint32_t link_id) {
    BTVHCI *s = opaque;
    if (s->fd < 0)
        return;
    if (s->outgoing.length >= BT_QUEUE_DEPTH) {
        error_report("Bluetooth VHCI output queue full");
        vhci_close(s);
        return;
    }
    bt_queue_packet(&s->outgoing, packet, size, link_id);
    if (s->outgoing.length == 1)
        vhci_write(s);
}

static void vhci_set_host(Object *obj, const char *host, Error **errp) {
    BTVHCI *s = BT_VHCI(obj);
    if (s->controller) {
        error_setg(errp, "Cannot change the VHCI interface after creation");
        return;
    }
    g_free(s->host);
    s->host = g_strdup(host);
}

static void vhci_set_port(Object *obj, Visitor *v, const char *name, void *_opaque, Error **errp) {
    BTVHCI *s = BT_VHCI(obj);
    if (s->controller) {
        error_setg(errp, "Cannot change the VHCI port after creation");
        return;
    }
    uint16_t port;
    if (!visit_type_uint16(v, name, &port, errp))
        return;
    if (!port) {
        error_setg(errp, "Expected a Bluetooth discovery port from 1 to 65535");
        return;
    }
    s->port = port;
}

static char *vhci_get_address(Object *obj, Error **_errp) {
    return bt_classic_format_address(BT_VHCI(obj)->controller);
}

static void vhci_complete(UserCreatable *uc, Error **errp) {
    BTVHCI *s = BT_VHCI(uc);
    s->controller = bt_classic_new(s->host, s->port, false, vhci_receive, NULL, s, errp);
    if (!s->controller)
        return;

    uint8_t request[] = { 0xff, 0 };
    uint8_t reply[4];
    s->fd = open("/dev/vhci", O_RDWR | O_NONBLOCK | O_CLOEXEC);
    if (s->fd < 0) {
        error_setg_errno(errp, errno, "Cannot open /dev/vhci");
        return;
    }
    ssize_t n = write(s->fd, request, sizeof(request));
    if (n != sizeof(request)) {
        error_setg_errno(errp, n < 0 ? errno : EIO, "Cannot create Bluetooth adapter on /dev/vhci");
        return;
    }
    n = read(s->fd, reply, sizeof(reply));
    if (n < 0) {
        error_setg_errno(errp, errno, "Cannot read VHCI controller response");
        return;
    }
    if (n != sizeof(reply) || memcmp(reply, request, sizeof(request))) {
        error_setg(errp, "Invalid VHCI controller response");
        return;
    }
    qemu_set_fd_handler(s->fd, vhci_read, NULL, s);
    object_property_add_str(OBJECT(s), "address", vhci_get_address, NULL);
}

static void vhci_init(Object *obj) {
    BT_VHCI(obj)->fd = -1;
}

static void vhci_finalize(Object *obj) {
    BTVHCI *s = BT_VHCI(obj);
    if (s->fd >= 0)
        vhci_close(s);
    if (s->controller)
        bt_classic_free(s->controller);
    g_free(s->host);
}

static void vhci_class_init(ObjectClass *klass, const void *_data) {
    USER_CREATABLE_CLASS(klass)->complete = vhci_complete;
    object_class_property_add_str(klass, "host", NULL, vhci_set_host);
    object_class_property_add(klass, "port", "uint16", &uint16_type_info, NULL, vhci_set_port, NULL, NULL);
}

static const TypeInfo vhci_type = {
    .name = TYPE_BT_VHCI,
    .parent = TYPE_OBJECT,
    .instance_size = sizeof(BTVHCI),
    .instance_init = vhci_init,
    .instance_finalize = vhci_finalize,
    .class_init = vhci_class_init,
    .interfaces = (const InterfaceInfo[]) {
        { TYPE_USER_CREATABLE },
        { }
    },
};

static void vhci_register_types(void) {
    type_register_static(&vhci_type);
}

type_init(vhci_register_types)
