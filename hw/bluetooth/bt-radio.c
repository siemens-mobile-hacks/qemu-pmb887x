/* SPDX-License-Identifier: GPL-2.0-or-later */
#include "qemu/osdep.h"
#include "qemu/main-loop.h"
#include "qemu/error-report.h"
#include "qemu/sockets.h"
#include "qemu/timer.h"
#include "qapi/error.h"
#include "hw/bluetooth/bt-radio.h"

#define BT_GROUP 0xefff4221
#define BT_PORT 42615
#define BT_QUEUE_LIMIT (128 * 1024)
#define BT_MAX_STREAMS 32

typedef struct BTFrame {
    uint8_t magic[4];
    BTAddress from;
    BTAddress to;
    uint32_t id;
    uint16_t port;
    uint16_t length;
    uint8_t type;
    uint8_t data[HCI_MAX_FRAME_SIZE];
} QEMU_PACKED BTFrame;

#define BT_HEADER offsetof(BTFrame, data)
_Static_assert(BT_HEADER == 25, "Bluetooth network header size");

typedef struct BTStream {
    BTRadio *radio;
    int fd;
    BTAddress peer;
    uint32_t id;
    bool connecting;
    bool closing;
    QEMUTimer *timeout;
    GByteArray *output;
    BTFrame input;
    size_t used;
} BTStream;

struct BTRadio {
    BTAddress *address;
    BTReceive *receive;
    void *opaque;
    struct sockaddr_in local;
    uint16_t port;
    int udp;
    int listener;
    GList *streams;
};

static GList *radios;
static const uint8_t magic[] = { 'B', 'T', 'C', 4 };

static bool bt_address_equal(BTAddress a, BTAddress b) {
    return !memcmp(&a, &b, sizeof(a));
}

static BTRadio *bt_radio_local(BTRadio *r, BTAddress peer) {
    for (GList *item = radios; item; item = item->next) {
        BTRadio *other = item->data;
        if (other->port == r->port && other->local.sin_addr.s_addr == r->local.sin_addr.s_addr &&
            bt_address_equal(*other->address, peer)) {
            return other;
        }
    }
    return NULL;
}

static void bt_socket_close(int fd) {
    if (fd >= 0) {
        qemu_set_fd_handler(fd, NULL, NULL, NULL);
        close(fd);
    }
}

static void bt_stream_drop(void *opaque) {
    BTStream *s = opaque;
    BTRadio *r = s->radio;
    r->streams = g_list_remove(r->streams, s);
    bt_socket_close(s->fd);
    timer_free(s->timeout);
    g_byte_array_unref(s->output);
    if (s->id && !s->closing)
        r->receive(r->opaque, &(BTMessage) { .peer = s->peer, .id = s->id, .type = BT_LOST });
    g_free(s);
}

static BTStream *bt_stream_find(BTRadio *r, BTAddress peer, uint32_t id) {
    for (GList *item = r->streams; item; item = item->next) {
        BTStream *s = item->data;
        if (!s->closing && s->id == id && bt_address_equal(peer, s->peer))
            return s;
    }
    return NULL;
}

static bool bt_frame_valid(const BTFrame *f) {
    return !memcmp(f->magic, magic, sizeof(magic)) && f->id && ntohs(f->length) <= sizeof(f->data);
}

static void bt_stream_read(void *opaque) {
    BTStream *s = opaque;
    BTRadio *r = s->radio;
    BTFrame *f = &s->input;
    size_t wanted = s->used < BT_HEADER ? BT_HEADER : BT_HEADER + ntohs(f->length);
    ssize_t n = recv(s->fd, (void *) ((uint8_t *) f + s->used), wanted - s->used, 0);
    if (n < 0 && (errno == EAGAIN || errno == EINTR))
        return;
    if (n <= 0) {
        bt_stream_drop(s);
        return;
    }
    s->used += n;
    if (s->used < BT_HEADER)
        return;
    if (!bt_frame_valid(f) || !bt_address_equal(f->to, *r->address) || f->type < BT_PAGE || f->type >= BT_LOST) {
        bt_stream_drop(s);
        return;
    }
    if (s->used < BT_HEADER + ntohs(f->length))
        return;
    uint32_t id = ntohl(f->id);
    if (!s->id) {
        if (f->type != BT_PAGE || bt_stream_find(r, f->from, id) || bt_radio_local(r, f->from)) {
            bt_stream_drop(s);
            return;
        }
        s->peer = f->from;
        s->id = id;
        timer_del(s->timeout);
    } else if (s->id != id || !bt_address_equal(s->peer, f->from) || f->type == BT_PAGE) {
        bt_stream_drop(s);
        return;
    }
    s->used = 0;
    BTMessage message = { f->from, id, f->type, f->data, ntohs(f->length), NULL };
    r->receive(r->opaque, &message);
}

static void bt_stream_write(void *opaque) {
    BTStream *s = opaque;
    if (s->connecting) {
        int error;
        socklen_t len = sizeof(error);
        if (getsockopt(s->fd, SOL_SOCKET, SO_ERROR, (void *) &error, &len) || error) {
            bt_stream_drop(s);
            return;
        }
        s->connecting = false;
        if (!s->closing)
            timer_del(s->timeout);
    }
    ssize_t n = send(s->fd, (void *) s->output->data, s->output->len, 0);
    if (n < 0 && (errno == EAGAIN || errno == EINTR))
        return;
    if (n <= 0) {
        bt_stream_drop(s);
        return;
    }
    g_byte_array_remove_range(s->output, 0, n);
    if (!s->output->len) {
        if (s->closing) {
            bt_stream_drop(s);
        } else {
            qemu_set_fd_handler(s->fd, bt_stream_read, NULL, s);
        }
    }
}

static BTStream *bt_stream_new(BTRadio *r, int fd) {
    BTStream *s = g_new0(BTStream, 1);
    s->fd = fd;
    s->radio = r;
    s->output = g_byte_array_new();
    s->timeout = timer_new_us(QEMU_CLOCK_VIRTUAL, bt_stream_drop, s);
    timer_mod(s->timeout, qemu_clock_get_us(QEMU_CLOCK_VIRTUAL) + BT_CONNECT_TIMEOUT_US);
    socket_set_nodelay(fd);
    r->streams = g_list_prepend(r->streams, s);
    return s;
}

static void bt_radio_accept(void *opaque) {
    BTRadio *r = opaque;
    struct sockaddr_in src;
    socklen_t len = sizeof(src);
    int fd = qemu_accept(r->listener, (struct sockaddr *) &src, &len);
    if (fd < 0)
        return;
    if (g_list_length(r->streams) >= BT_MAX_STREAMS || !qemu_set_blocking(fd, false, NULL)) {
        close(fd);
        return;
    }
    BTStream *s = bt_stream_new(r, fd);
    qemu_set_fd_handler(fd, bt_stream_read, NULL, s);
}

bool bt_radio_page(BTRadio *r, const BTMessage *found, const BTPage *page) {
    const struct sockaddr_in *endpoint = found->endpoint;
    if (!endpoint)
        return bt_radio_send(r, found->peer, found->id, BT_PAGE, page, sizeof(*page));
    if (g_list_length(r->streams) >= BT_MAX_STREAMS || ntohs(endpoint->sin_port) < 1024)
        return false;
    int fd = qemu_socket(AF_INET, SOCK_STREAM, 0);
    if (fd < 0)
        return false;
    struct sockaddr_in local = r->local;
    local.sin_port = 0;
    if (!qemu_set_blocking(fd, false, NULL) || bind(fd, (struct sockaddr *) &local, sizeof(local)) ||
        (connect(fd, (const struct sockaddr *) endpoint, sizeof(*endpoint)) && errno != EINPROGRESS && errno != EAGAIN)) {
        close(fd);
        return false;
    }
    BTStream *s = bt_stream_new(r, fd);
    s->connecting = true;
    s->peer = found->peer;
    s->id = found->id;
    return bt_radio_send(r, s->peer, s->id, BT_PAGE, page, sizeof(*page));
}

static BTFrame bt_frame(BTRadio *r, BTAddress peer, uint32_t id, enum bt_message type, const void *data, size_t len) {
    BTFrame f = {
        .from = *r->address,
        .to = peer,
        .id = htonl(id),
        .port = r->local.sin_port,
        .length = htons(len),
        .type = type,
    };
    memcpy(f.magic, magic, sizeof(magic));
    if (len)
        memcpy(f.data, data, len);
    return f;
}

bool bt_radio_send(BTRadio *r, BTAddress peer, uint32_t id, enum bt_message type, const void *data, size_t len) {
    assert(len <= HCI_MAX_FRAME_SIZE);
    BTRadio *other = bt_radio_local(r, peer);
    if (other && other != r) {
        BTMessage message = { *r->address, id, type, data, len, NULL };
        other->receive(other->opaque, &message);
        return true;
    }
    BTStream *s = bt_stream_find(r, peer, id);
    if (!s || s->output->len + BT_HEADER + len > BT_QUEUE_LIMIT)
        return false;
    BTFrame f = bt_frame(r, peer, id, type, data, len);
    g_byte_array_append(s->output, (uint8_t *) &f, BT_HEADER + len);
    qemu_set_fd_handler(s->fd, s->connecting ? NULL : bt_stream_read, bt_stream_write, s);
    return true;
}

void bt_radio_close(BTRadio *r, BTAddress peer, uint32_t id) {
    BTStream *s = bt_stream_find(r, peer, id);
    if (!s)
        return;
    s->closing = true;
    if (!s->output->len) {
        bt_stream_drop(s);
        return;
    }
    timer_mod(s->timeout, qemu_clock_get_us(QEMU_CLOCK_VIRTUAL) + 1000000);
    qemu_set_fd_handler(s->fd, NULL, bt_stream_write, s);
}

static void bt_radio_read(void *opaque) {
    BTRadio *r = opaque;
    BTFrame f;
    struct sockaddr_in src;
    socklen_t len = sizeof(src);
    ssize_t n = recvfrom(r->udp, (void *) &f, sizeof(f), 0, (struct sockaddr *) &src, &len);
    if (n < (ssize_t) BT_HEADER || !bt_frame_valid(&f) || (size_t) n != BT_HEADER + ntohs(f.length))
        return;
    bool address_query = f.type == BT_ADDRESS_PROBE || f.type == BT_ADDRESS_BUSY;
    if (!address_query && (f.type < BT_INQUIRY || f.type > BT_FOUND))
        return;
    for (GList *item = radios; item; item = item->next) {
        BTRadio *local = item->data;
        if (local->local.sin_addr.s_addr == src.sin_addr.s_addr && local->local.sin_port == f.port)
            return;
    }
    if (f.type != BT_INQUIRY && f.type != BT_ADDRESS_PROBE && !bt_address_equal(f.to, *r->address))
        return;
    if (r->local.sin_addr.s_addr == htonl(INADDR_LOOPBACK) && src.sin_addr.s_addr != htonl(INADDR_LOOPBACK))
        return;
    src.sin_port = f.port;
    BTMessage message = { f.from, ntohl(f.id), f.type, f.data, ntohs(f.length), &src };
    r->receive(r->opaque, &message);
}

void bt_radio_query(BTRadio *r, BTAddress peer, uint32_t id, enum bt_message type, const void *data, size_t len) {
    assert(len <= HCI_MAX_FRAME_SIZE);
    bool broadcast = type == BT_INQUIRY || type == BT_ADDRESS_PROBE;
    for (GList *item = radios; item; item = item->next) {
        BTRadio *other = item->data;
        if (other == r || other->port != r->port || other->local.sin_addr.s_addr != r->local.sin_addr.s_addr)
            continue;
        if (!broadcast && !bt_address_equal(peer, *other->address))
            continue;
        BTMessage message = { *r->address, id, type, data, len, NULL };
        other->receive(other->opaque, &message);
        if (!broadcast)
            return;
    }
    if (r->udp < 0)
        return;
    struct sockaddr_in group = {
        .sin_family = AF_INET,
        .sin_addr.s_addr = htonl(BT_GROUP),
        .sin_port = htons(r->port),
    };
    BTFrame f = bt_frame(r, peer, id, type, data, len);
    if (sendto(r->udp, (void *) &f, BT_HEADER + len, 0, (struct sockaddr *) &group, sizeof(group)) < 0 &&
        errno != EAGAIN && errno != EINTR) {
        warn_report_once("Bluetooth multicast failed: %s", strerror(errno));
    }
}

void bt_radio_free(BTRadio *r) {
    radios = g_list_remove(radios, r);
    while (r->streams) {
        BTStream *s = r->streams->data;
        s->closing = true;
        bt_stream_drop(s);
    }
    bt_socket_close(r->udp);
    bt_socket_close(r->listener);
    g_free(r);
}

static bool bt_radio_open(BTRadio *r) {
    r->listener = qemu_socket(AF_INET, SOCK_STREAM, 0);
    socklen_t len = sizeof(r->local);
    if (r->listener < 0 || !qemu_set_blocking(r->listener, false, NULL) ||
        bind(r->listener, (struct sockaddr *) &r->local, len) || listen(r->listener, 8) ||
        getsockname(r->listener, (struct sockaddr *) &r->local, &len)) {
        return false;
    }
    r->udp = qemu_socket(AF_INET, SOCK_DGRAM, 0);
    if (r->udp < 0 || !qemu_set_blocking(r->udp, false, NULL))
        return false;
    int on = 1;
    struct sockaddr_in addr = { .sin_family = AF_INET, .sin_port = htons(r->port) };
    struct ip_mreq membership = {
        .imr_multiaddr.s_addr = htonl(BT_GROUP),
        .imr_interface = r->local.sin_addr,
    };
#ifdef __APPLE__
    if (setsockopt(r->udp, SOL_SOCKET, SO_REUSEPORT, (void *) &on, sizeof(on)))
        return false;
#endif
#ifdef IP_MULTICAST_ALL
    int off = 0;
    if (setsockopt(r->udp, IPPROTO_IP, IP_MULTICAST_ALL, &off, sizeof(off)))
        return false;
#endif
    return !setsockopt(r->udp, SOL_SOCKET, SO_REUSEADDR, (void *) &on, sizeof(on)) &&
        !bind(r->udp, (struct sockaddr *) &addr, sizeof(addr)) &&
        !setsockopt(r->udp, IPPROTO_IP, IP_MULTICAST_IF, (void *) &r->local.sin_addr, sizeof(r->local.sin_addr)) &&
        !setsockopt(r->udp, IPPROTO_IP, IP_ADD_MEMBERSHIP, (void *) &membership, sizeof(membership));
}

BTRadio *bt_radio_new(const char *host, uint16_t port, BTAddress *address, BTReceive *receive, void *opaque, Error **errp) {
    BTRadio *r = g_new0(BTRadio, 1);
    r->port = port ? port : BT_PORT;
    r->local.sin_family = AF_INET;
    r->udp = -1;
    r->listener = -1;
    if (!host)
        host = "127.0.0.1";
    if (inet_pton(AF_INET, host, &r->local.sin_addr) != 1 || !r->local.sin_addr.s_addr) {
        error_setg(errp, "Expected a Bluetooth interface IPv4 address, got '%s'", host);
        g_free(r);
        return NULL;
    }
    if (bt_radio_open(r)) {
        qemu_set_fd_handler(r->udp, bt_radio_read, NULL, r);
        qemu_set_fd_handler(r->listener, bt_radio_accept, NULL, r);
    } else if (r->local.sin_addr.s_addr == htonl(INADDR_LOOPBACK)) {
        warn_report_once("Bluetooth is limited to this process: %s", strerror(errno));
        bt_socket_close(r->udp);
        bt_socket_close(r->listener);
        r->udp = -1;
        r->listener = -1;
    } else {
        error_setg_errno(errp, errno, "Cannot open Bluetooth network on %s", host);
        bt_radio_free(r);
        return NULL;
    }
    r->address = address;
    r->opaque = opaque;
    r->receive = receive;
    radios = g_list_prepend(radios, r);
    return r;
}
