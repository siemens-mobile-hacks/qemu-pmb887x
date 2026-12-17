/* SPDX-License-Identifier: GPL-2.0-or-later */
#include "qemu/osdep.h"
#include <sys/ioctl.h>
#include "qemu/ctype.h"
#include "qemu/cutils.h"
#include "qemu/error-report.h"
#include "qemu/main-loop.h"
#include "qemu/module.h"
#include "qemu/option.h"
#include "qemu/sockets.h"
#include "qapi/error.h"
#include "hw/bluetooth/hci-transport.h"

#define HCIDEVDOWN _IOW('H', 202, int)
#define HCI_CHANNEL_USER 1
#define HCI_DEV_NONE 0xffff
#define BTPROTO_HCI 1

struct sockaddr_hci {
    sa_family_t family;
    uint16_t index;
    uint16_t channel;
};

_Static_assert(sizeof(struct sockaddr_hci) == 6, "Linux HCI socket address");

#define TYPE_HCI_LINUX "chardev-hci-linux"
#define HCI_QUEUE_DEPTH 64
OBJECT_DECLARE_SIMPLE_TYPE(HCILinux, HCI_LINUX)

struct HCILinux {
    HCIChardev parent_obj;
    int fd;
    GQueue outgoing;
};

static void hci_linux_read(void *opaque);
static void hci_linux_write(void *opaque);

static void hci_linux_close(HCILinux *s) {
    if (s->fd < 0)
        return;
    qemu_set_fd_handler(s->fd, NULL, NULL, NULL);
    close(s->fd);
    s->fd = -1;
    g_queue_clear_full(&s->outgoing, (GDestroyNotify) g_bytes_unref);
    qemu_chr_be_event(CHARDEV(s), CHR_EVENT_CLOSED);
}

static void hci_linux_update(Chardev *chr) {
    HCILinux *s = HCI_LINUX(chr);
    if (s->fd < 0)
        return;
    bool readable = s->parent_obj.transport && qemu_chr_be_can_write(chr) > 0;
    qemu_set_fd_handler(s->fd, readable ? hci_linux_read : NULL, s->outgoing.head ? hci_linux_write : NULL, s);
}

static void hci_linux_read(void *opaque) {
    HCILinux *s = opaque;
    HCITransport *transport = s->parent_obj.transport;
    if (!transport || !transport->capacity(transport->opaque)) {
        hci_linux_update(CHARDEV(s));
        return;
    }
    uint8_t packet[HCI_MAX_FRAME_SIZE];
    ssize_t size = RETRY_ON_EINTR(recv(s->fd, packet, sizeof(packet), MSG_DONTWAIT | MSG_TRUNC));
    if (size < 0 && errno == EAGAIN)
        return;
    if (size <= 0) {
        error_report("HCI receive failed: %s", size < 0 ? strerror(errno) : "disconnected");
        hci_linux_close(s);
        return;
    }
    if (size > sizeof(packet) || hci_packet_size(packet, size) != size) {
        error_report("Invalid HCI packet of %zd bytes", size);
        return;
    }
    transport->receive(transport->opaque, packet, size);
}

static bool hci_linux_write_packet(HCILinux *s, const void *packet, size_t size) {
    ssize_t n = RETRY_ON_EINTR(send(s->fd, packet, size, MSG_DONTWAIT | MSG_NOSIGNAL));
    if (n == size)
        return true;
    if (n < 0 && errno == EAGAIN)
        return false;
    error_report("HCI send failed: %s", n < 0 ? strerror(errno) : "short packet");
    hci_linux_close(s);
    return false;
}

static void hci_linux_write(void *opaque) {
    HCILinux *s = opaque;
    while (s->outgoing.head) {
        size_t size;
        const void *packet = g_bytes_get_data(s->outgoing.head->data, &size);
        if (!hci_linux_write_packet(s, packet, size))
            return;
        g_bytes_unref(g_queue_pop_head(&s->outgoing));
    }
    hci_linux_update(CHARDEV(s));
}

static enum hci_send_result hci_linux_send(HCIChardev *controller, const uint8_t *packet, size_t size) {
    HCILinux *s = HCI_LINUX(controller);
    if (!s->outgoing.head && hci_linux_write_packet(s, packet, size))
        return HCI_SEND_OK;
    if (s->fd < 0)
        return HCI_SEND_FAILED;
    if (s->outgoing.length >= HCI_QUEUE_DEPTH)
        return HCI_SEND_RETRY;
    g_queue_push_tail(&s->outgoing, g_bytes_new(packet, size));
    if (s->outgoing.length == 1)
        hci_linux_update(CHARDEV(s));
    return HCI_SEND_OK;
}

static void hci_linux_parse(QemuOpts *opts, ChardevBackend *backend, Error **_errp) {
    ChardevHostdev *dev = g_new0(ChardevHostdev, 1);
    backend->type = CHARDEV_BACKEND_KIND_HCI_LINUX;
    backend->u.hci_linux.data = dev;
    qemu_chr_parse_common(opts, qapi_ChardevHostdev_base(dev));
    dev->device = g_strdup(qemu_opt_get(opts, "adapter"));
}

static bool hci_linux_open(Chardev *chr, ChardevBackend *backend, Error **errp) {
    HCILinux *s = HCI_LINUX(chr);
    const char *adapter = backend->u.hci_linux.data->device;
    const char *digits;
    unsigned int index;
    if (!adapter || !strstart(adapter, "hci", &digits) || !qemu_isdigit(*digits) ||
        qemu_strtoui(digits, NULL, 10, &index) || index >= HCI_DEV_NONE) {
        error_setg(errp, "hci-linux requires an adapter such as adapter=hci1");
        return false;
    }

    s->fd = qemu_socket(AF_BLUETOOTH, SOCK_RAW | SOCK_NONBLOCK, BTPROTO_HCI);
    if (s->fd < 0) {
        error_setg_errno(errp, errno, "Cannot open Bluetooth HCI socket");
        return false;
    }
    struct sockaddr_hci addr = {
        .family = AF_BLUETOOTH,
        .index = index,
        .channel = HCI_CHANNEL_USER,
    };
    if (bind(s->fd, (struct sockaddr *) &addr, sizeof(addr)) < 0) {
        if (errno == EPERM) {
            error_setg(errp, "Cannot acquire %s: HCI_CHANNEL_USER requires CAP_NET_ADMIN", adapter);
            return false;
        }
        if (errno != EBUSY) {
            error_setg_errno(errp, errno, "Cannot acquire %s", adapter);
            return false;
        }
        if (ioctl(s->fd, HCIDEVDOWN, index) < 0) {
            error_setg_errno(errp, errno, "Cannot power off %s", adapter);
            return false;
        }
        if (bind(s->fd, (struct sockaddr *) &addr, sizeof(addr)) < 0) {
            error_setg_errno(errp, errno, "Cannot acquire %s after power off", adapter);
            return false;
        }
    }
    qemu_chr_be_event(chr, CHR_EVENT_OPENED);
    return true;
}

static void hci_linux_init(Object *obj) {
    HCILinux *s = HCI_LINUX(obj);
    s->fd = -1;
}

static void hci_linux_finalize(Object *obj) {
    hci_linux_close(HCI_LINUX(obj));
}

static void hci_linux_class_init(ObjectClass *oc, const void *_data) {
    ChardevClass *cc = CHARDEV_CLASS(oc);
    cc->chr_parse = hci_linux_parse;
    cc->chr_open = hci_linux_open;
    cc->chr_update_read_handler = hci_linux_update;
    cc->chr_accept_input = hci_linux_update;
    HCI_CHARDEV_CLASS(oc)->send = hci_linux_send;
}

static const TypeInfo hci_linux_types[] = {
    {
        .name = TYPE_HCI_LINUX,
        .parent = TYPE_HCI_CHARDEV,
        .instance_size = sizeof(HCILinux),
        .instance_init = hci_linux_init,
        .instance_finalize = hci_linux_finalize,
        .class_init = hci_linux_class_init,
    },
};

DEFINE_TYPES(hci_linux_types)
