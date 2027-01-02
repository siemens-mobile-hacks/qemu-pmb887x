/* SPDX-License-Identifier: GPL-2.0-or-later */
#pragma once

/*
 * GSMPeer connects the cells of several emulators. Every cell owns the number of its subscriber: cells find a number
 * with multicast queries and then open one TCP connection, a session, for each short message or call. The protocol is
 * our own; the mobiles do not see it.
 */

/* 24.008 10.5.4.7 allows longer numbers, but E.164 stops at 15 digits. */
#define GSM_PEER_NUMBER_DIGITS_MAX 15
#define GSM_PEER_MESSAGE_MAX 512

typedef struct GSMPeer GSMPeer;
typedef struct GSMPeerSession GSMPeerSession;
typedef struct GSMPeerOps GSMPeerOps;
typedef struct GSMPeerSessionOps GSMPeerSessionOps;
typedef enum GSMPeerService GSMPeerService;

enum GSMPeerService {
    GSM_PEER_SMS = 1,
    GSM_PEER_CALL = 2,
    GSM_PEER_MMS = 3,
};

/**
 * GSMPeerOps:
 * @opened: another cell opened @session for the service @service; the callee takes it with gsm_peer_accept(), or closes
 * it.
 * @announced: a subscriber appeared in another cell.
 */
struct GSMPeerOps {
    void (*opened)(void *opaque, GSMPeerSession *session, GSMPeerService service);
    void (*announced)(void *opaque);
};

/**
 * GSMPeerSessionOps: the events of a session, never raised from inside a call of this API.
 * @writable: all messages so far went out; optional, for data that does not fit the queue.
 * @closed: the peer is gone, or no cell has the number; the session is no longer valid.
 */
struct GSMPeerSessionOps {
    void (*received)(void *opaque, uint8_t type, const uint8_t *data, size_t length);
    void (*writable)(void *opaque);
    void (*closed)(void *opaque);
};

/**
 * gsm_peer_new: join the cells on the host, or on the network of the interface with the IPv4 address @lan.
 */
GSMPeer *gsm_peer_new(const char *lan, const GSMPeerOps *ops, void *opaque, Error **errp);

/**
 * gsm_peer_free: leave the cells; the open sessions are closed first.
 */
void gsm_peer_free(GSMPeer *peer);

/**
 * gsm_peer_claim: take @number for the subscriber, or the next one no other cell has, and announce it.
 */
void gsm_peer_claim(GSMPeer *peer, const char *number);

/**
 * gsm_peer_get_number: the number of the subscriber, empty before the first gsm_peer_claim().
 */
const char *gsm_peer_get_number(const GSMPeer *peer);

/**
 * gsm_peer_announce: tell the other cells that the subscriber can be reached again.
 */
void gsm_peer_announce(GSMPeer *peer);

/**
 * gsm_peer_open: open a session to the cell that has @number; messages may be sent at once.
 */
GSMPeerSession *gsm_peer_open(
    GSMPeer *peer,
    const char *number,
    GSMPeerService service,
    const GSMPeerSessionOps *ops,
    void *opaque
);
void gsm_peer_accept(GSMPeerSession *session, const GSMPeerSessionOps *ops, void *opaque);
void gsm_peer_send(GSMPeerSession *session, uint8_t type, const uint8_t *data, size_t length);

/**
 * gsm_peer_close: end @session, which is no longer valid; the messages sent before still go out.
 */
void gsm_peer_close(GSMPeerSession *session);
