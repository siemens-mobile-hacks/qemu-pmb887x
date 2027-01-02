/* SPDX-License-Identifier: GPL-2.0-or-later */
#include "qemu/osdep.h"
#include "qemu/bswap.h"
#include "qemu/cutils.h"
#include "qemu/error-report.h"
#include "qemu/main-loop.h"
#include "qemu/queue.h"
#include "qemu/sockets.h"
#include "qemu/timer.h"
#include "qapi/error.h"
#include "hw/gsm/bts/peer.h"

#define PEER_GROUP "239.255.66.33"
#define PEER_PORT 42617
#define PEER_LOOPBACK "127.0.0.1"
#define PEER_VERSION 1
#define PEER_SESSIONS_MAX 32
/* Ten to the power of GSM_PEER_NUMBER_DIGITS_MAX. */
#define PEER_NUMBERS 1000000000000000ULL
#define PEER_OUTPUT_MAX (64 * 1024)
#define PEER_PORT_UNPRIVILEGED 1024
#define PEER_QUERY_ATTEMPTS 3
#define PEER_QUERY_INTERVAL_NS (150 * SCALE_MS)
#define PEER_CONNECT_TIMEOUT_NS (5 * NANOSECONDS_PER_SECOND)

typedef enum PeerQueryType PeerQueryType;
typedef enum PeerSessionState PeerSessionState;
typedef struct PeerQuery PeerQuery;
typedef struct PeerFrame PeerFrame;

/* CLAIM asks whether a number is free and TAKEN denies it; FIND asks for the cell of a number and FOUND answers. */
enum PeerQueryType {
    PEER_CLAIM,
    PEER_TAKEN,
    PEER_FIND,
    PEER_FOUND,
    PEER_ANNOUNCE,
};

enum PeerSessionState {
    PEER_SESSION_SEARCHING,
    PEER_SESSION_CONNECTING,
    PEER_SESSION_OPENING,
    PEER_SESSION_OPEN,
    PEER_SESSION_CLOSING,
};

/* PeerQuery: a multicast datagram; @to is the cell an answer is for, and @port the TCP port of the cell @from. */
struct QEMU_PACKED PeerQuery {
    uint8_t magic[4];
    uint8_t version;
    uint8_t type;
    uint16_t port;
    uint64_t from;
    uint64_t to;
    char number[GSM_PEER_NUMBER_DIGITS_MAX + 1];
};

/* PeerFrame: a message of a session; the first one names the service in @type and the wanted number in @data. */
struct QEMU_PACKED PeerFrame {
    uint16_t length;
    uint8_t type;
    uint8_t data[GSM_PEER_MESSAGE_MAX];
};

#define PEER_FRAME_HEADER offsetof(PeerFrame, data)

static const uint8_t peer_magic[] = { 'G', 'S', 'M', 'P' };

struct GSMPeerSession {
    GSMPeer *peer;
    const GSMPeerSessionOps *ops;
    void *opaque;
    PeerSessionState state;
    char number[GSM_PEER_NUMBER_DIGITS_MAX + 1];
    int fd;
    unsigned attempts;
    QEMUTimer *timer;
    GByteArray *output;
    PeerFrame input;
    size_t received;
    QTAILQ_ENTRY(GSMPeerSession) next;
};

/*
 * GSMPeer:
 * @id: tells the cells apart; of two cells that claim a number at the same time the lower one gets it.
 * @claims_left: the CLAIM queries still to send; the number belongs to the cell when @claim_timer ends after the last.
 */
struct GSMPeer {
    const GSMPeerOps *ops;
    void *opaque;
    uint64_t id;
    struct sockaddr_in local;
    int udp;
    int listener;
    char number[GSM_PEER_NUMBER_DIGITS_MAX + 1];
    unsigned claims_left;
    QEMUTimer *claim_timer;
    QTAILQ_HEAD(, GSMPeerSession) sessions;
    size_t session_count;
};

static void gsm_peer_query(GSMPeer *peer, PeerQueryType type, uint64_t to, const char *number) {
    struct sockaddr_in group = { .sin_family = AF_INET, .sin_port = htons(PEER_PORT) };
    PeerQuery query = {
        .version = PEER_VERSION,
        .type = type,
        .port = peer->local.sin_port,
        .from = cpu_to_be64(peer->id),
        .to = cpu_to_be64(to),
    };

    if (peer->udp < 0)
        return;
    inet_pton(AF_INET, PEER_GROUP, &group.sin_addr);
    memcpy(query.magic, peer_magic, sizeof(query.magic));
    pstrcpy(query.number, sizeof(query.number), number);
    if (sendto(peer->udp, (void *) &query, sizeof(query), 0, (struct sockaddr *) &group, sizeof(group)) < 0 &&
        errno != EAGAIN && errno != EINTR)
        warn_report_once("gsm-bts: cannot reach other cells: %s", strerror(errno));
}

static void gsm_peer_drop_socket(int fd) {
    if (fd < 0)
        return;
    qemu_set_fd_handler(fd, NULL, NULL, NULL);
    close(fd);
}

static void gsm_peer_free_session(GSMPeerSession *session) {
    GSMPeer *peer = session->peer;

    QTAILQ_REMOVE(&peer->sessions, session, next);
    peer->session_count--;
    gsm_peer_drop_socket(session->fd);
    timer_free(session->timer);
    g_byte_array_unref(session->output);
    g_free(session);
}

static void gsm_peer_lose_session(GSMPeerSession *session) {
    const GSMPeerSessionOps *ops = session->state == PEER_SESSION_CLOSING ? NULL : session->ops;
    void *opaque = session->opaque;

    gsm_peer_free_session(session);
    if (ops)
        ops->closed(opaque);
}

static bool gsm_peer_is_number(const char *number, size_t size) {
    size_t digits = strnlen(number, size);

    if (digits == 0 || digits == size)
        return false;
    return strspn(number, "0123456789") == digits;
}

/* The first frame of an incoming session opens it, when its number is the one of this cell. */
static void gsm_peer_handle_frame(GSMPeerSession *session) {
    const PeerFrame *frame = &session->input;
    size_t length = be16_to_cpu(frame->length);
    GSMPeer *peer = session->peer;

    session->received = 0;
    if (session->state == PEER_SESSION_OPEN) {
        session->ops->received(session->opaque, frame->type, frame->data, length);
        return;
    }
    if (length != strlen(peer->number) || memcmp(frame->data, peer->number, length) != 0) {
        gsm_peer_free_session(session);
        return;
    }
    timer_del(session->timer);
    session->state = PEER_SESSION_OPEN;
    peer->ops->opened(peer->opaque, session, frame->type);
}

static void gsm_peer_read_session(void *opaque) {
    GSMPeerSession *session = opaque;
    PeerFrame *frame = &session->input;
    size_t wanted = PEER_FRAME_HEADER;

    if (session->received >= PEER_FRAME_HEADER)
        wanted += be16_to_cpu(frame->length);
    ssize_t count = recv(session->fd, (uint8_t *) frame + session->received, wanted - session->received, 0);
    if (count < 0 && (errno == EAGAIN || errno == EINTR))
        return;
    if (count <= 0) {
        gsm_peer_lose_session(session);
        return;
    }
    session->received += count;
    if (session->received < PEER_FRAME_HEADER)
        return;
    if (be16_to_cpu(frame->length) > sizeof(frame->data)) {
        gsm_peer_lose_session(session);
        return;
    }
    if (session->received == PEER_FRAME_HEADER + be16_to_cpu(frame->length))
        gsm_peer_handle_frame(session);
}

static void gsm_peer_write_session(void *opaque) {
    GSMPeerSession *session = opaque;

    if (session->state == PEER_SESSION_CONNECTING) {
        int error = 0;
        socklen_t length = sizeof(error);
        if (getsockopt(session->fd, SOL_SOCKET, SO_ERROR, &error, &length) || error) {
            gsm_peer_lose_session(session);
            return;
        }
        timer_del(session->timer);
        session->state = PEER_SESSION_OPEN;
    }
    ssize_t count = send(session->fd, session->output->data, session->output->len, 0);
    if (count < 0 && (errno == EAGAIN || errno == EINTR))
        return;
    if (count <= 0) {
        gsm_peer_lose_session(session);
        return;
    }
    g_byte_array_remove_range(session->output, 0, count);
    if (session->output->len > 0)
        return;
    if (session->state == PEER_SESSION_CLOSING) {
        gsm_peer_free_session(session);
    } else {
        qemu_set_fd_handler(session->fd, gsm_peer_read_session, NULL, session);
        if (session->ops && session->ops->writable)
            session->ops->writable(session->opaque);
    }
}

static void gsm_peer_put_frame(GSMPeerSession *session, uint8_t type, const void *data, size_t length) {
    PeerFrame frame = { .length = cpu_to_be16(length), .type = type };

    g_byte_array_append(session->output, (uint8_t *) &frame, PEER_FRAME_HEADER);
    g_byte_array_append(session->output, data, length);
}

/* A search repeats its query; without an answer, and on a connection that does not open, the session is lost. */
static void gsm_peer_handle_session_timer(void *opaque) {
    GSMPeerSession *session = opaque;

    if (session->state != PEER_SESSION_SEARCHING || session->attempts == PEER_QUERY_ATTEMPTS) {
        gsm_peer_lose_session(session);
        return;
    }
    session->attempts++;
    gsm_peer_query(session->peer, PEER_FIND, 0, session->number);
    timer_mod(session->timer, qemu_clock_get_ns(QEMU_CLOCK_VIRTUAL) + PEER_QUERY_INTERVAL_NS);
}

static GSMPeerSession *gsm_peer_new_session(GSMPeer *peer, PeerSessionState state, int fd) {
    GSMPeerSession *session = g_new0(GSMPeerSession, 1);

    session->peer = peer;
    session->state = state;
    session->fd = fd;
    session->output = g_byte_array_new();
    session->timer = timer_new_ns(QEMU_CLOCK_VIRTUAL, gsm_peer_handle_session_timer, session);
    QTAILQ_INSERT_TAIL(&peer->sessions, session, next);
    peer->session_count++;
    return session;
}

GSMPeerSession *gsm_peer_open(
    GSMPeer *peer,
    const char *number,
    GSMPeerService service,
    const GSMPeerSessionOps *ops,
    void *opaque
) {
    GSMPeerSession *session = gsm_peer_new_session(peer, PEER_SESSION_SEARCHING, -1);

    session->ops = ops;
    session->opaque = opaque;
    pstrcpy(session->number, sizeof(session->number), number);
    gsm_peer_put_frame(session, service, number, strlen(number));
    timer_mod(session->timer, qemu_clock_get_ns(QEMU_CLOCK_VIRTUAL));
    return session;
}

void gsm_peer_accept(GSMPeerSession *session, const GSMPeerSessionOps *ops, void *opaque) {
    session->ops = ops;
    session->opaque = opaque;
}

/* A peer that does not read is as good as gone; its timer reports the loss outside of the caller. */
void gsm_peer_send(GSMPeerSession *session, uint8_t type, const uint8_t *data, size_t length) {
    assert(length <= GSM_PEER_MESSAGE_MAX);
    if (session->output->len + PEER_FRAME_HEADER + length > PEER_OUTPUT_MAX) {
        timer_mod(session->timer, qemu_clock_get_ns(QEMU_CLOCK_VIRTUAL));
        return;
    }
    gsm_peer_put_frame(session, type, data, length);
    if (session->state == PEER_SESSION_OPEN)
        qemu_set_fd_handler(session->fd, gsm_peer_read_session, gsm_peer_write_session, session);
}

void gsm_peer_close(GSMPeerSession *session) {
    if (session->state != PEER_SESSION_OPEN || session->output->len == 0) {
        gsm_peer_free_session(session);
        return;
    }
    session->state = PEER_SESSION_CLOSING;
    qemu_set_fd_handler(session->fd, NULL, gsm_peer_write_session, session);
    timer_mod(session->timer, qemu_clock_get_ns(QEMU_CLOCK_VIRTUAL) + PEER_CONNECT_TIMEOUT_NS);
}

static void gsm_peer_connect_session(GSMPeerSession *session, const struct sockaddr_in *address) {
    int fd = qemu_socket(AF_INET, SOCK_STREAM, 0);

    if (fd < 0)
        return;
    if (!qemu_set_blocking(fd, false, NULL) ||
        (connect(fd, (const struct sockaddr *) address, sizeof(*address)) && errno != EINPROGRESS && errno != EAGAIN)) {
        close(fd);
        return;
    }
    socket_set_nodelay(fd);
    session->fd = fd;
    session->state = PEER_SESSION_CONNECTING;
    timer_mod(session->timer, qemu_clock_get_ns(QEMU_CLOCK_VIRTUAL) + PEER_CONNECT_TIMEOUT_NS);
    qemu_set_fd_handler(fd, NULL, gsm_peer_write_session, session);
}

static void gsm_peer_handle_connection(void *opaque) {
    GSMPeer *peer = opaque;
    int fd = qemu_accept(peer->listener, NULL, NULL);

    if (fd < 0)
        return;
    if (peer->session_count >= PEER_SESSIONS_MAX || !qemu_set_blocking(fd, false, NULL)) {
        close(fd);
        return;
    }
    socket_set_nodelay(fd);
    GSMPeerSession *session = gsm_peer_new_session(peer, PEER_SESSION_OPENING, fd);
    timer_mod(session->timer, qemu_clock_get_ns(QEMU_CLOCK_VIRTUAL) + PEER_CONNECT_TIMEOUT_NS);
    qemu_set_fd_handler(fd, gsm_peer_read_session, NULL, session);
}

static void gsm_peer_send_claim(void *opaque) {
    GSMPeer *peer = opaque;

    if (peer->claims_left == 0) {
        gsm_peer_announce(peer);
        return;
    }
    peer->claims_left--;
    gsm_peer_query(peer, PEER_CLAIM, 0, peer->number);
    timer_mod(peer->claim_timer, qemu_clock_get_ns(QEMU_CLOCK_VIRTUAL) + PEER_QUERY_INTERVAL_NS);
}

void gsm_peer_claim(GSMPeer *peer, const char *number) {
    pstrcpy(peer->number, sizeof(peer->number), number);
    peer->claims_left = PEER_QUERY_ATTEMPTS;
    gsm_peer_send_claim(peer);
}

static void gsm_peer_claim_next(GSMPeer *peer) {
    char number[GSM_PEER_NUMBER_DIGITS_MAX + 1];
    uint64_t next = (g_ascii_strtoull(peer->number, NULL, 10) + 1) % PEER_NUMBERS;

    snprintf(number, sizeof(number), "%" PRIu64, next);
    gsm_peer_claim(peer, number);
}

const char *gsm_peer_get_number(const GSMPeer *peer) {
    return peer->number;
}

void gsm_peer_announce(GSMPeer *peer) {
    gsm_peer_query(peer, PEER_ANNOUNCE, 0, peer->number);
}

static void gsm_peer_handle_found(GSMPeer *peer, const char *number, const struct sockaddr_in *address) {
    GSMPeerSession *session, *next;

    if (ntohs(address->sin_port) < PEER_PORT_UNPRIVILEGED)
        return;
    QTAILQ_FOREACH_SAFE(session, &peer->sessions, next, next) {
        if (session->state == PEER_SESSION_SEARCHING && strcmp(session->number, number) == 0)
            gsm_peer_connect_session(session, address);
    }
}

static void gsm_peer_handle_query(void *opaque) {
    GSMPeer *peer = opaque;
    PeerQuery query;
    struct sockaddr_in address;
    socklen_t address_length = sizeof(address);
    ssize_t count = recvfrom(peer->udp, (void *) &query, sizeof(query), 0, (struct sockaddr *) &address,
        &address_length);

    if (count != sizeof(query) || memcmp(query.magic, peer_magic, sizeof(query.magic)) != 0 ||
        query.version != PEER_VERSION || !gsm_peer_is_number(query.number, sizeof(query.number)))
        return;
    if (peer->local.sin_addr.s_addr == htonl(INADDR_LOOPBACK) && address.sin_addr.s_addr != htonl(INADDR_LOOPBACK))
        return;

    uint64_t from = be64_to_cpu(query.from);
    bool is_for_us = be64_to_cpu(query.to) == peer->id;
    bool is_our_number = strcmp(query.number, peer->number) == 0;
    if (from == peer->id)
        return;
    address.sin_port = query.port;
    switch (query.type) {
        case PEER_CLAIM:
            if (is_our_number && (peer->claims_left == 0 || peer->id < from)) {
                gsm_peer_query(peer, PEER_TAKEN, from, peer->number);
            } else if (is_our_number) {
                gsm_peer_claim_next(peer);
            }
            break;
        case PEER_TAKEN:
            if (is_for_us && is_our_number && timer_pending(peer->claim_timer))
                gsm_peer_claim_next(peer);
            break;
        case PEER_FIND:
            if (is_our_number && !timer_pending(peer->claim_timer))
                gsm_peer_query(peer, PEER_FOUND, from, peer->number);
            break;
        case PEER_FOUND:
            if (is_for_us)
                gsm_peer_handle_found(peer, query.number, &address);
            break;
        case PEER_ANNOUNCE:
            peer->ops->announced(peer->opaque);
            break;
    }
}

static bool gsm_peer_open_sockets(GSMPeer *peer) {
    struct sockaddr_in group = { .sin_family = AF_INET, .sin_port = htons(PEER_PORT) };
    struct ip_mreq membership = { .imr_interface = peer->local.sin_addr };
    socklen_t length = sizeof(peer->local);
    int on = 1;

    inet_pton(AF_INET, PEER_GROUP, &membership.imr_multiaddr);
    peer->listener = qemu_socket(AF_INET, SOCK_STREAM, 0);
    if (peer->listener < 0 || !qemu_set_blocking(peer->listener, false, NULL) ||
        bind(peer->listener, (struct sockaddr *) &peer->local, length) ||
        listen(peer->listener, PEER_SESSIONS_MAX) ||
        getsockname(peer->listener, (struct sockaddr *) &peer->local, &length))
        return false;
    peer->udp = qemu_socket(AF_INET, SOCK_DGRAM, 0);
    if (peer->udp < 0 || !qemu_set_blocking(peer->udp, false, NULL))
        return false;
#ifdef __APPLE__
    if (setsockopt(peer->udp, SOL_SOCKET, SO_REUSEPORT, &on, sizeof(on)))
        return false;
#endif
#ifdef IP_MULTICAST_ALL
    int off = 0;
    if (setsockopt(peer->udp, IPPROTO_IP, IP_MULTICAST_ALL, &off, sizeof(off)))
        return false;
#endif
    return !setsockopt(peer->udp, SOL_SOCKET, SO_REUSEADDR, &on, sizeof(on)) &&
        !bind(peer->udp, (struct sockaddr *) &group, sizeof(group)) &&
        !setsockopt(peer->udp, IPPROTO_IP, IP_MULTICAST_IF, &membership.imr_interface,
            sizeof(membership.imr_interface)) &&
        !setsockopt(peer->udp, IPPROTO_IP, IP_ADD_MEMBERSHIP, &membership, sizeof(membership));
}

/* A host without multicast on the loopback interface leaves the cell alone; a missing @lan is an error. */
GSMPeer *gsm_peer_new(const char *lan, const GSMPeerOps *ops, void *opaque, Error **errp) {
    GSMPeer *peer = g_new0(GSMPeer, 1);

    peer->ops = ops;
    peer->opaque = opaque;
    peer->udp = -1;
    peer->listener = -1;
    peer->id = ((uint64_t) g_random_int() << 32) | g_random_int();
    peer->claim_timer = timer_new_ns(QEMU_CLOCK_VIRTUAL, gsm_peer_send_claim, peer);
    QTAILQ_INIT(&peer->sessions);
    peer->local.sin_family = AF_INET;
    if (inet_pton(AF_INET, lan ? lan : PEER_LOOPBACK, &peer->local.sin_addr) != 1) {
        error_setg(errp, "gsm-bts: '%s' is not the IPv4 address of an interface", lan);
        gsm_peer_free(peer);
        return NULL;
    }
    if (gsm_peer_open_sockets(peer)) {
        qemu_set_fd_handler(peer->udp, gsm_peer_handle_query, NULL, peer);
        qemu_set_fd_handler(peer->listener, gsm_peer_handle_connection, NULL, peer);
        return peer;
    }
    if (lan) {
        error_setg_errno(errp, errno, "gsm-bts: cannot join the cells on %s", lan);
        gsm_peer_free(peer);
        return NULL;
    }
    warn_report_once("gsm-bts: no connection to other cells: %s", strerror(errno));
    gsm_peer_drop_socket(peer->udp);
    gsm_peer_drop_socket(peer->listener);
    peer->udp = -1;
    peer->listener = -1;
    return peer;
}

void gsm_peer_free(GSMPeer *peer) {
    while (!QTAILQ_EMPTY(&peer->sessions))
        gsm_peer_lose_session(QTAILQ_FIRST(&peer->sessions));
    gsm_peer_drop_socket(peer->udp);
    gsm_peer_drop_socket(peer->listener);
    timer_free(peer->claim_timer);
    g_free(peer);
}
