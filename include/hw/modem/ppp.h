/* SPDX-License-Identifier: GPL-2.0-or-later */
#pragma once

#include "qemu/timer.h"

/* RFC 1661 section 6.1: the default Maximum-Receive-Unit. */
#define PPP_MRU 1500
#define PPP_IPV4_BYTES 4
#define PPP_DNS_SERVERS 2
/* RFC 1334 section 2.2.1: the Peer-ID and the Password are counted by one octet; the stack takes 63 characters. */
#define PPP_CREDENTIAL_MAX 63
/* Protocol, information field and FCS of the longest frame, each octet escaped, and two flags. */
#define PPP_FRAME_MAX (2 * (4 + PPP_MRU + 2) + 2)

typedef struct PppServer PppServer;
typedef struct PppServerOps PppServerOps;

struct PppServerOps {
    void (*transmit)(void *opaque, const uint8_t *data, size_t size);
    /*
     * IPCP needs the addresses of the network the TE logs in to with @user and @password: answer with
     * ppp_server_set_network() or ppp_server_close().
     */
    void (*open_network)(void *opaque, const char *user, const char *password);
    void (*receive_packet)(void *opaque, const uint8_t *packet, size_t length);
    /* The link has terminated. */
    void (*closed)(void *opaque);
};

enum PppPhase {
    PPP_PHASE_DEAD,
    PPP_PHASE_ESTABLISH,
    PPP_PHASE_AUTHENTICATE,
    PPP_PHASE_NETWORK,
    PPP_PHASE_TERMINATE,
};

/*
 * PppServer: the modem end of a PPP link (RFC 1661) over HDLC-like framing (RFC 1662). It asks the TE for PAP
 * (RFC 1334) and gives the TE the address and DNS servers of the network with IPCP (RFC 1332, RFC 1877).
 * @rx: the frame being received, unescaped.
 * @tx_accm: the Async-Control-Character-Map the TE asked for, used once LCP is open.
 * @tx_mru: the Maximum-Receive-Unit of the TE, the longest packet the modem sends it.
 * @is_lcp_acked, @is_lcp_peer_acked: our and the TE's LCP Configure-Request are acknowledged.
 * @is_auth_requested, @is_accm_requested, @is_magic_requested: the options our LCP Configure-Request carries.
 * @is_ipcp_acked, @is_ipcp_peer_acked: our and the TE's IPCP Configure-Request are acknowledged.
 * @ipcp_request: the TE's IPCP Configure-Request that waits for the network.
 * @restarts: the Configure-Requests or Terminate-Requests left before the link gives up.
 * @lcp_id, @ipcp_id: the identifiers of our last LCP and IPCP Configure-Request; @id counts the other packets.
 * @is_address_requested: our IPCP Configure-Request names our address, until the TE refuses it.
 */
struct PppServer {
    const PppServerOps *ops;
    void *opaque;
    QEMUTimer *timer;
    enum PppPhase phase;

    uint8_t rx[4 + PPP_MRU + 2];
    size_t rx_length;
    bool is_escaped;
    bool is_rx_overrun;
    uint32_t tx_accm;
    uint16_t tx_mru;

    uint8_t id;
    uint8_t lcp_id;
    uint8_t ipcp_id;
    uint8_t restarts;
    bool is_lcp_acked;
    bool is_lcp_peer_acked;
    bool is_auth_requested;
    bool is_accm_requested;
    bool is_magic_requested;

    char user[PPP_CREDENTIAL_MAX + 1];
    char password[PPP_CREDENTIAL_MAX + 1];

    bool is_address_requested;
    bool is_ipcp_acked;
    bool is_ipcp_peer_acked;
    bool is_network_requested;
    bool has_network;
    uint8_t address[PPP_IPV4_BYTES];
    uint8_t dns[PPP_DNS_SERVERS][PPP_IPV4_BYTES];
    uint8_t ipcp_request[PPP_MRU];
    size_t ipcp_request_length;
};

void ppp_server_init(PppServer *ppp, const PppServerOps *ops, void *opaque);
void ppp_server_finalize(PppServer *ppp);
void ppp_server_start(PppServer *ppp);
void ppp_server_stop(PppServer *ppp);
void ppp_server_close(PppServer *ppp);
void ppp_server_receive(PppServer *ppp, const uint8_t *data, size_t size);
void ppp_server_set_network(
    PppServer *ppp,
    const uint8_t address[PPP_IPV4_BYTES],
    const uint8_t dns[PPP_DNS_SERVERS][PPP_IPV4_BYTES]
);
void ppp_server_send_packet(PppServer *ppp, const uint8_t *packet, size_t length);
