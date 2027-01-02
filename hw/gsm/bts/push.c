/* SPDX-License-Identifier: GPL-2.0-or-later */
#include "qemu/osdep.h"
#include "crypto/hmac.h"
#include "qapi/error.h"
#include "hw/gsm/bts/bts.h"
#include "hw/gsm/bts/operators.h"

/* WAP-259 appendix B: connectionless push to the mobile, from the connectionless session service. */
#define WDP_PORT_PUSH 2948
#define WDP_PORT_WSP 9200

/* WAP-230 8.2.4.1 and 8.4.2.2. */
#define WSP_PDU_PUSH 0x06
#define WSP_LENGTH_QUOTE 0x1F
#define WSP_HEADERS_MAX 127

/* WAP-230 tables 39 and 40 and OMA MMS CTR 8.1.2, all as short integers. */
#define CONTENT_TYPE_MMS_MESSAGE 0xBE
#define HEADER_APPLICATION_ID 0xAF
#define APPLICATION_ID_MMS_UA 0x84

/* OMA ProvCont appendix C: the content type with the security method and the MAC. */
#define CONTENT_TYPE_PROVISIONING 0xB6
#define PARAMETER_SEC 0x91
#define SEC_NETWPIN 0x80
#define PARAMETER_MAC 0x92
#define MAC_DIGITS 40

static bool gsm_bts_push_send(
    GSMBts *bts,
    const uint8_t *headers,
    size_t headers_length,
    const uint8_t *body,
    size_t length
) {
    g_autoptr(GByteArray) pdu = g_byte_array_new();
    uint8_t start[] = { ++bts->push_id, WSP_PDU_PUSH, headers_length };

    assert(headers_length <= WSP_HEADERS_MAX);
    g_byte_array_append(pdu, start, sizeof(start));
    g_byte_array_append(pdu, headers, headers_length);
    g_byte_array_append(pdu, body, length);
    return gsm_bts_smsc_send_datagram(bts, WDP_PORT_PUSH, WDP_PORT_WSP, pdu->data, pdu->len);
}

bool gsm_bts_push_send_mms(GSMBts *bts, const uint8_t *pdu, size_t length) {
    static const uint8_t headers[] = { CONTENT_TYPE_MMS_MESSAGE, HEADER_APPLICATION_ID, APPLICATION_ID_MMS_UA };

    return gsm_bts_push_send(bts, headers, sizeof(headers), pdu, length);
}

/* OMA ProvBoot 5.2.1 and 6.1: the key is the IMSI as in EF_IMSI without the length. */
static char *push_create_mac(const char *imsi) {
    uint8_t key[GSM48_MOBILE_IDENTITY_MAX];
    size_t digits = strlen(imsi);
    g_autofree char *mac = NULL;

    key[0] = ((imsi[0] - '0') << 4) | (digits % 2 ? 0x9 : 0x1);
    for (size_t i = 1; i < digits; i += 2) {
        uint8_t high = i + 1 < digits ? imsi[i + 1] - '0' : 0xF;
        key[(i + 1) / 2] = (high << 4) | (imsi[i] - '0');
    }
    g_autoptr(QCryptoHmac) hmac = qcrypto_hmac_new(QCRYPTO_HASH_ALGO_SHA1, key, 1 + digits / 2, &error_abort);
    qcrypto_hmac_digest(hmac, (const char *) GSM_BTS_PROVISIONING, GSM_BTS_PROVISIONING_COUNT, &mac, &error_abort);
    return g_ascii_strup(mac, -1);
}

/* OMA ProvCont appendix C; the mobile checks the MAC against its own IMSI and does not ask for a PIN. */
void gsm_bts_push_send_provisioning(GSMBts *bts) {
    g_autofree char *mac = push_create_mac(bts->subscriber.imsi);
    uint8_t headers[6 + MAC_DIGITS + 1] = {
        WSP_LENGTH_QUOTE, 4 + MAC_DIGITS + 1,
        CONTENT_TYPE_PROVISIONING, PARAMETER_SEC, SEC_NETWPIN, PARAMETER_MAC,
    };

    memcpy(&headers[6], mac, MAC_DIGITS);
    gsm_bts_push_send(bts, headers, sizeof(headers), GSM_BTS_PROVISIONING, GSM_BTS_PROVISIONING_COUNT);
}
