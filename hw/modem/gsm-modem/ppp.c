/* SPDX-License-Identifier: GPL-2.0-or-later */
#include "qemu/osdep.h"
#include "qemu/bswap.h"
#include "qemu/crc-ccitt.h"

#include "hw/modem/ppp.h"

/* RFC 1662 sections 3.1, 4.2 and 7.1: flag, control escape, address and control fields, FCS, default ACCM. */
#define HDLC_FLAG 0x7E
#define HDLC_ESCAPE 0x7D
#define HDLC_ESCAPE_BIT 0x20
#define HDLC_ADDRESS 0xFF
#define HDLC_CONTROL 0x03
#define HDLC_FCS_INIT 0xFFFF
#define HDLC_FCS_GOOD 0xF0B8
#define HDLC_FCS_BYTES 2
#define HDLC_DEFAULT_ACCM 0xFFFFFFFFU
#define HDLC_CONTROL_CHARACTERS 0x20

/* RFC 1661 section 2: an odd first octet is a compressed one-octet protocol field. */
#define PPP_PROTOCOL_COMPRESSED 0x01

enum PppProtocol {
    PPP_PROTOCOL_IP = 0x0021,
    PPP_PROTOCOL_IPCP = 0x8021,
    PPP_PROTOCOL_LCP = 0xC021,
    PPP_PROTOCOL_PAP = 0xC023,
};

/* RFC 1661 section 5: the LCP packet codes; IPCP uses codes 1 to 7 (RFC 1332 section 2). */
enum PppCode {
    PPP_CONFIGURE_REQUEST = 1,
    PPP_CONFIGURE_ACK = 2,
    PPP_CONFIGURE_NAK = 3,
    PPP_CONFIGURE_REJECT = 4,
    PPP_TERMINATE_REQUEST = 5,
    PPP_TERMINATE_ACK = 6,
    PPP_CODE_REJECT = 7,
    PPP_PROTOCOL_REJECT = 8,
    PPP_ECHO_REQUEST = 9,
    PPP_ECHO_REPLY = 10,
    PPP_DISCARD_REQUEST = 11,
};

/* RFC 1661 section 6. */
enum LcpOption {
    LCP_MRU = 1,
    LCP_ACCM = 2,
    LCP_AUTHENTICATION = 3,
    LCP_MAGIC = 5,
    LCP_PFC = 7,
    LCP_ACFC = 8,
};

/* RFC 1332 section 3.3 and RFC 1877 section 1. */
enum IpcpOption {
    IPCP_ADDRESS = 3,
    IPCP_PRIMARY_DNS = 129,
    IPCP_SECONDARY_DNS = 131,
};

/* RFC 1334 section 2.2. */
enum PapCode {
    PAP_AUTHENTICATE_REQUEST = 1,
    PAP_AUTHENTICATE_ACK = 2,
};

#define PPP_HEADER_BYTES 4
#define PPP_OPTION_HEADER_BYTES 2
#define PPP_MAGIC_BYTES 4
#define PPP_OPTIONS_MAX 16
/* RFC 1661 section 4.6: Restart timer, Max-Terminate and Max-Configure. */
#define PPP_RESTART_NS (3 * NANOSECONDS_PER_SECOND)
#define PPP_MAX_TERMINATE 2
#define PPP_MAX_CONFIGURE 10
#define PPP_MAGIC 0x53583101U

/* The address the modem names for its end of the link; the TE gets the address of the PDP context. */
static const uint8_t PPP_SERVER_ADDRESS[PPP_IPV4_BYTES] = { 10, 64, 64, 64 };

typedef struct PppControl PppControl;

/* RFC 1661 section 5: a packet of LCP, IPCP or PAP. */
struct PppControl {
    uint8_t code;
    uint8_t id;
    const uint8_t *data;
    size_t length;
};

static void ppp_server_put_byte(uint8_t *frame, size_t *length, uint8_t byte, uint32_t accm) {
    bool is_control = byte < HDLC_CONTROL_CHARACTERS && (accm & BIT(byte));

    if (byte == HDLC_FLAG || byte == HDLC_ESCAPE || is_control) {
        frame[(*length)++] = HDLC_ESCAPE;
        byte ^= HDLC_ESCAPE_BIT;
    }
    frame[(*length)++] = byte;
}

/* RFC 1662 sections 3 and 7.1: the frame of @protocol; LCP packets go with the default ACCM. */
static void ppp_server_send(PppServer *ppp, uint16_t protocol, const uint8_t *info, size_t length) {
    uint8_t header[] = { HDLC_ADDRESS, HDLC_CONTROL, protocol >> 8, protocol & 0xFF };
    uint32_t accm = protocol == PPP_PROTOCOL_LCP ? HDLC_DEFAULT_ACCM : ppp->tx_accm;
    uint16_t fcs = crc_ccitt(crc_ccitt(HDLC_FCS_INIT, header, sizeof(header)), info, length) ^ HDLC_FCS_INIT;
    uint8_t frame[PPP_FRAME_MAX];
    size_t frame_length = 0;

    frame[frame_length++] = HDLC_FLAG;
    for (size_t i = 0; i < sizeof(header); i++)
        ppp_server_put_byte(frame, &frame_length, header[i], accm);
    for (size_t i = 0; i < length; i++)
        ppp_server_put_byte(frame, &frame_length, info[i], accm);
    ppp_server_put_byte(frame, &frame_length, fcs & 0xFF, accm);
    ppp_server_put_byte(frame, &frame_length, fcs >> 8, accm);
    frame[frame_length++] = HDLC_FLAG;
    ppp->ops->transmit(ppp->opaque, frame, frame_length);
}

static void ppp_server_send_control(
    PppServer *ppp,
    uint16_t protocol,
    uint8_t code,
    uint8_t id,
    const uint8_t *data,
    size_t length
) {
    uint8_t packet[PPP_MRU];

    length = MIN(length, sizeof(packet) - PPP_HEADER_BYTES);
    packet[0] = code;
    packet[1] = id;
    stw_be_p(&packet[2], PPP_HEADER_BYTES + length);
    memcpy(&packet[PPP_HEADER_BYTES], data, length);
    ppp_server_send(ppp, protocol, packet, PPP_HEADER_BYTES + length);
}

static void ppp_server_restart_timer(PppServer *ppp) {
    timer_mod(ppp->timer, qemu_clock_get_ns(QEMU_CLOCK_VIRTUAL) + PPP_RESTART_NS);
}

static void ppp_server_send_lcp_request(PppServer *ppp) {
    uint8_t options[PPP_OPTIONS_MAX];
    size_t length = 0;

    if (ppp->is_accm_requested) {
        options[length++] = LCP_ACCM;
        options[length++] = PPP_OPTION_HEADER_BYTES + sizeof(uint32_t);
        stl_be_p(&options[length], 0);
        length += sizeof(uint32_t);
    }
    if (ppp->is_auth_requested) {
        options[length++] = LCP_AUTHENTICATION;
        options[length++] = PPP_OPTION_HEADER_BYTES + sizeof(uint16_t);
        stw_be_p(&options[length], PPP_PROTOCOL_PAP);
        length += sizeof(uint16_t);
    }
    if (ppp->is_magic_requested) {
        options[length++] = LCP_MAGIC;
        options[length++] = PPP_OPTION_HEADER_BYTES + PPP_MAGIC_BYTES;
        stl_be_p(&options[length], PPP_MAGIC);
        length += PPP_MAGIC_BYTES;
    }
    ppp->is_lcp_acked = false;
    ppp_server_send_control(ppp, PPP_PROTOCOL_LCP, PPP_CONFIGURE_REQUEST, ++ppp->lcp_id, options, length);
}

static void ppp_server_send_ipcp_request(PppServer *ppp) {
    uint8_t request[PPP_OPTION_HEADER_BYTES + PPP_IPV4_BYTES] = {
        IPCP_ADDRESS, PPP_OPTION_HEADER_BYTES + PPP_IPV4_BYTES
    };
    size_t length = ppp->is_address_requested ? sizeof(request) : 0;

    memcpy(&request[PPP_OPTION_HEADER_BYTES], PPP_SERVER_ADDRESS, PPP_IPV4_BYTES);
    ppp->is_ipcp_acked = false;
    ppp_server_send_control(ppp, PPP_PROTOCOL_IPCP, PPP_CONFIGURE_REQUEST, ++ppp->ipcp_id, request, length);
}

static void ppp_server_finish(PppServer *ppp) {
    timer_del(ppp->timer);
    ppp->phase = PPP_PHASE_DEAD;
    ppp->ops->closed(ppp->opaque);
}

static bool ppp_server_is_network_open(const PppServer *ppp) {
    return ppp->phase == PPP_PHASE_NETWORK && ppp->is_ipcp_acked && ppp->is_ipcp_peer_acked;
}

/* RFC 1661 section 4.6: the restart timer repeats the unanswered request until its counter runs out. */
static void ppp_server_handle_timer(void *opaque) {
    PppServer *ppp = opaque;

    if (!ppp->restarts) {
        ppp_server_finish(ppp);
        return;
    }
    ppp->restarts--;
    switch (ppp->phase) {
        case PPP_PHASE_ESTABLISH:
            ppp_server_send_lcp_request(ppp);
            break;
        case PPP_PHASE_NETWORK:
            ppp_server_send_ipcp_request(ppp);
            break;
        case PPP_PHASE_TERMINATE:
            ppp_server_send_control(ppp, PPP_PROTOCOL_LCP, PPP_TERMINATE_REQUEST, ++ppp->id, NULL, 0);
            break;
        default:
            return;
    }
    ppp_server_restart_timer(ppp);
}

static void ppp_server_start_network(PppServer *ppp) {
    ppp->phase = PPP_PHASE_NETWORK;
    ppp->restarts = PPP_MAX_CONFIGURE;
    ppp->is_ipcp_peer_acked = false;
    ppp_server_send_ipcp_request(ppp);
    ppp_server_restart_timer(ppp);
}

/* RFC 1661 section 3.5: an open LCP leads to authentication, then to the network-layer protocol phase. */
static void ppp_server_check_lcp_open(PppServer *ppp) {
    if (ppp->phase != PPP_PHASE_ESTABLISH || !ppp->is_lcp_acked || !ppp->is_lcp_peer_acked)
        return;
    timer_del(ppp->timer);
    if (ppp->is_auth_requested) {
        ppp->phase = PPP_PHASE_AUTHENTICATE;
        return;
    }
    ppp_server_start_network(ppp);
}

static bool ppp_server_read_control(const uint8_t *packet, size_t length, PppControl *control) {
    if (length < PPP_HEADER_BYTES)
        return false;
    size_t packet_length = lduw_be_p(&packet[2]);
    if (packet_length < PPP_HEADER_BYTES || packet_length > length)
        return false;
    *control = (PppControl) {
        .code = packet[0], .id = packet[1], .data = &packet[PPP_HEADER_BYTES],
        .length = packet_length - PPP_HEADER_BYTES,
    };
    return true;
}

/* The length of the option at @offset of a Configure packet, 0 when it does not fit. */
static size_t ppp_option_length(const uint8_t *options, size_t length, size_t offset) {
    if (offset + PPP_OPTION_HEADER_BYTES > length)
        return 0;
    size_t option_length = options[offset + 1];
    if (option_length < PPP_OPTION_HEADER_BYTES || offset + option_length > length)
        return 0;
    return option_length;
}

static void ppp_server_restart_link(PppServer *ppp) {
    ppp->phase = PPP_PHASE_ESTABLISH;
    ppp->restarts = PPP_MAX_CONFIGURE;
    ppp->is_lcp_peer_acked = false;
    ppp->is_ipcp_acked = false;
    ppp->is_ipcp_peer_acked = false;
    ppp_server_send_lcp_request(ppp);
    ppp_server_restart_timer(ppp);
}

/*
 * RFC 1661 sections 5.1 to 5.4 and 6: the TE may set MRU, ACCM, Magic-Number and the compression of the protocol,
 * address and control fields; the modem does not authenticate itself and rejects every other option.
 */
static void ppp_server_handle_lcp_request(PppServer *ppp, const PppControl *request) {
    uint8_t rejected[PPP_MRU];
    size_t rejected_length = 0;
    uint32_t accm = HDLC_DEFAULT_ACCM;
    uint16_t mru = PPP_MRU;

    if (ppp->phase == PPP_PHASE_TERMINATE)
        return;
    for (size_t offset = 0; offset < request->length;) {
        size_t option_length = ppp_option_length(request->data, request->length, offset);
        if (!option_length)
            return;
        const uint8_t *option = &request->data[offset];
        bool is_accepted;
        switch (option[0]) {
            case LCP_MRU:
                is_accepted = option_length == PPP_OPTION_HEADER_BYTES + sizeof(uint16_t);
                if (is_accepted)
                    mru = MIN(lduw_be_p(&option[PPP_OPTION_HEADER_BYTES]), PPP_MRU);
                break;
            case LCP_ACCM:
                is_accepted = option_length == PPP_OPTION_HEADER_BYTES + sizeof(uint32_t);
                if (is_accepted)
                    accm = ldl_be_p(&option[PPP_OPTION_HEADER_BYTES]);
                break;
            case LCP_MAGIC:
                is_accepted = option_length == PPP_OPTION_HEADER_BYTES + PPP_MAGIC_BYTES;
                break;
            case LCP_PFC:
            case LCP_ACFC:
                is_accepted = option_length == PPP_OPTION_HEADER_BYTES;
                break;
            default:
                is_accepted = false;
                break;
        }
        if (!is_accepted) {
            memcpy(&rejected[rejected_length], option, option_length);
            rejected_length += option_length;
        }
        offset += option_length;
    }
    if (ppp->phase != PPP_PHASE_ESTABLISH)
        ppp_server_restart_link(ppp);
    if (rejected_length) {
        ppp->is_lcp_peer_acked = false;
        ppp_server_send_control(ppp, PPP_PROTOCOL_LCP, PPP_CONFIGURE_REJECT, request->id, rejected, rejected_length);
        return;
    }
    ppp_server_send_control(ppp, PPP_PROTOCOL_LCP, PPP_CONFIGURE_ACK, request->id, request->data, request->length);
    ppp->tx_accm = accm;
    ppp->tx_mru = mru;
    ppp->is_lcp_peer_acked = true;
    ppp_server_check_lcp_open(ppp);
}

/*
 * RFC 1661 sections 5.3 and 5.4: an option the TE refuses is left out of the next request. Section 4.1: an answer
 * to our request restarts the count of requests.
 */
static void ppp_server_handle_lcp_refusal(PppServer *ppp, const PppControl *refusal) {
    ppp->restarts = PPP_MAX_CONFIGURE;
    for (size_t offset = 0; offset < refusal->length;) {
        size_t option_length = ppp_option_length(refusal->data, refusal->length, offset);
        if (!option_length)
            return;
        switch (refusal->data[offset]) {
            case LCP_ACCM:
                ppp->is_accm_requested = false;
                break;
            case LCP_AUTHENTICATION:
                ppp->is_auth_requested = false;
                break;
            case LCP_MAGIC:
                ppp->is_magic_requested = false;
                break;
        }
        offset += option_length;
    }
    ppp_server_send_lcp_request(ppp);
    ppp_server_restart_timer(ppp);
}

static void ppp_server_handle_lcp(PppServer *ppp, const PppControl *control) {
    bool is_open = ppp->phase == PPP_PHASE_AUTHENTICATE || ppp->phase == PPP_PHASE_NETWORK;
    bool is_answer = control->id == ppp->lcp_id && ppp->phase == PPP_PHASE_ESTABLISH;

    switch (control->code) {
        case PPP_CONFIGURE_REQUEST:
            ppp_server_handle_lcp_request(ppp, control);
            break;
        case PPP_CONFIGURE_ACK:
            if (is_answer) {
                ppp->is_lcp_acked = true;
                ppp->restarts = PPP_MAX_CONFIGURE;
                ppp_server_check_lcp_open(ppp);
            }
            break;
        case PPP_CONFIGURE_NAK:
        case PPP_CONFIGURE_REJECT:
            if (is_answer)
                ppp_server_handle_lcp_refusal(ppp, control);
            break;
        case PPP_TERMINATE_REQUEST:
            ppp_server_send_control(ppp, PPP_PROTOCOL_LCP, PPP_TERMINATE_ACK, control->id, NULL, 0);
            ppp_server_finish(ppp);
            break;
        case PPP_TERMINATE_ACK:
            if (ppp->phase == PPP_PHASE_TERMINATE)
                ppp_server_finish(ppp);
            break;
        case PPP_ECHO_REQUEST: {
            uint8_t reply[PPP_MRU];
            if (!is_open || control->length < PPP_MAGIC_BYTES)
                break;
            size_t length = MIN(control->length, sizeof(reply) - PPP_HEADER_BYTES);
            memcpy(reply, control->data, length);
            stl_be_p(reply, ppp->is_magic_requested ? PPP_MAGIC : 0);
            ppp_server_send_control(ppp, PPP_PROTOCOL_LCP, PPP_ECHO_REPLY, control->id, reply, length);
            break;
        }
        case PPP_ECHO_REPLY:
        case PPP_DISCARD_REQUEST:
        case PPP_CODE_REJECT:
        case PPP_PROTOCOL_REJECT:
            break;
        default:
            ppp_server_send_control(ppp, PPP_PROTOCOL_LCP, PPP_CODE_REJECT, ++ppp->id, control->data - PPP_HEADER_BYTES,
                PPP_HEADER_BYTES + control->length);
            break;
    }
}

static void ppp_copy_credential(char *text, const uint8_t *value, size_t length) {
    length = MIN(length, PPP_CREDENTIAL_MAX);
    memcpy(text, value, length);
    text[length] = '\0';
}

/* RFC 1334 section 2.2: the Peer-ID and Password go to the network with the PDP context; any pair is accepted. */
static void ppp_server_handle_pap(PppServer *ppp, const PppControl *control) {
    static const uint8_t ack[] = { 0 };
    bool is_authenticating = ppp->phase == PPP_PHASE_AUTHENTICATE || ppp->phase == PPP_PHASE_NETWORK;

    if (control->code != PAP_AUTHENTICATE_REQUEST || !is_authenticating || control->length < 1)
        return;
    size_t user_length = control->data[0];
    if (1 + user_length + 1 > control->length)
        return;
    size_t password_length = control->data[1 + user_length];
    if (1 + user_length + 1 + password_length > control->length)
        return;
    ppp_copy_credential(ppp->user, &control->data[1], user_length);
    ppp_copy_credential(ppp->password, &control->data[1 + user_length + 1], password_length);
    ppp_server_send_control(ppp, PPP_PROTOCOL_PAP, PAP_AUTHENTICATE_ACK, control->id, ack, sizeof(ack));
    if (ppp->phase == PPP_PHASE_AUTHENTICATE)
        ppp_server_start_network(ppp);
}

static bool ppp_is_zero_address(const uint8_t address[PPP_IPV4_BYTES]) {
    static const uint8_t zero[PPP_IPV4_BYTES];
    return memcmp(address, zero, PPP_IPV4_BYTES) == 0;
}

/*
 * RFC 1332 section 3.3 and RFC 1877 section 1: the TE gets the address and the DNS servers of the PDP context by
 * Configure-Nak; a DNS server the network did not give and every other option are rejected.
 */
static void ppp_server_answer_ipcp_request(PppServer *ppp) {
    PppControl request;
    uint8_t naked[PPP_MRU];
    uint8_t rejected[PPP_MRU];
    size_t naked_length = 0;
    size_t rejected_length = 0;

    if (!ppp_server_read_control(ppp->ipcp_request, ppp->ipcp_request_length, &request))
        return;
    for (size_t offset = 0; offset < request.length;) {
        size_t option_length = ppp_option_length(request.data, request.length, offset);
        if (!option_length)
            return;
        const uint8_t *option = &request.data[offset];
        const uint8_t *value = NULL;
        switch (option[0]) {
            case IPCP_ADDRESS:
                value = ppp->address;
                break;
            case IPCP_PRIMARY_DNS:
                value = ppp->dns[0];
                break;
            case IPCP_SECONDARY_DNS:
                value = ppp->dns[1];
                break;
        }
        bool is_address = option_length == PPP_OPTION_HEADER_BYTES + PPP_IPV4_BYTES;
        if (!value || !is_address || ppp_is_zero_address(value)) {
            memcpy(&rejected[rejected_length], option, option_length);
            rejected_length += option_length;
        } else if (memcmp(&option[PPP_OPTION_HEADER_BYTES], value, PPP_IPV4_BYTES) != 0) {
            naked[naked_length++] = option[0];
            naked[naked_length++] = option_length;
            memcpy(&naked[naked_length], value, PPP_IPV4_BYTES);
            naked_length += PPP_IPV4_BYTES;
        }
        offset += option_length;
    }
    ppp->ipcp_request_length = 0;
    if (rejected_length) {
        ppp_server_send_control(ppp, PPP_PROTOCOL_IPCP, PPP_CONFIGURE_REJECT, request.id, rejected, rejected_length);
    } else if (naked_length) {
        ppp_server_send_control(ppp, PPP_PROTOCOL_IPCP, PPP_CONFIGURE_NAK, request.id, naked, naked_length);
    } else {
        ppp_server_send_control(ppp, PPP_PROTOCOL_IPCP, PPP_CONFIGURE_ACK, request.id, request.data, request.length);
        ppp->is_ipcp_peer_acked = true;
        if (ppp_server_is_network_open(ppp))
            timer_del(ppp->timer);
    }
}

/*
 * The first IPCP Configure-Request of the TE opens the network; the request waits for its addresses. A TE that
 * refuses our address gets requests without it (RFC 1332 section 3.3). RFC 1661 section 4.1: a request on the open
 * network renegotiates, with our request sent again; an answer to our request restarts the count of requests.
 */
static void ppp_server_handle_ipcp(PppServer *ppp, const uint8_t *packet, const PppControl *control) {
    switch (control->code) {
        case PPP_CONFIGURE_REQUEST:
            if (ppp_server_is_network_open(ppp)) {
                ppp->is_ipcp_acked = false;
                ppp->restarts = PPP_MAX_CONFIGURE;
                ppp_server_send_ipcp_request(ppp);
                ppp_server_restart_timer(ppp);
            }
            memcpy(ppp->ipcp_request, packet, PPP_HEADER_BYTES + control->length);
            ppp->ipcp_request_length = PPP_HEADER_BYTES + control->length;
            ppp->is_ipcp_peer_acked = false;
            if (ppp->has_network) {
                ppp_server_answer_ipcp_request(ppp);
            } else if (!ppp->is_network_requested) {
                ppp->is_network_requested = true;
                ppp->ops->open_network(ppp->opaque, ppp->user, ppp->password);
            }
            break;
        case PPP_CONFIGURE_ACK:
            if (control->id == ppp->ipcp_id) {
                ppp->is_ipcp_acked = true;
                ppp->restarts = PPP_MAX_CONFIGURE;
                if (ppp_server_is_network_open(ppp))
                    timer_del(ppp->timer);
            }
            break;
        case PPP_CONFIGURE_NAK:
        case PPP_CONFIGURE_REJECT:
            if (control->id == ppp->ipcp_id) {
                ppp->restarts = PPP_MAX_CONFIGURE;
                ppp->is_address_requested = false;
                ppp_server_send_ipcp_request(ppp);
            }
            break;
        case PPP_TERMINATE_REQUEST:
            ppp_server_send_control(ppp, PPP_PROTOCOL_IPCP, PPP_TERMINATE_ACK, control->id, NULL, 0);
            ppp->is_ipcp_peer_acked = false;
            break;
        default:
            break;
    }
}

/* RFC 1661 section 5.7: a protocol the modem does not speak is rejected once LCP is open. */
static void ppp_server_reject_protocol(PppServer *ppp, uint16_t protocol, const uint8_t *info, size_t length) {
    uint8_t rejected[PPP_MRU];

    length = MIN(length, sizeof(rejected) - PPP_HEADER_BYTES - sizeof(uint16_t));
    stw_be_p(rejected, protocol);
    memcpy(&rejected[sizeof(uint16_t)], info, length);
    ppp_server_send_control(ppp, PPP_PROTOCOL_LCP, PPP_PROTOCOL_REJECT, ++ppp->id, rejected,
        sizeof(uint16_t) + length);
}

static void ppp_server_handle_packet(PppServer *ppp, uint16_t protocol, const uint8_t *info, size_t length) {
    PppControl control;

    switch (protocol) {
        case PPP_PROTOCOL_LCP:
            if (ppp_server_read_control(info, length, &control))
                ppp_server_handle_lcp(ppp, &control);
            break;
        case PPP_PROTOCOL_PAP:
            if (ppp_server_read_control(info, length, &control))
                ppp_server_handle_pap(ppp, &control);
            break;
        case PPP_PROTOCOL_IPCP:
            if (ppp->phase == PPP_PHASE_NETWORK && length <= sizeof(ppp->ipcp_request) &&
                ppp_server_read_control(info, length, &control)) {
                ppp_server_handle_ipcp(ppp, info, &control);
            }
            break;
        case PPP_PROTOCOL_IP:
            if (ppp_server_is_network_open(ppp))
                ppp->ops->receive_packet(ppp->opaque, info, length);
            break;
        default:
            if (ppp->phase == PPP_PHASE_AUTHENTICATE || ppp->phase == PPP_PHASE_NETWORK)
                ppp_server_reject_protocol(ppp, protocol, info, length);
            break;
    }
}

/* RFC 1662 sections 3.1 and 6: the FCS, then the address, control and protocol fields, any of them compressed. */
static void ppp_server_handle_frame(PppServer *ppp) {
    const uint8_t *frame = ppp->rx;
    size_t length = ppp->rx_length;
    size_t offset = 0;

    if (length <= HDLC_FCS_BYTES || crc_ccitt(HDLC_FCS_INIT, frame, length) != HDLC_FCS_GOOD)
        return;
    length -= HDLC_FCS_BYTES;
    if (length >= 2 && frame[0] == HDLC_ADDRESS && frame[1] == HDLC_CONTROL)
        offset = 2;
    if (offset >= length)
        return;
    uint16_t protocol = frame[offset++];
    if (!(protocol & PPP_PROTOCOL_COMPRESSED)) {
        if (offset >= length)
            return;
        protocol = (protocol << 8) | frame[offset++];
    }
    ppp_server_handle_packet(ppp, protocol, &frame[offset], length - offset);
}

/* RFC 1662 section 4.2: control characters of the receive ACCM that arrive unescaped were added on the way. */
void ppp_server_receive(PppServer *ppp, const uint8_t *data, size_t size) {
    for (size_t i = 0; i < size && ppp->phase != PPP_PHASE_DEAD; i++) {
        uint8_t byte = data[i];
        bool is_default_accm = !ppp->is_lcp_acked || !ppp->is_accm_requested;

        if (byte == HDLC_FLAG) {
            if (ppp->rx_length && !ppp->is_rx_overrun && !ppp->is_escaped)
                ppp_server_handle_frame(ppp);
            ppp->rx_length = 0;
            ppp->is_escaped = false;
            ppp->is_rx_overrun = false;
            continue;
        }
        if (byte < HDLC_CONTROL_CHARACTERS && is_default_accm)
            continue;
        if (byte == HDLC_ESCAPE) {
            ppp->is_escaped = true;
            continue;
        }
        if (ppp->is_escaped) {
            byte ^= HDLC_ESCAPE_BIT;
            ppp->is_escaped = false;
        }
        if (ppp->rx_length == sizeof(ppp->rx)) {
            ppp->is_rx_overrun = true;
            continue;
        }
        ppp->rx[ppp->rx_length++] = byte;
    }
}

void ppp_server_set_network(
    PppServer *ppp,
    const uint8_t address[PPP_IPV4_BYTES],
    const uint8_t dns[PPP_DNS_SERVERS][PPP_IPV4_BYTES]
) {
    memcpy(ppp->address, address, PPP_IPV4_BYTES);
    memcpy(ppp->dns, dns, sizeof(ppp->dns));
    ppp->has_network = true;
    if (ppp->ipcp_request_length)
        ppp_server_answer_ipcp_request(ppp);
}

/* RFC 1661 section 6.1: a packet longer than the MRU of the TE does not go to it. */
void ppp_server_send_packet(PppServer *ppp, const uint8_t *packet, size_t length) {
    if (ppp_server_is_network_open(ppp) && length <= ppp->tx_mru)
        ppp_server_send(ppp, PPP_PROTOCOL_IP, packet, length);
}

/* The modem sends its first Configure-Request once the timer runs, after the CONNECT result code. */
void ppp_server_start(PppServer *ppp) {
    timer_del(ppp->timer);
    *ppp = (PppServer) {
        .ops = ppp->ops, .opaque = ppp->opaque, .timer = ppp->timer, .phase = PPP_PHASE_ESTABLISH,
        .tx_accm = HDLC_DEFAULT_ACCM, .tx_mru = PPP_MRU, .restarts = PPP_MAX_CONFIGURE + 1, .is_auth_requested = true,
        .is_accm_requested = true, .is_magic_requested = true, .is_address_requested = true,
    };
    timer_mod(ppp->timer, qemu_clock_get_ns(QEMU_CLOCK_VIRTUAL));
}

/* RFC 1661 section 5.5: the modem ends the link with Terminate-Request. */
void ppp_server_close(PppServer *ppp) {
    if (ppp->phase == PPP_PHASE_DEAD || ppp->phase == PPP_PHASE_TERMINATE)
        return;
    ppp->phase = PPP_PHASE_TERMINATE;
    ppp->restarts = PPP_MAX_TERMINATE;
    ppp_server_send_control(ppp, PPP_PROTOCOL_LCP, PPP_TERMINATE_REQUEST, ++ppp->id, NULL, 0);
    ppp_server_restart_timer(ppp);
}

void ppp_server_stop(PppServer *ppp) {
    timer_del(ppp->timer);
    ppp->phase = PPP_PHASE_DEAD;
}

void ppp_server_init(PppServer *ppp, const PppServerOps *ops, void *opaque) {
    *ppp = (PppServer) { .ops = ops, .opaque = opaque, .phase = PPP_PHASE_DEAD };
    ppp->timer = timer_new_ns(QEMU_CLOCK_VIRTUAL, ppp_server_handle_timer, ppp);
}

void ppp_server_finalize(PppServer *ppp) {
    timer_free(ppp->timer);
}
