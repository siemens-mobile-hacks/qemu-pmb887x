/* SPDX-License-Identifier: GPL-2.0-or-later */
#include "qemu/osdep.h"
#include "qemu/bswap.h"
#include "net/checksum.h"
#include "net/eth.h"
#include "hw/gsm/bts/bts.h"
#include "hw/gsm/bts/operators.h"

/* The address of the cell's own services. */
#define SERVICE_ADDRESS 0xAC102001U
#define SLIRP_HOST_ADDRESS 0x0A000202U
#define SLIRP_DNS_ADDRESS 0x0A000203U
#define DNS_PORT 53
/* WAP-259 appendix B: a WAP gateway without and with sessions. */
#define WSP_PORT 9200
#define WTP_WSP_PORT 9201

#define NAT_ENTRIES 64
#define IP_VERSION_4 0x45
#define IP_DEFAULT_TTL 64
#define IP_WORD_BYTES 4

/* RFC 792. */
#define IP_PROTO_ICMP 1
#define ICMP_ECHO_REQUEST 8
#define ICMP_ECHO_REPLY 0
#define ICMP_CHECKSUM_OFFSET 2
#define ICMP_HEADER_BYTES 8

/* RFC 1035 4.1; 2.3.4: the limit of a name counts the length octets and the root. */
#define DNS_HEADER_BYTES 12
#define DNS_FLAGS_OFFSET 2
#define DNS_QUESTION_COUNT_OFFSET 4
#define DNS_ANSWER_COUNT_OFFSET 6
#define DNS_OTHER_COUNTS_OFFSET 8
#define DNS_FLAG_RESPONSE 0x8000
#define DNS_FLAG_AUTHORITATIVE 0x0400
#define DNS_FLAG_RECURSION_DESIRED 0x0100
#define DNS_FLAG_RECURSION_AVAILABLE 0x0080
#define DNS_OPCODE_MASK 0x7800
#define DNS_LABEL_MAX 63
#define DNS_NAME_MAX 255
#define DNS_TYPE_A 1
#define DNS_CLASS_IN 1
#define DNS_QUESTION_POINTER (0xC000 | DNS_HEADER_BYTES)
#define DNS_ANSWER_BYTES 16
#define DNS_TTL_S 60

typedef struct NatEntry NatEntry;
typedef struct NatPacket NatPacket;

/* NatEntry: the server @address and @port that the mobile thinks it talks to from @mobile_port. */
struct NatEntry {
    uint8_t protocol;
    uint16_t mobile_port;
    uint32_t address;
    uint16_t port;
};

struct GSMBtsNat {
    NatEntry entries[NAT_ENTRIES];
    size_t next;
};

/* NatPacket: an unfragmented TCP or UDP packet; the ports come first in both headers. */
struct NatPacket {
    struct ip_header *ip;
    uint8_t *transport;
    size_t transport_length;
    uint8_t *checksum;
    uint16_t source_port;
    uint16_t destination_port;
};

static int nat_compare_addresses(const void *left, const void *right) {
    uint32_t a = *(const uint32_t *) left;
    uint32_t b = *(const uint32_t *) right;

    return (a > b) - (a < b);
}

static int nat_compare_names(const void *name, const void *entry) {
    return strcasecmp(name, *(const char *const *) entry);
}

static bool nat_has_address(const uint32_t *addresses, size_t count, uint32_t address) {
    return bsearch(&address, addresses, count, sizeof(*addresses), nat_compare_addresses);
}

static bool nat_has_name(const char *const *names, size_t count, const char *name) {
    return bsearch(name, names, count, sizeof(*names), nat_compare_names);
}

static bool nat_is_service_address(uint32_t address) {
    return address == SERVICE_ADDRESS ||
        nat_has_address(GSM_BTS_PROXY_ADDRESSES, GSM_BTS_PROXY_ADDRESSES_COUNT, address) ||
        nat_has_address(GSM_BTS_MMSC_ADDRESSES, GSM_BTS_MMSC_ADDRESSES_COUNT, address);
}

static bool nat_is_service_name(const char *name) {
    return nat_has_name(GSM_BTS_PROXY_NAMES, GSM_BTS_PROXY_NAMES_COUNT, name) ||
        nat_has_name(GSM_BTS_MMSC_NAMES, GSM_BTS_MMSC_NAMES_COUNT, name);
}

bool gsm_bts_nat_is_mmsc(const char *host) {
    struct in_addr address;

    if (inet_pton(AF_INET, host, &address) != 1)
        return nat_has_name(GSM_BTS_MMSC_NAMES, GSM_BTS_MMSC_NAMES_COUNT, host);
    uint32_t value = ntohl(address.s_addr);
    return value == SERVICE_ADDRESS ||
        nat_has_address(GSM_BTS_MMSC_ADDRESSES, GSM_BTS_MMSC_ADDRESSES_COUNT, value);
}

static bool nat_decode(uint8_t *data, size_t length, NatPacket *packet) {
    struct ip_header *ip = (struct ip_header *) data;

    if (length < sizeof(*ip) || IP_HEADER_VERSION(ip) != 4 || IP4_IS_FRAGMENT(ip))
        return false;
    size_t header_length = (ip->ip_ver_len & 0x0F) * IP_WORD_BYTES;
    size_t minimum = ip->ip_p == IP_PROTO_TCP ? sizeof(tcp_header) : sizeof(udp_header);
    if (ip->ip_p != IP_PROTO_TCP && ip->ip_p != IP_PROTO_UDP)
        return false;
    if (header_length < sizeof(*ip) || header_length + minimum > length)
        return false;

    packet->ip = ip;
    packet->transport = &data[header_length];
    packet->transport_length = length - header_length;
    packet->checksum = &packet->transport[
        ip->ip_p == IP_PROTO_TCP ? offsetof(tcp_header, th_sum) : offsetof(udp_header, uh_sum)];
    packet->source_port = lduw_be_p(packet->transport);
    packet->destination_port = lduw_be_p(&packet->transport[sizeof(uint16_t)]);
    return true;
}

/* RFC 1624 section 3, equation 3; @length is even. */
static uint16_t nat_update_checksum(uint16_t checksum, const uint8_t *old, const uint8_t *new, size_t length) {
    uint32_t sum = (uint16_t) ~checksum;

    for (size_t i = 0; i < length; i += sizeof(uint16_t))
        sum += (uint16_t) ~lduw_be_p(&old[i]) + lduw_be_p(&new[i]);
    return net_checksum_finish(sum);
}

static void nat_replace(
    const NatPacket *packet,
    void *address_field,
    void *port_field,
    uint32_t address,
    uint16_t port
) {
    uint16_t checksum = lduw_be_p(packet->checksum);
    bool has_checksum = packet->ip->ip_p == IP_PROTO_TCP || checksum != 0;
    uint8_t new_address[sizeof(address)];
    uint8_t new_port[sizeof(port)];

    stl_be_p(new_address, address);
    stw_be_p(new_port, port);
    stw_be_p(&packet->ip->ip_sum,
        nat_update_checksum(lduw_be_p(&packet->ip->ip_sum), address_field, new_address, sizeof(new_address)));
    if (has_checksum) {
        checksum = nat_update_checksum(checksum, address_field, new_address, sizeof(new_address));
        checksum = nat_update_checksum(checksum, port_field, new_port, sizeof(new_port));
        if (packet->ip->ip_p == IP_PROTO_UDP && checksum == 0)
            checksum = 0xFFFF;
        stw_be_p(packet->checksum, checksum);
    }
    memcpy(address_field, new_address, sizeof(new_address));
    memcpy(port_field, new_port, sizeof(new_port));
}

static NatEntry *nat_find(GSMBtsNat *nat, uint8_t protocol, uint16_t mobile_port) {
    for (size_t i = 0; i < NAT_ENTRIES; i++) {
        NatEntry *entry = &nat->entries[i];
        if (entry->protocol == protocol && entry->mobile_port == mobile_port)
            return entry;
    }
    return NULL;
}

static void nat_redirect(GSMBtsNat *nat, const NatPacket *packet, uint32_t address, uint16_t port) {
    uint8_t protocol = packet->ip->ip_p;
    NatEntry *entry = nat_find(nat, protocol, packet->source_port);

    if (!entry) {
        entry = &nat->entries[nat->next];
        nat->next = (nat->next + 1) % NAT_ENTRIES;
    }
    entry->protocol = protocol;
    entry->mobile_port = packet->source_port;
    entry->address = ldl_be_p(&packet->ip->ip_dst);
    entry->port = packet->destination_port;
    nat_replace(packet, &packet->ip->ip_dst, &packet->transport[sizeof(uint16_t)], address, port);
}

/* RFC 1035 4.1.2: the name of the only question, in text. Returns the end of the question, or 0. */
static size_t dns_decode_question(const uint8_t *message, size_t length, char name[DNS_NAME_MAX + 1], uint16_t *type) {
    size_t offset = DNS_HEADER_BYTES;
    size_t name_length = 0;

    if (length < DNS_HEADER_BYTES || lduw_be_p(&message[DNS_QUESTION_COUNT_OFFSET]) != 1 ||
        (lduw_be_p(&message[DNS_FLAGS_OFFSET]) & (DNS_FLAG_RESPONSE | DNS_OPCODE_MASK)))
        return 0;
    while (offset < length && message[offset] != 0) {
        size_t label = message[offset++];
        size_t encoded_length = offset + label + 1 - DNS_HEADER_BYTES;
        if (label > DNS_LABEL_MAX || offset + label > length || encoded_length > DNS_NAME_MAX)
            return 0;
        if (name_length > 0)
            name[name_length++] = '.';
        memcpy(&name[name_length], &message[offset], label);
        name_length += label;
        offset += label;
    }
    name[name_length] = '\0';
    if (offset + 1 + 2 * sizeof(uint16_t) > length)
        return 0;
    *type = lduw_be_p(&message[offset + 1]);
    if (lduw_be_p(&message[offset + 1 + sizeof(uint16_t)]) != DNS_CLASS_IN)
        return 0;
    return offset + 1 + 2 * sizeof(uint16_t);
}

/* The names of operators have the address of the cell's services, and no records of other types. */
static size_t dns_encode_answer(uint8_t *message, size_t question_end, uint16_t type) {
    uint16_t flags = lduw_be_p(&message[DNS_FLAGS_OFFSET]) & DNS_FLAG_RECURSION_DESIRED;
    uint8_t *answer = &message[question_end];
    bool has_answer = type == DNS_TYPE_A;

    stw_be_p(&message[DNS_FLAGS_OFFSET],
        flags | DNS_FLAG_RESPONSE | DNS_FLAG_AUTHORITATIVE | DNS_FLAG_RECURSION_AVAILABLE);
    stw_be_p(&message[DNS_ANSWER_COUNT_OFFSET], has_answer);
    stl_be_p(&message[DNS_OTHER_COUNTS_OFFSET], 0);
    if (!has_answer)
        return question_end;
    stw_be_p(&answer[0], DNS_QUESTION_POINTER);
    stw_be_p(&answer[2], DNS_TYPE_A);
    stw_be_p(&answer[4], DNS_CLASS_IN);
    stl_be_p(&answer[6], DNS_TTL_S);
    stw_be_p(&answer[10], sizeof(uint32_t));
    stl_be_p(&answer[12], SERVICE_ADDRESS);
    return question_end + DNS_ANSWER_BYTES;
}

static GSMBtsUdpFlow nat_get_flow(const NatPacket *packet) {
    return (GSMBtsUdpFlow) {
        .mobile_address = ldl_be_p(&packet->ip->ip_src),
        .mobile_port = packet->source_port,
        .address = ldl_be_p(&packet->ip->ip_dst),
        .port = packet->destination_port,
    };
}

bool gsm_bts_udp_flow_is_equal(const GSMBtsUdpFlow *left, const GSMBtsUdpFlow *right) {
    return left->mobile_address == right->mobile_address && left->mobile_port == right->mobile_port &&
        left->address == right->address && left->port == right->port;
}

void gsm_bts_nat_send_udp(GSMBts *bts, const GSMBtsUdpFlow *flow, const uint8_t *data, size_t length) {
    uint8_t packet[sizeof(struct ip_header) + sizeof(udp_header) + GSM_BTS_UDP_PAYLOAD_MAX] = { 0 };
    struct ip_header *ip = (struct ip_header *) packet;
    udp_header *udp = (udp_header *) &packet[sizeof(*ip)];
    size_t udp_length = sizeof(*udp) + length;

    assert(length <= GSM_BTS_UDP_PAYLOAD_MAX);
    ip->ip_ver_len = IP_VERSION_4;
    stw_be_p(&ip->ip_len, sizeof(*ip) + udp_length);
    ip->ip_ttl = IP_DEFAULT_TTL;
    ip->ip_p = IP_PROTO_UDP;
    stl_be_p(&ip->ip_src, flow->address);
    stl_be_p(&ip->ip_dst, flow->mobile_address);
    stw_be_p(&ip->ip_sum, net_raw_checksum(packet, sizeof(*ip)));
    stw_be_p(&udp->uh_sport, flow->port);
    stw_be_p(&udp->uh_dport, flow->mobile_port);
    stw_be_p(&udp->uh_ulen, udp_length);
    memcpy(&packet[sizeof(*ip) + sizeof(*udp)], data, length);
    uint16_t checksum = net_checksum_tcpudp(udp_length, IP_PROTO_UDP, (uint8_t *) &ip->ip_src, (uint8_t *) udp);
    stw_be_p(&udp->uh_sum, checksum ? checksum : 0xFFFF);
    gsm_bts_gprs_send_ip(bts, packet, sizeof(*ip) + udp_length);
}

static bool nat_answer_dns(GSMBts *bts, const NatPacket *packet) {
    uint8_t message[DNS_HEADER_BYTES + DNS_NAME_MAX + 2 * sizeof(uint16_t) + DNS_ANSWER_BYTES];
    const uint8_t *query = &packet->transport[sizeof(udp_header)];
    char name[DNS_NAME_MAX + 1];
    uint16_t type;
    size_t question_end = dns_decode_question(query, packet->transport_length - sizeof(udp_header), name, &type);

    if (question_end == 0 || !nat_is_service_name(name))
        return false;
    memcpy(message, query, question_end);
    GSMBtsUdpFlow flow = nat_get_flow(packet);
    gsm_bts_nat_send_udp(bts, &flow, message, dns_encode_answer(message, question_end, type));
    return true;
}

static bool nat_handle_uplink_udp(GSMBts *bts, const NatPacket *packet) {
    const uint8_t *data = &packet->transport[sizeof(udp_header)];
    size_t length = packet->transport_length - sizeof(udp_header);
    GSMBtsUdpFlow flow = nat_get_flow(packet);

    switch (packet->destination_port) {
        case DNS_PORT:
            if (nat_answer_dns(bts, packet))
                return true;
            nat_redirect(bts->nat, packet, SLIRP_DNS_ADDRESS, DNS_PORT);
            return false;
        case WSP_PORT:
            gsm_bts_wsp_handle_datagram(bts, &flow, data, length);
            return true;
        case WTP_WSP_PORT:
            gsm_bts_wtp_handle_datagram(bts, &flow, data, length);
            return true;
    }
    return false;
}

/* RFC 1122 3.2.2.6: the address of the services answers an echo; the exchange of addresses keeps the IP checksum. */
static bool nat_answer_echo(GSMBts *bts, uint8_t *data, size_t length) {
    struct ip_header *ip = (struct ip_header *) data;

    if (length < sizeof(*ip) + ICMP_HEADER_BYTES || ip->ip_ver_len != IP_VERSION_4 || IP4_IS_FRAGMENT(ip))
        return false;
    uint8_t *icmp = &data[sizeof(*ip)];
    bool is_echo = ip->ip_p == IP_PROTO_ICMP && icmp[0] == ICMP_ECHO_REQUEST;
    if (!is_echo || ldl_be_p(&ip->ip_dst) != SERVICE_ADDRESS)
        return false;
    memcpy(&ip->ip_dst, &ip->ip_src, sizeof(ip->ip_dst));
    stl_be_p(&ip->ip_src, SERVICE_ADDRESS);
    icmp[0] = ICMP_ECHO_REPLY;
    stw_be_p(&icmp[ICMP_CHECKSUM_OFFSET], 0);
    stw_be_p(&icmp[ICMP_CHECKSUM_OFFSET], net_raw_checksum(icmp, length - sizeof(*ip)));
    gsm_bts_gprs_send_ip(bts, data, length);
    return true;
}

bool gsm_bts_nat_handle_uplink(GSMBts *bts, uint8_t *data, size_t length) {
    NatPacket packet;

    if (nat_answer_echo(bts, data, length))
        return true;
    if (!nat_decode(data, length, &packet))
        return false;
    if (packet.ip->ip_p == IP_PROTO_UDP)
        return nat_handle_uplink_udp(bts, &packet);
    if (nat_is_service_address(ldl_be_p(&packet.ip->ip_dst)))
        nat_redirect(bts->nat, &packet, SLIRP_HOST_ADDRESS, gsm_bts_http_get_port(bts));
    return false;
}

void gsm_bts_nat_handle_downlink(GSMBts *bts, uint8_t *data, size_t length) {
    NatPacket packet;

    if (!nat_decode(data, length, &packet))
        return;
    uint32_t source = ldl_be_p(&packet.ip->ip_src);
    bool is_dns = packet.ip->ip_p == IP_PROTO_UDP && source == SLIRP_DNS_ADDRESS && packet.source_port == DNS_PORT;
    bool is_service = packet.ip->ip_p == IP_PROTO_TCP && source == SLIRP_HOST_ADDRESS &&
        packet.source_port == gsm_bts_http_get_port(bts);
    if (!is_dns && !is_service)
        return;
    const NatEntry *entry = nat_find(bts->nat, packet.ip->ip_p, packet.destination_port);
    if (entry)
        nat_replace(&packet, &packet.ip->ip_src, packet.transport, entry->address, entry->port);
}

void gsm_bts_nat_init(GSMBts *bts) {
    bts->nat = g_new0(GSMBtsNat, 1);
}

void gsm_bts_nat_cleanup(GSMBts *bts) {
    g_free(bts->nat);
}
