/* SPDX-License-Identifier: GPL-2.0-or-later */
#include "qemu/osdep.h"
#include "qemu/cutils.h"
#include "qemu/queue.h"
#include "hw/gsm/bts/bts.h"

/* The WAP gateway of the cell: the Wireless Session Protocol (WAP-230) in front of the HTTP proxy in http.c. */

/* WAP-230 8.1.2 and 8.4.1.2. */
#define UINTVAR_MORE 0x80
#define UINTVAR_BYTES_MAX 5
#define SHORT_INTEGER 0x80
#define SHORT_LENGTH_MAX 30
#define LENGTH_QUOTE 31
#define TEXT_QUOTE 127
#define PAGE_SHIFT 127
#define PAGE_DEFAULT 1

/* 8.2.3: the methods with the format of Get, then those with the format of Post. */
#define WSP_GET 0x40
#define WSP_POST 0x60
#define WSP_VERSION_MAJOR_1 0x10
#define WSP_VERSION_MAJOR_MASK 0xF0

/* Table 37 and 8.3.2.3. */
#define CAPABILITY_CLIENT_SDU_SIZE 0x80
#define CAPABILITY_SERVER_SDU_SIZE 0x81
#define CAPABILITY_PROTOCOL_OPTIONS 0x82
#define CAPABILITY_METHOD_MOR 0x83
#define CAPABILITY_PUSH_MOR 0x84
#define CAPABILITY_ALIASES 0x87
#define OPTION_SESSION_RESUME 0x20
#define CLIENT_SDU_SIZE_DEFAULT 1400

/* Table 39 and table 38, as short integers. */
#define HEADER_ACCEPT 0x80
#define HEADER_LOCATION 0x9C
#define PARAMETER_CHARSET 0x81

/* Table 36. */
#define STATUS_BAD_REQUEST 0x40
#define STATUS_NOT_IMPLEMENTED 0x61
#define STATUS_BAD_GATEWAY 0x62

#define SESSIONS_MAX 16
#define UNIT_TID_BYTES 1
#define HTTP_HEAD_END "\r\n\r\n"

typedef enum WspPdu WspPdu;
typedef enum WspAbortReason WspAbortReason;
typedef struct WspCode WspCode;
typedef struct WspStatusClass WspStatusClass;
typedef struct WspSession WspSession;
typedef struct WspRequest WspRequest;

enum WspPdu {
    WSP_CONNECT = 0x01,
    WSP_CONNECT_REPLY = 0x02,
    WSP_REPLY = 0x04,
    WSP_DISCONNECT = 0x05,
    WSP_SUSPEND = 0x08,
    WSP_RESUME = 0x09,
};

/* Table 35. */
enum WspAbortReason {
    WSP_ABORT_PROTOCOL_ERROR = 0xE0,
    WSP_ABORT_DISCONNECT = 0xE1,
    WSP_ABORT_SUSPEND = 0xE2,
};

struct WspCode {
    uint8_t code;
    const char *name;
};

/* WspStatusClass: the code of the first status of a hundred, and the last two digits of the last one with a code. */
struct WspStatusClass {
    uint8_t first;
    uint8_t last_rest;
};

/* WspSession: @headers are those of the Connect PDU, as HTTP text; they hold for each request. */
struct WspSession {
    uint32_t id;
    GSMBtsUdpFlow flow;
    char *headers;
    uint32_t client_sdu_size;
    QTAILQ_ENTRY(WspSession) next;
};

/* WspRequest: waits for HTTP; without a @transaction it came in a datagram of its own with the identifier @unit_tid. */
struct WspRequest {
    GSMBts *bts;
    GSMBtsUdpFlow flow;
    GSMBtsWtpTransaction *transaction;
    uint8_t unit_tid;
    uint32_t sdu_size_max;
    QTAILQ_ENTRY(WspRequest) next;
};

struct GSMBtsWsp {
    QTAILQ_HEAD(, WspSession) sessions;
    size_t session_count;
    uint32_t next_session;
    QTAILQ_HEAD(, WspRequest) requests;
};

/* The content types of the WINA registry that phones and servers use. */
static const WspCode CONTENT_TYPES[] = {
    { 0x00, "*/*" },
    { 0x01, "text/*" },
    { 0x02, "text/html" },
    { 0x03, "text/plain" },
    { 0x06, "text/x-vCalendar" },
    { 0x07, "text/x-vCard" },
    { 0x08, "text/vnd.wap.wml" },
    { 0x09, "text/vnd.wap.wmlscript" },
    { 0x12, "application/x-www-form-urlencoded" },
    { 0x14, "application/vnd.wap.wmlc" },
    { 0x15, "application/vnd.wap.wmlscriptc" },
    { 0x1C, "image/*" },
    { 0x1D, "image/gif" },
    { 0x1E, "image/jpeg" },
    { 0x1F, "image/tiff" },
    { 0x20, "image/png" },
    { 0x21, "image/vnd.wap.wbmp" },
    { 0x23, "application/vnd.wap.multipart.mixed" },
    { 0x27, "application/xml" },
    { 0x28, "text/xml" },
    { 0x29, "application/vnd.wap.wbxml" },
    { 0x33, "application/vnd.wap.multipart.related" },
    { 0x3B, "application/xhtml+xml" },
    { 0x3E, "application/vnd.wap.mms-message" },
    { 0x45, "application/vnd.wap.xhtml+xml" },
};

/* Table 39: the headers of a request that are text, or a content type as Accept is. */
static const WspCode REQUEST_HEADERS[] = {
    { HEADER_ACCEPT, "Accept" },
    { 0x98, "If-Match" },
    { 0x99, "If-None-Match" },
    { 0xA4, "Referer" },
    { 0xA9, "User-Agent" },
    { 0xB5, "X-Wap-Profile" },
};

/* Table 42 and the MIBEnum values of IANA. */
static const WspCode CHARSETS[] = {
    { 3, "us-ascii" },
    { 4, "iso-8859-1" },
    { 5, "iso-8859-2" },
    { 8, "iso-8859-5" },
    { 10, "iso-8859-7" },
    { 12, "iso-8859-9" },
    { 106, "utf-8" },
};

static const WspCode METHODS[] = {
    { 0x40, "GET" },
    { 0x41, "OPTIONS" },
    { 0x42, "HEAD" },
    { 0x43, "DELETE" },
    { 0x44, "TRACE" },
    { 0x60, "POST" },
    { 0x61, "PUT" },
};

static const char *wsp_find_name(const WspCode *codes, size_t count, uint8_t code) {
    for (size_t i = 0; i < count; i++) {
        if (codes[i].code == code)
            return codes[i].name;
    }
    return NULL;
}

static const WspCode *wsp_find_code(const WspCode *codes, size_t count, const char *name) {
    for (size_t i = 0; i < count; i++) {
        if (g_ascii_strcasecmp(codes[i].name, name) == 0)
            return &codes[i];
    }
    return NULL;
}

/* 8.1.2: returns the octets read, 0 when they are not a uintvar. */
static size_t wsp_decode_uintvar(const uint8_t *data, size_t length, uint32_t *value) {
    *value = 0;
    for (size_t i = 0; i < MIN(length, UINTVAR_BYTES_MAX); i++) {
        *value = (*value << 7) | (data[i] & ~UINTVAR_MORE);
        if (!(data[i] & UINTVAR_MORE))
            return i + 1;
    }
    return 0;
}

size_t gsm_bts_wsp_get_value_length(const uint8_t *data, size_t length) {
    uint32_t value_length;

    if (length == 0)
        return 0;
    if (data[0] & SHORT_INTEGER)
        return 1;
    if (data[0] <= SHORT_LENGTH_MAX)
        return 1 + data[0] <= length ? 1 + data[0] : 0;
    if (data[0] == LENGTH_QUOTE) {
        size_t prefix = wsp_decode_uintvar(&data[1], length - 1, &value_length);
        return prefix > 0 && value_length <= length - 1 - prefix ? 1 + prefix + value_length : 0;
    }
    const uint8_t *end = memchr(data, 0, length);
    return end ? end - data + 1 : 0;
}

const uint8_t *gsm_bts_wsp_get_contents(const uint8_t *value, size_t *length) {
    uint32_t contents_length;
    size_t prefix = 1;

    if (*length > 1 && value[0] == LENGTH_QUOTE)
        prefix += wsp_decode_uintvar(&value[1], *length - 1, &contents_length);
    *length -= prefix;
    return &value[prefix];
}

static void wsp_put_uintvar(GByteArray *pdu, uint32_t value) {
    uint8_t data[UINTVAR_BYTES_MAX];
    size_t start = sizeof(data) - 1;

    data[start] = value & ~UINTVAR_MORE;
    for (value >>= 7; value > 0; value >>= 7)
        data[--start] = UINTVAR_MORE | value;
    g_byte_array_append(pdu, &data[start], sizeof(data) - start);
}

static void wsp_put_octet(GByteArray *pdu, uint8_t octet) {
    g_byte_array_append(pdu, &octet, sizeof(octet));
}

static void wsp_put_text(GByteArray *pdu, const char *text) {
    g_byte_array_append(pdu, (const uint8_t *) text, strlen(text) + 1);
}

/* 8.4.2.24: the media type alone; NULL when it has no known name. The parameters stay out. */
static const char *wsp_decode_content_type(const uint8_t *value, size_t length) {
    if (length > 0 && value[0] <= LENGTH_QUOTE)
        value = gsm_bts_wsp_get_contents(value, &length);
    if (length == 0)
        return NULL;
    if (value[0] & SHORT_INTEGER)
        return wsp_find_name(CONTENT_TYPES, ARRAY_SIZE(CONTENT_TYPES), value[0] & ~SHORT_INTEGER);
    return value[0] > LENGTH_QUOTE && memchr(value, 0, length) ? (const char *) value : NULL;
}

static bool wsp_is_printable(const char *text) {
    while (*text && !g_ascii_iscntrl(*text))
        text++;
    return *text == '\0';
}

static void wsp_put_http_header(GString *headers, const char *name, const char *value) {
    if (wsp_is_printable(name) && wsp_is_printable(value))
        g_string_append_printf(headers, "%s: %s\r\n", name, value);
}

/* 8.4.2.6: the text headers of the default page become HTTP; the binary values of the others stay out. */
static void wsp_decode_headers(const uint8_t *data, size_t length, GString *headers) {
    uint8_t page = PAGE_DEFAULT;
    size_t offset = 0;

    while (offset < length) {
        const char *name = (const char *) &data[offset];
        uint8_t first = data[offset];
        if (first < 32 || first == PAGE_SHIFT) {
            bool is_short = first != PAGE_SHIFT;
            if (!is_short && offset + 1 == length)
                return;
            page = is_short ? first : data[offset + 1];
            offset += is_short ? 1 : 2;
            continue;
        }
        size_t name_length = gsm_bts_wsp_get_value_length(&data[offset], length - offset);
        if (name_length == 0)
            return;
        const uint8_t *value = &data[offset + name_length];
        size_t value_length = gsm_bts_wsp_get_value_length(value, length - offset - name_length);
        if (value_length == 0)
            return;
        offset += name_length + value_length;
        if (page != PAGE_DEFAULT)
            continue;
        if (first & SHORT_INTEGER)
            name = wsp_find_name(REQUEST_HEADERS, ARRAY_SIZE(REQUEST_HEADERS), first);
        if (first == HEADER_ACCEPT) {
            const char *type = wsp_decode_content_type(value, value_length);
            if (type)
                wsp_put_http_header(headers, name, type);
        } else if (name && value[0] > LENGTH_QUOTE && !(value[0] & SHORT_INTEGER)) {
            wsp_put_http_header(headers, name, (const char *) &value[value[0] == TEXT_QUOTE]);
        }
    }
}

static WspSession *wsp_find_session(GSMBts *bts, const GSMBtsUdpFlow *flow) {
    WspSession *session;

    QTAILQ_FOREACH(session, &bts->wsp->sessions, next) {
        if (gsm_bts_udp_flow_is_equal(&session->flow, flow))
            return session;
    }
    return NULL;
}

static WspSession *wsp_find_session_by_id(GSMBts *bts, uint32_t id) {
    WspSession *session;

    QTAILQ_FOREACH(session, &bts->wsp->sessions, next) {
        if (session->id == id)
            return session;
    }
    return NULL;
}

static void wsp_remove_session(GSMBts *bts, WspSession *session) {
    QTAILQ_REMOVE(&bts->wsp->sessions, session, next);
    bts->wsp->session_count--;
    g_free(session->headers);
    g_free(session);
}

static void wsp_remove_request(WspRequest *request) {
    gsm_bts_http_cancel(request->bts, request);
    QTAILQ_REMOVE(&request->bts->wsp->requests, request, next);
    g_free(request);
}

static void wsp_abort_methods(GSMBts *bts, const GSMBtsUdpFlow *flow, WspAbortReason reason) {
    WspRequest *request;
    WspRequest *next;

    QTAILQ_FOREACH_SAFE(request, &bts->wsp->requests, next, next) {
        if (!request->transaction || !gsm_bts_udp_flow_is_equal(&request->flow, flow))
            continue;
        gsm_bts_wtp_abort(request->transaction, reason);
        wsp_remove_request(request);
    }
}

void gsm_bts_wsp_handle_abort(GSMBtsWtpTransaction *transaction) {
    GSMBts *bts = gsm_bts_wtp_get_bts(transaction);
    WspRequest *request;

    QTAILQ_FOREACH(request, &bts->wsp->requests, next) {
        if (request->transaction == transaction) {
            wsp_remove_request(request);
            return;
        }
    }
}

/* 8.2.3.3. The header after the content type is the one that a client has to act on. */
static GByteArray *wsp_encode_reply(
    uint8_t status,
    const char *content_type,
    const char *location,
    const uint8_t *body,
    size_t length
) {
    GByteArray *reply = g_byte_array_new();
    g_autoptr(GByteArray) headers = g_byte_array_new();
    g_auto(GStrv) fields = g_strsplit(content_type, ";", -1);
    const char *type_name = fields[0] ? g_strstrip(fields[0]) : "";
    const WspCode *type = wsp_find_code(CONTENT_TYPES, ARRAY_SIZE(CONTENT_TYPES), type_name);
    const WspCode *charset = NULL;

    for (size_t i = 1; fields[0] && fields[i]; i++) {
        char *value = strchr(fields[i], '=');
        if (!value)
            continue;
        *value++ = '\0';
        if (g_ascii_strcasecmp(g_strstrip(fields[i]), "charset") == 0)
            charset = wsp_find_code(CHARSETS, ARRAY_SIZE(CHARSETS), g_strstrip(g_strdelimit(value, "\"", ' ')));
    }
    if (charset) {
        wsp_put_octet(headers, LENGTH_QUOTE);
        wsp_put_uintvar(headers, (type ? 1 : strlen(type_name) + 1) + 2);
    }
    if (type) {
        wsp_put_octet(headers, SHORT_INTEGER | type->code);
    } else {
        wsp_put_text(headers, type_name);
    }
    if (charset) {
        wsp_put_octet(headers, PARAMETER_CHARSET);
        wsp_put_octet(headers, SHORT_INTEGER | charset->code);
    }
    if (location) {
        wsp_put_octet(headers, HEADER_LOCATION);
        wsp_put_text(headers, location);
    }

    wsp_put_octet(reply, WSP_REPLY);
    wsp_put_octet(reply, status);
    wsp_put_uintvar(reply, headers->len);
    g_byte_array_append(reply, headers->data, headers->len);
    g_byte_array_append(reply, body, length);
    return reply;
}

/* Table 36; RFC 2616 6.1.1: a status without a code of its own means the same as the first of its hundred. */
static uint8_t wsp_encode_status(unsigned http_status) {
    static const WspStatusClass classes[] = { { 0x10, 1 }, { 0x20, 6 }, { 0x30, 7 }, { 0x40, 17 }, { 0x60, 5 } };
    unsigned class = http_status / 100 - 1;
    unsigned rest = http_status % 100;

    if (class >= ARRAY_SIZE(classes))
        return STATUS_BAD_GATEWAY;
    return classes[class].first + (rest <= classes[class].last_rest ? rest : 0);
}

static char *http_find_header(char **lines, const char *name) {
    size_t length = strlen(name);

    for (; *lines; lines++) {
        if (g_ascii_strncasecmp(*lines, name, length) == 0 && (*lines)[length] == ':')
            return g_strstrip(&(*lines)[length + 1]);
    }
    return NULL;
}

/* NULL when the response is not HTTP. */
static GByteArray *wsp_translate_response(const GByteArray *response) {
    const char *text = (const char *) response->data;
    const char *end = response->len > 0 ? g_strstr_len(text, response->len, HTTP_HEAD_END) : NULL;
    unsigned status;

    if (!end)
        return NULL;
    size_t head_length = end - text + strlen(HTTP_HEAD_END);
    g_autofree char *head = g_strndup(text, end - text);
    g_auto(GStrv) lines = g_strsplit(head, "\r\n", -1);
    if (!lines[0] || sscanf(lines[0], "HTTP/1.%*u %u", &status) != 1)
        return NULL;
    const char *content_type = http_find_header(lines, "Content-Type");
    return wsp_encode_reply(wsp_encode_status(status), content_type ? content_type : "application/octet-stream",
        http_find_header(lines, "Location"), &response->data[head_length], response->len - head_length);
}

static GByteArray *wsp_encode_error(uint8_t status) {
    return wsp_encode_reply(status, "text/plain", NULL, NULL, 0);
}

static void wsp_send_reply(const WspRequest *request, GByteArray *reply) {
    if (request->transaction) {
        gsm_bts_wtp_send_result(request->transaction, reply);
    } else {
        g_byte_array_prepend(reply, &request->unit_tid, UNIT_TID_BYTES);
        gsm_bts_nat_send_udp(request->bts, &request->flow, reply->data, reply->len);
    }
}

static void wsp_handle_http_response(void *opaque, const GByteArray *response) {
    WspRequest *request = opaque;
    g_autoptr(GByteArray) reply = response ? wsp_translate_response(response) : NULL;

    if (!reply || (request->sdu_size_max && reply->len > request->sdu_size_max)) {
        if (reply)
            g_byte_array_unref(reply);
        reply = wsp_encode_error(STATUS_BAD_GATEWAY);
    }
    wsp_send_reply(request, reply);
    QTAILQ_REMOVE(&request->bts->wsp->requests, request, next);
    g_free(request);
}

static bool wsp_is_uri(const uint8_t *data, size_t length) {
    for (size_t i = 0; i < length; i++) {
        if (!g_ascii_isgraph(data[i]))
            return false;
    }
    return length > 0;
}

/* 8.2.3.1 and 8.2.3.2: the HTTP request for the proxy, or NULL when the PDU is not valid. */
static GByteArray *wsp_translate_request(const char *session_headers, const uint8_t *pdu, size_t length) {
    bool has_body = pdu[0] >= WSP_POST;
    uint32_t uri_length;
    uint32_t headers_length = 0;
    size_t offset = 1;

    size_t field_length = wsp_decode_uintvar(&pdu[offset], length - offset, &uri_length);
    offset += field_length;
    if (field_length > 0 && has_body) {
        field_length = wsp_decode_uintvar(&pdu[offset], length - offset, &headers_length);
        offset += field_length;
    }
    if (field_length == 0 || uri_length > length - offset || !wsp_is_uri(&pdu[offset], uri_length))
        return NULL;
    const char *uri = (const char *) &pdu[offset];
    offset += uri_length;
    if (!has_body)
        headers_length = length - offset;
    if (headers_length > length - offset)
        return NULL;

    g_autoptr(GString) head = g_string_new(NULL);
    const char *method = wsp_find_name(METHODS, ARRAY_SIZE(METHODS), pdu[0]);
    const uint8_t *headers = &pdu[offset];
    size_t body_length = length - offset - headers_length;
    g_string_append_printf(head, "%s %.*s HTTP/1.0\r\n%s", method, (int) uri_length, uri, session_headers);
    if (has_body) {
        size_t type_length = gsm_bts_wsp_get_value_length(headers, headers_length);
        const char *type = wsp_decode_content_type(headers, type_length);
        if (type)
            wsp_put_http_header(head, "Content-Type", type);
        g_string_append_printf(head, "Content-Length: %zu\r\n", body_length);
        headers += type_length;
        headers_length -= type_length;
    }
    wsp_decode_headers(headers, headers_length, head);
    g_string_append(head, "\r\n");

    GByteArray *request = g_byte_array_new();
    g_byte_array_append(request, (const uint8_t *) head->str, head->len);
    g_byte_array_append(request, &pdu[length - body_length], body_length);
    return request;
}

/* The response may come before this function returns. */
static void wsp_start_request(WspRequest *request, const char *session_headers, const uint8_t *pdu, size_t length) {
    uint8_t error = STATUS_BAD_REQUEST;

    QTAILQ_INSERT_TAIL(&request->bts->wsp->requests, request, next);
    if (wsp_find_name(METHODS, ARRAY_SIZE(METHODS), pdu[0])) {
        g_autoptr(GByteArray) http = wsp_translate_request(session_headers, pdu, length);
        if (http) {
            gsm_bts_http_fetch(request->bts, http, wsp_handle_http_response, request);
            return;
        }
    } else {
        error = STATUS_NOT_IMPLEMENTED;
    }
    g_autoptr(GByteArray) reply = wsp_encode_error(error);
    wsp_send_reply(request, reply);
    wsp_remove_request(request);
}

/* 8.3: what is left out of the answer holds as the client asked for it; the empty ones do not. */
static void wsp_negotiate(WspSession *session, const uint8_t *data, size_t length, GByteArray *answer) {
    size_t offset = 0;

    while (offset < length) {
        uint32_t capability_length;
        size_t prefix = wsp_decode_uintvar(&data[offset], length - offset, &capability_length);
        offset += prefix;
        if (prefix == 0 || capability_length == 0 || capability_length > length - offset)
            return;
        const uint8_t *capability = &data[offset];
        size_t name_length = gsm_bts_wsp_get_value_length(capability, capability_length);
        offset += capability_length;
        if (name_length == 0)
            continue;
        switch (capability[0]) {
            case CAPABILITY_CLIENT_SDU_SIZE:
                wsp_decode_uintvar(&capability[1], capability_length - 1, &session->client_sdu_size);
                break;
            case CAPABILITY_PROTOCOL_OPTIONS:
                wsp_put_uintvar(answer, 2);
                wsp_put_octet(answer, CAPABILITY_PROTOCOL_OPTIONS);
                wsp_put_octet(answer, capability_length > 1 ? capability[1] & OPTION_SESSION_RESUME : 0);
                break;
            case CAPABILITY_SERVER_SDU_SIZE:
            case CAPABILITY_METHOD_MOR:
            case CAPABILITY_PUSH_MOR:
            case CAPABILITY_ALIASES:
                break;
            default:
                wsp_put_uintvar(answer, name_length);
                g_byte_array_append(answer, capability, name_length);
                break;
        }
    }
}

/* 8.2.2.1 and 8.2.2.2: a new session ends the one before it on the same addresses. */
static void wsp_handle_connect(
    GSMBtsWtpTransaction *transaction,
    const GSMBtsUdpFlow *flow,
    const uint8_t *pdu,
    size_t length
) {
    GSMBts *bts = gsm_bts_wtp_get_bts(transaction);
    GSMBtsWsp *wsp = bts->wsp;
    uint32_t capabilities_length;
    uint32_t headers_length;
    size_t offset = 2;

    size_t first = length > offset ? wsp_decode_uintvar(&pdu[offset], length - offset, &capabilities_length) : 0;
    offset += first;
    size_t second = first ? wsp_decode_uintvar(&pdu[offset], length - offset, &headers_length) : 0;
    offset += second;
    bool is_valid = second > 0 && (pdu[1] & WSP_VERSION_MAJOR_MASK) == WSP_VERSION_MAJOR_1 &&
        capabilities_length <= length - offset && headers_length <= length - offset - capabilities_length;
    if (!is_valid) {
        gsm_bts_wtp_abort(transaction, WSP_ABORT_PROTOCOL_ERROR);
        return;
    }

    WspSession *previous = wsp_find_session(bts, flow);
    if (!previous && wsp->session_count == SESSIONS_MAX)
        previous = QTAILQ_FIRST(&wsp->sessions);
    if (previous) {
        wsp_abort_methods(bts, &previous->flow, WSP_ABORT_DISCONNECT);
        wsp_remove_session(bts, previous);
    }

    WspSession *session = g_new0(WspSession, 1);
    GString *headers = g_string_new(NULL);
    g_autoptr(GByteArray) capabilities = g_byte_array_new();
    session->id = ++wsp->next_session;
    session->flow = *flow;
    session->client_sdu_size = CLIENT_SDU_SIZE_DEFAULT;
    wsp_negotiate(session, &pdu[offset], capabilities_length, capabilities);
    wsp_decode_headers(&pdu[offset + capabilities_length], headers_length, headers);
    session->headers = g_string_free(headers, false);
    QTAILQ_INSERT_TAIL(&wsp->sessions, session, next);
    wsp->session_count++;

    g_autoptr(GByteArray) reply = g_byte_array_new();
    wsp_put_octet(reply, WSP_CONNECT_REPLY);
    wsp_put_uintvar(reply, session->id);
    wsp_put_uintvar(reply, capabilities->len);
    wsp_put_uintvar(reply, 0);
    g_byte_array_append(reply, capabilities->data, capabilities->len);
    gsm_bts_wtp_send_result(transaction, reply);
}

/* 8.2.5.2: the session goes on from the addresses of this transaction. */
static void wsp_handle_resume(
    GSMBtsWtpTransaction *transaction,
    const GSMBtsUdpFlow *flow,
    const uint8_t *pdu,
    size_t length
) {
    GSMBts *bts = gsm_bts_wtp_get_bts(transaction);
    uint32_t id;
    size_t id_length = wsp_decode_uintvar(&pdu[1], length - 1, &id);
    WspSession *session = id_length > 0 ? wsp_find_session_by_id(bts, id) : NULL;

    if (!session) {
        gsm_bts_wtp_abort(transaction, WSP_ABORT_DISCONNECT);
        return;
    }
    wsp_abort_methods(bts, &session->flow, WSP_ABORT_SUSPEND);
    session->flow = *flow;
    g_autoptr(GByteArray) reply = wsp_encode_reply(wsp_encode_status(200), "text/plain", NULL, NULL, 0);
    gsm_bts_wtp_send_result(transaction, reply);
}

/* 8.2.2.4 and 8.2.5.1: both name the session and have no answer. */
static void wsp_handle_session_end(GSMBts *bts, const uint8_t *pdu, size_t length) {
    uint32_t id;
    size_t id_length = wsp_decode_uintvar(&pdu[1], length - 1, &id);
    WspSession *session = id_length > 0 ? wsp_find_session_by_id(bts, id) : NULL;
    bool is_suspended = pdu[0] == WSP_SUSPEND;

    if (!session)
        return;
    wsp_abort_methods(bts, &session->flow, is_suspended ? WSP_ABORT_SUSPEND : WSP_ABORT_DISCONNECT);
    if (!is_suspended)
        wsp_remove_session(bts, session);
}

static void wsp_handle_method(
    GSMBtsWtpTransaction *transaction,
    const GSMBtsUdpFlow *flow,
    const uint8_t *pdu,
    size_t length
) {
    GSMBts *bts = gsm_bts_wtp_get_bts(transaction);
    const WspSession *session = wsp_find_session(bts, flow);

    if (!session) {
        gsm_bts_wtp_abort(transaction, WSP_ABORT_DISCONNECT);
        return;
    }
    WspRequest *request = g_new0(WspRequest, 1);
    request->bts = bts;
    request->flow = *flow;
    request->transaction = transaction;
    request->sdu_size_max = session->client_sdu_size;
    wsp_start_request(request, session->headers, pdu, length);
}

/* WAP-230 7.1: class 2 carries requests, and class 0 the end of a session. */
void gsm_bts_wsp_handle_invoke(
    GSMBtsWtpTransaction *transaction,
    const GSMBtsUdpFlow *flow,
    GSMBtsWtpClass class,
    const uint8_t *pdu,
    size_t length
) {
    if (class != GSM_BTS_WTP_CLASS_2) {
        if (length > 0 && (pdu[0] == WSP_DISCONNECT || pdu[0] == WSP_SUSPEND))
            wsp_handle_session_end(gsm_bts_wtp_get_bts(transaction), pdu, length);
        return;
    }
    if (length > 0 && pdu[0] == WSP_CONNECT) {
        wsp_handle_connect(transaction, flow, pdu, length);
    } else if (length > 0 && pdu[0] == WSP_RESUME) {
        wsp_handle_resume(transaction, flow, pdu, length);
    } else if (length > 0 && pdu[0] >= WSP_GET) {
        wsp_handle_method(transaction, flow, pdu, length);
    } else {
        gsm_bts_wtp_abort(transaction, WSP_ABORT_PROTOCOL_ERROR);
    }
}

/* 8.2.1: a request without a session starts with its transaction identifier; the answer has to fit one datagram. */
void gsm_bts_wsp_handle_datagram(GSMBts *bts, const GSMBtsUdpFlow *flow, const uint8_t *data, size_t length) {
    if (length < UNIT_TID_BYTES + 1 || data[UNIT_TID_BYTES] < WSP_GET)
        return;
    WspRequest *request = g_new0(WspRequest, 1);
    request->bts = bts;
    request->flow = *flow;
    request->unit_tid = data[0];
    request->sdu_size_max = GSM_BTS_UDP_PAYLOAD_MAX - UNIT_TID_BYTES;
    wsp_start_request(request, "", &data[UNIT_TID_BYTES], length - UNIT_TID_BYTES);
}

void gsm_bts_wsp_init(GSMBts *bts) {
    bts->wsp = g_new0(GSMBtsWsp, 1);
    QTAILQ_INIT(&bts->wsp->sessions);
    QTAILQ_INIT(&bts->wsp->requests);
}

void gsm_bts_wsp_cleanup(GSMBts *bts) {
    if (!bts->wsp)
        return;
    while (!QTAILQ_EMPTY(&bts->wsp->requests))
        wsp_remove_request(QTAILQ_FIRST(&bts->wsp->requests));
    while (!QTAILQ_EMPTY(&bts->wsp->sessions))
        wsp_remove_session(bts, QTAILQ_FIRST(&bts->wsp->sessions));
    g_free(bts->wsp);
}
