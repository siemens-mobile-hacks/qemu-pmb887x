/* SPDX-License-Identifier: GPL-2.0-or-later */
#include "qemu/osdep.h"
#include "qemu/bswap.h"
#include "hw/gsm/ms/ms.h"

/* 24.008 Table 10.4a: the SM messages. */
enum SmMessage {
    SM_ACTIVATE_PDP_REQUEST = 0x41,
    SM_ACTIVATE_PDP_ACCEPT = 0x42,
    SM_ACTIVATE_PDP_REJECT = 0x43,
    SM_DEACTIVATE_PDP_REQUEST = 0x46,
    SM_DEACTIVATE_PDP_ACCEPT = 0x47,
};

/* 24.007 11.2.3.1.3: the transaction identifier; the side that did not start the transaction sends TI flag 1. */
#define SM_TI_SHIFT 4
#define SM_TI_MASK 0x07
#define SM_TI_FLAG 0x80

/* 24.008 Tables 9.5.1 and 9.5.2: the optional IEs of Activate PDP Context Request and Accept. */
enum SmIei {
    SM_IEI_PCO = 0x27,
    SM_IEI_APN = 0x28,
    SM_IEI_PDP_ADDRESS = 0x2B,
};

/* 24.008 10.5.6.5, 10.5.6.4 and 10.5.6.6: QoS asking for the subscribed values, a dynamic IPv4 address, APN. */
static const uint8_t SM_QOS_SUBSCRIBED[] = { 0x00, 0x00, 0x00 };
static const uint8_t SM_PDP_ADDRESS_IPV4[] = { 0x01, 0x21 };
#define SM_IEI_TYPE1 0x80
#define SM_ACCEPT_LLC_SAPI 2
#define SM_ACCEPT_QOS 3
#define SM_LLC_SAPI_MASK 0x0F
#define SM_CREDENTIAL_MAX 63
/* 23.003 9.1: an APN takes at most 100 octets, a label at most 63. */
#define SM_APN_MAX 100
#define SM_APN_LABEL_MAX 63
#define SM_PDP_ADDRESS_VALUE 2
#define SM_DEACTIVATION_REGULAR 36
/* 24.008 10.5.6.9 and 44.065 7.2: user data goes on LLC SAPI 3, 5, 9 or 11, NSAPIs 5 to 15 carry PDP contexts. */
#define SM_NSAPI_MIN 5
static const uint8_t SM_DATA_SAPIS[] = { 3, 5, 9, 11 };

/* 24.008 10.5.6.3: protocol configuration options carrying PPP packets: PAP and IPCP asking for DNS servers. */
#define PCO_PPP 0x80
#define PCO_ITEM_HEADER_BYTES 3
#define PPP_HEADER_BYTES 4
#define IPCP_DNS_OPTION_BYTES 6

typedef struct PcoPppItem PcoPppItem;

/* A PCO item with its protocol and length, holding a PPP packet with its code, identifier and length (RFC 1661 5). */
struct QEMU_PACKED PcoPppItem {
    uint16_t protocol;
    uint8_t length;
    uint8_t code;
    uint8_t identifier;
    uint16_t ppp_length;
};

_Static_assert(sizeof(PcoPppItem) == PCO_ITEM_HEADER_BYTES + PPP_HEADER_BYTES, "PCO PPP item layout");

enum PcoProtocol {
    PCO_IPCP = 0x8021,
    PCO_PAP = 0xC023,
};

/* RFC 1661 section 5: the codes of the IPCP items. */
enum PcoIpcpCode {
    PCO_CONFIGURE_REQUEST = 1,
    PCO_CONFIGURE_ACK = 2,
    PCO_CONFIGURE_NAK = 3,
};

/* RFC 1334 section 2.2. */
enum PcoPapCode {
    PCO_AUTHENTICATE_REQUEST = 1,
};

/* RFC 1877 section 1. */
enum IpcpDnsOption {
    IPCP_PRIMARY_DNS = 0x81,
    IPCP_SECONDARY_DNS = 0x83,
};

/* 24.008 6.1.3.1.5 and 6.1.3.4.1: T3380 repeats an activation every 30 s, T3390 a deactivation every 8 s. */
#define T3380_NS (30 * NANOSECONDS_PER_SECOND)
#define T3390_NS (8 * NANOSECONDS_PER_SECOND)
#define SM_MAX_ATTEMPTS 5

GSMMsPdpContext *gsm_ms_sm_find_context(GSMMs *ms, uint8_t nsapi) {
    for (size_t i = 0; i < GSM_MS_SM_CONTEXTS; i++) {
        GSMMsPdpContext *context = &ms->sm.contexts[i];
        if (context->state != GSM_MS_PDP_INACTIVE && context->nsapi == nsapi)
            return context;
    }
    return NULL;
}

static void gsm_ms_sm_report(GSMMs *ms, const GSMMsPdpContext *context) {
    bool is_active = context->state == GSM_MS_PDP_ACTIVE;

    ms->ops->pdp_context(ms->opaque, context->nsapi, is_active, context->address, context->dns);
}

/* 23.003 9.1: the labels of an APN, each after its length. */
static size_t gsm_ms_sm_put_apn(const char *apn, uint8_t *data) {
    size_t length = 0;

    while (*apn) {
        size_t label = strcspn(apn, ".");
        data[length++] = label;
        memcpy(&data[length], apn, label);
        length += label;
        apn += label + (apn[label] == '.');
    }
    return length;
}

static size_t gsm_ms_sm_put_ppp(uint8_t *data, uint16_t protocol, uint8_t code, const uint8_t *body, size_t length) {
    PcoPppItem *item = (PcoPppItem *) data;

    stw_be_p(&item->protocol, protocol);
    item->length = PPP_HEADER_BYTES + length;
    item->code = code;
    item->identifier = 0;
    stw_be_p(&item->ppp_length, PPP_HEADER_BYTES + length);
    memcpy(&data[sizeof(*item)], body, length);
    return sizeof(*item) + length;
}

/* RFC 1334 2.2.1 and RFC 1877 1: PAP with the credentials, IPCP asking for both DNS servers. */
static size_t gsm_ms_sm_put_pco(const char *user, const char *password, uint8_t *data) {
    static const uint8_t dns_request[] = {
        IPCP_PRIMARY_DNS, IPCP_DNS_OPTION_BYTES, 0, 0, 0, 0, IPCP_SECONDARY_DNS, IPCP_DNS_OPTION_BYTES, 0, 0, 0, 0
    };
    size_t length = 0;

    data[length++] = PCO_PPP;
    if (*user || *password) {
        uint8_t pap[2 + 2 * SM_CREDENTIAL_MAX];
        size_t pap_length = 0;
        pap[pap_length++] = strlen(user);
        memcpy(&pap[pap_length], user, strlen(user));
        pap_length += strlen(user);
        pap[pap_length++] = strlen(password);
        memcpy(&pap[pap_length], password, strlen(password));
        pap_length += strlen(password);
        length += gsm_ms_sm_put_ppp(&data[length], PCO_PAP, PCO_AUTHENTICATE_REQUEST, pap, pap_length);
    }
    length += gsm_ms_sm_put_ppp(&data[length], PCO_IPCP, PCO_CONFIGURE_REQUEST, dns_request, sizeof(dns_request));
    return length;
}

static bool gsm_ms_sm_is_data_sapi(uint8_t sapi) {
    for (size_t i = 0; i < ARRAY_SIZE(SM_DATA_SAPIS); i++) {
        if (SM_DATA_SAPIS[i] == sapi)
            return true;
    }
    return false;
}

static bool gsm_ms_sm_is_waiting(const GSMMsPdpContext *context) {
    return context->state == GSM_MS_PDP_ACTIVATING || context->state == GSM_MS_PDP_DEACTIVATING;
}

static void gsm_ms_sm_update_timer(GSMMs *ms) {
    bool has_deadline = false;
    int64_t deadline_ns = 0;

    for (size_t i = 0; i < GSM_MS_SM_CONTEXTS; i++) {
        const GSMMsPdpContext *context = &ms->sm.contexts[i];
        if (!gsm_ms_sm_is_waiting(context))
            continue;
        if (!has_deadline || context->deadline_ns < deadline_ns)
            deadline_ns = context->deadline_ns;
        has_deadline = true;
    }
    if (has_deadline) {
        timer_mod(ms->sm.timer, deadline_ns);
    } else {
        timer_del(ms->sm.timer);
    }
}

static void gsm_ms_sm_send_request(GSMMs *ms, GSMMsPdpContext *context) {
    bool is_activation = context->state == GSM_MS_PDP_ACTIVATING;

    context->attempts++;
    context->deadline_ns = qemu_clock_get_ns(QEMU_CLOCK_VIRTUAL) + (is_activation ? T3380_NS : T3390_NS);
    gsm_ms_sm_update_timer(ms);
    DEBUG_LOG(&ms->dbg, "SM: %s PDP context %u\n", is_activation ? "activate" : "deactivate", context->nsapi);
    gsm_ms_llc_send(ms, GSM_MS_LLC_SAPI_GMM, context->request, context->request_length, true);
}

/* 23.003 9.1: the APN fits in 100 octets with its length octets, each label in 63. */
static bool gsm_ms_sm_is_apn_valid(const char *apn) {
    if (strlen(apn) + 1 > SM_APN_MAX)
        return false;
    for (const char *label = apn; *label;) {
        size_t label_length = strcspn(label, ".");
        if (label_length == 0 || label_length > SM_APN_LABEL_MAX)
            return false;
        label += label_length + (label[label_length] == '.');
    }
    return true;
}

/* 24.008 9.5.1: Activate PDP Context Request for a dynamic IPv4 address. */
bool gsm_ms_pdp_activate(GSMMs *ms, uint8_t nsapi, const char *apn, const char *user, const char *password) {
    GSMMsPdpContext *context = NULL;

    if (ms->gmm.state != GSM_MS_GMM_REGISTERED || gsm_ms_sm_find_context(ms, nsapi))
        return false;
    if (nsapi < SM_NSAPI_MIN || nsapi >= GSM_MS_SNDCP_NSAPIS)
        return false;
    if (!gsm_ms_sm_is_apn_valid(apn))
        return false;
    if (strlen(user) > SM_CREDENTIAL_MAX || strlen(password) > SM_CREDENTIAL_MAX)
        return false;
    for (size_t i = 0; i < GSM_MS_SM_CONTEXTS && !context; i++) {
        if (ms->sm.contexts[i].state == GSM_MS_PDP_INACTIVE)
            context = &ms->sm.contexts[i];
    }
    if (!context)
        return false;

    uint8_t *request = context->request;
    size_t length = 0;
    *context = (GSMMsPdpContext) {
        .state = GSM_MS_PDP_ACTIVATING,
        .nsapi = nsapi,
        .ti = context - ms->sm.contexts,
        .llc_sapi = GSM_MS_LLC_SAPI_DATA,
    };
    request[length++] = (context->ti << SM_TI_SHIFT) | GSM48_PD_SM;
    request[length++] = SM_ACTIVATE_PDP_REQUEST;
    request[length++] = nsapi;
    request[length++] = context->llc_sapi;
    request[length++] = sizeof(SM_QOS_SUBSCRIBED);
    memcpy(&request[length], SM_QOS_SUBSCRIBED, sizeof(SM_QOS_SUBSCRIBED));
    length += sizeof(SM_QOS_SUBSCRIBED);
    request[length++] = sizeof(SM_PDP_ADDRESS_IPV4);
    memcpy(&request[length], SM_PDP_ADDRESS_IPV4, sizeof(SM_PDP_ADDRESS_IPV4));
    length += sizeof(SM_PDP_ADDRESS_IPV4);
    if (*apn) {
        request[length++] = SM_IEI_APN;
        request[length] = gsm_ms_sm_put_apn(apn, &request[length + 1]);
        length += 1 + request[length];
    }
    request[length++] = SM_IEI_PCO;
    request[length] = gsm_ms_sm_put_pco(user, password, &request[length + 1]);
    length += 1 + request[length];
    context->request_length = length;
    gsm_ms_sm_send_request(ms, context);
    return true;
}

/*
 * 24.008 6.1.3.4.1: the mobile deactivates a context with cause 36; T3390 repeats the request, and the context
 * with its NSAPI and TI ends with Deactivate Accept or after the fifth request.
 */
void gsm_ms_pdp_deactivate(GSMMs *ms, uint8_t nsapi) {
    GSMMsPdpContext *context = gsm_ms_sm_find_context(ms, nsapi);

    if (!context || context->state == GSM_MS_PDP_DEACTIVATING)
        return;
    context->request[0] = (context->ti << SM_TI_SHIFT) | GSM48_PD_SM;
    context->request[1] = SM_DEACTIVATE_PDP_REQUEST;
    context->request[2] = SM_DEACTIVATION_REGULAR;
    context->request_length = 3;
    context->state = GSM_MS_PDP_DEACTIVATING;
    context->attempts = 0;
    gsm_ms_sm_send_request(ms, context);
}

/* RFC 1877 1.1 and 1.3: the DNS servers of an IPCP Configure-Ack or Configure-Nak in the PCO of the network. */
static void gsm_ms_sm_read_pco(GSMMsPdpContext *context, const uint8_t *pco, size_t length) {
    for (size_t offset = 1; offset + PCO_ITEM_HEADER_BYTES <= length;) {
        uint16_t protocol = lduw_be_p(&pco[offset]);
        size_t item_length = pco[offset + 2];
        const uint8_t *item = &pco[offset + PCO_ITEM_HEADER_BYTES];
        offset += PCO_ITEM_HEADER_BYTES + item_length;
        if (offset > length || protocol != PCO_IPCP || item_length < PPP_HEADER_BYTES)
            continue;
        if (item[0] != PCO_CONFIGURE_ACK && item[0] != PCO_CONFIGURE_NAK)
            continue;
        for (size_t option = PPP_HEADER_BYTES; option + IPCP_DNS_OPTION_BYTES <= item_length;) {
            uint8_t option_length = item[option + 1];
            if (option_length < 2)
                break;
            if (option_length == IPCP_DNS_OPTION_BYTES && item[option] == IPCP_PRIMARY_DNS)
                memcpy(context->dns[0], &item[option + 2], GSM_MS_IPV4_BYTES);
            if (option_length == IPCP_DNS_OPTION_BYTES && item[option] == IPCP_SECONDARY_DNS)
                memcpy(context->dns[1], &item[option + 2], GSM_MS_IPV4_BYTES);
            option += option_length;
        }
    }
}

/*
 * 24.008 9.5.2: Activate PDP Context Accept: the LLC SAPI the network chose, the negotiated QoS and the radio
 * priority, then the address and the PCO of the network among optional IEs of type 1 and type 4.
 */
static void gsm_ms_sm_handle_accept(GSMMs *ms, GSMMsPdpContext *context, const uint8_t *message, size_t length) {
    if (context->state != GSM_MS_PDP_ACTIVATING || length <= SM_ACCEPT_QOS)
        return;
    context->llc_sapi = message[SM_ACCEPT_LLC_SAPI] & SM_LLC_SAPI_MASK;
    if (!gsm_ms_sm_is_data_sapi(context->llc_sapi)) {
        DEBUG_LOG(&ms->dbg, "SM: PDP context %u on LLC SAPI %u\n", context->nsapi, context->llc_sapi);
        context->state = GSM_MS_PDP_ACTIVE;
        gsm_ms_pdp_deactivate(ms, context->nsapi);
        return;
    }
    size_t offset = SM_ACCEPT_QOS + 1 + message[SM_ACCEPT_QOS] + 1;
    while (offset < length) {
        uint8_t iei = message[offset];
        if (iei & SM_IEI_TYPE1) {
            offset++;
            continue;
        }
        if (offset + 2 > length || offset + 2 + message[offset + 1] > length)
            break;
        const uint8_t *value = &message[offset + 2];
        uint8_t value_length = message[offset + 1];
        if (iei == SM_IEI_PDP_ADDRESS && value_length == SM_PDP_ADDRESS_VALUE + GSM_MS_IPV4_BYTES)
            memcpy(context->address, &value[SM_PDP_ADDRESS_VALUE], GSM_MS_IPV4_BYTES);
        if (iei == SM_IEI_PCO && value_length > 0)
            gsm_ms_sm_read_pco(context, value, value_length);
        offset += 2 + value_length;
    }
    context->state = GSM_MS_PDP_ACTIVE;
    gsm_ms_sm_update_timer(ms);
    DEBUG_LOG(&ms->dbg, "SM: PDP context %u active, %u.%u.%u.%u\n", context->nsapi, context->address[0],
        context->address[1], context->address[2], context->address[3]);
    gsm_ms_sm_report(ms, context);
}

static void gsm_ms_sm_end_context(GSMMs *ms, GSMMsPdpContext *context) {
    context->state = GSM_MS_PDP_INACTIVE;
    gsm_ms_sm_update_timer(ms);
    gsm_ms_sm_report(ms, context);
}

/* 24.008 6.1.3.4.2: the network deactivates a context; a repeated request for a context already gone is answered. */
static void gsm_ms_sm_handle_deactivate_request(GSMMs *ms, uint8_t ti, GSMMsPdpContext *context) {
    uint8_t accept[] = { (ti << SM_TI_SHIFT) | GSM48_PD_SM, SM_DEACTIVATE_PDP_ACCEPT };

    gsm_ms_llc_send(ms, GSM_MS_LLC_SAPI_GMM, accept, sizeof(accept), true);
    if (context && context->state != GSM_MS_PDP_INACTIVE)
        gsm_ms_sm_end_context(ms, context);
}

void gsm_ms_sm_handle_message(GSMMs *ms, const uint8_t *message, size_t length) {
    uint8_t ti = (message[0] >> SM_TI_SHIFT) & SM_TI_MASK;
    GSMMsPdpContext *context = ti < GSM_MS_SM_CONTEXTS ? &ms->sm.contexts[ti] : NULL;

    if (!(message[0] & SM_TI_FLAG))
        return;
    if (message[1] == SM_DEACTIVATE_PDP_REQUEST) {
        gsm_ms_sm_handle_deactivate_request(ms, ti, context);
        return;
    }
    if (!context || context->state == GSM_MS_PDP_INACTIVE)
        return;
    switch (message[1]) {
        case SM_ACTIVATE_PDP_ACCEPT:
            gsm_ms_sm_handle_accept(ms, context, message, length);
            break;
        case SM_ACTIVATE_PDP_REJECT:
            if (context->state != GSM_MS_PDP_ACTIVATING)
                break;
            DEBUG_LOG(&ms->dbg, "SM: PDP context %u rejected\n", context->nsapi);
            gsm_ms_sm_end_context(ms, context);
            break;
        case SM_DEACTIVATE_PDP_ACCEPT:
            if (context->state == GSM_MS_PDP_DEACTIVATING)
                gsm_ms_sm_end_context(ms, context);
            break;
    }
}

/* 24.008 6.1.3.1.5 and 6.1.3.4.1: T3380 and T3390 repeat the request; after the fifth one the context ends. */
static void gsm_ms_sm_handle_timer(void *opaque) {
    GSMMs *ms = opaque;
    int64_t now_ns = qemu_clock_get_ns(QEMU_CLOCK_VIRTUAL);

    for (size_t i = 0; i < GSM_MS_SM_CONTEXTS; i++) {
        GSMMsPdpContext *context = &ms->sm.contexts[i];
        if (!gsm_ms_sm_is_waiting(context) || context->deadline_ns > now_ns)
            continue;
        if (context->attempts < SM_MAX_ATTEMPTS) {
            gsm_ms_sm_send_request(ms, context);
        } else {
            gsm_ms_sm_end_context(ms, context);
        }
    }
    gsm_ms_sm_update_timer(ms);
}

void gsm_ms_sm_init(GSMMs *ms) {
    ms->sm.timer = timer_new_ns(QEMU_CLOCK_VIRTUAL, gsm_ms_sm_handle_timer, ms);
}

void gsm_ms_sm_finalize(GSMMs *ms) {
    timer_free(ms->sm.timer);
}

/* The contexts end with the GPRS attachment; their owner hears of each one that was up. */
void gsm_ms_sm_reset(GSMMs *ms) {
    timer_del(ms->sm.timer);
    for (size_t i = 0; i < GSM_MS_SM_CONTEXTS; i++) {
        GSMMsPdpContext *context = &ms->sm.contexts[i];
        if (context->state != GSM_MS_PDP_INACTIVE)
            gsm_ms_sm_end_context(ms, context);
    }
}
