/* SPDX-License-Identifier: GPL-2.0-or-later */
#include "qemu/osdep.h"
#include "qemu/cutils.h"
#include "qemu/queue.h"
#include "io/channel-socket.h"
#include "qapi/error.h"
#include "hw/gsm/bts/bts.h"

/*
 * The HTTP proxy of the cell on a loopback port, to which nat.c sends the connections to the proxies and MMS centers of
 * operators. It answers requests to an MMS center itself and passes the others on to the Internet (RFC 2616).
 */

#define LOOPBACK "127.0.0.1"
#define DEFAULT_PORT "80"
#define CONNECTIONS_MAX 64
#define HEAD_MAX (16 * 1024)
#define RELAY_BUFFER_MAX (64 * 1024)
/* The longest response for the WAP gateway: no WSP client takes more. */
#define FETCH_MAX (1024 * 1024)
#define READ_CHUNK 4096
#define HEAD_END "\r\n\r\n"
#define MMS_CONTENT_TYPE "application/vnd.wap.mms-message"

typedef enum HttpState HttpState;
typedef struct HttpRequest HttpRequest;
typedef struct HttpStream HttpStream;
typedef struct HttpConnection HttpConnection;

/* REPLYING sends the rest of the output to the client and closes. */
enum HttpState {
    HTTP_READING_HEAD,
    HTTP_READING_BODY,
    HTTP_CONNECTING,
    HTTP_RELAYING,
    HTTP_REPLYING,
    HTTP_CLOSED,
};

/* HttpRequest: @path is what the server of @host and @port gets; @headers are those to pass on. */
struct HttpRequest {
    char *method;
    char *path;
    char *version;
    char *host;
    char *port;
    GString *headers;
    uint64_t content_length;
    bool is_chunked;
    bool expects_continue;
};

/* HttpStream: one side of a connection; @is_ended after its last byte came, @is_shut after ours went out. */
struct HttpStream {
    HttpConnection *connection;
    QIOChannel *channel;
    GByteArray *output;
    guint watch;
    bool is_ended;
    bool is_shut;
};

/*
 * HttpConnection: @input is the part of the request that is not handled yet. A request of the WAP gateway has no client
 * channel; @done gets its response.
 */
struct HttpConnection {
    GSMBtsHttp *http;
    HttpState state;
    HttpStream client;
    HttpStream server;
    GByteArray *input;
    HttpRequest request;
    bool is_connecting;
    GSMBtsHttpDone *done;
    void *opaque;
    QTAILQ_ENTRY(HttpConnection) next;
};

struct GSMBtsHttp {
    GSMBts *bts;
    QIOChannelSocket *listener;
    guint watch;
    uint16_t port;
    QTAILQ_HEAD(, HttpConnection) connections;
    size_t connection_count;
};

static void http_advance(HttpConnection *connection);

static void http_clear_request(HttpRequest *request) {
    g_free(request->method);
    g_free(request->path);
    g_free(request->version);
    g_free(request->host);
    g_free(request->port);
    if (request->headers)
        g_string_free(request->headers, true);
}

static void http_clear_stream(HttpStream *stream) {
    if (stream->watch)
        g_source_remove(stream->watch);
    stream->watch = 0;
    if (stream->channel)
        object_unref(OBJECT(stream->channel));
    stream->channel = NULL;
}

/* A connection attempt cannot be called off: its callback frees the connection then. */
static void http_release(HttpConnection *connection) {
    if (connection->http) {
        QTAILQ_REMOVE(&connection->http->connections, connection, next);
        connection->http->connection_count--;
        connection->http = NULL;
    }
    connection->state = HTTP_CLOSED;
    http_clear_stream(&connection->client);
    if (connection->is_connecting)
        return;
    http_clear_stream(&connection->server);
    http_clear_request(&connection->request);
    g_byte_array_unref(connection->client.output);
    g_byte_array_unref(connection->server.output);
    g_byte_array_unref(connection->input);
    g_free(connection);
}

static void http_put_text(GByteArray *output, const char *text) {
    g_byte_array_append(output, (const uint8_t *) text, strlen(text));
}

static void http_reply(HttpConnection *connection, const char *status, const GByteArray *body) {
    GByteArray *output = connection->client.output;
    g_autofree char *head = g_strdup_printf("HTTP/1.1 %s\r\n%sContent-Length: %u\r\nConnection: close" HEAD_END,
        status, body ? "Content-Type: " MMS_CONTENT_TYPE "\r\n" : "", body ? body->len : 0);

    http_put_text(output, head);
    if (body)
        g_byte_array_append(output, body->data, body->len);
    connection->state = HTTP_REPLYING;
}

static void http_set_authority(HttpRequest *request, const char *authority) {
    const char *user_end = strrchr(authority, '@');
    const char *host = user_end ? user_end + 1 : authority;
    const char *colon = strrchr(host, ':');

    g_free(request->host);
    g_free(request->port);
    request->host = colon ? g_strndup(host, colon - host) : g_strdup(host);
    request->port = g_strdup(colon && colon[1] ? colon + 1 : DEFAULT_PORT);
}

/* RFC 2616 5.1.2 and 5.2: the absolute URI of a proxy request names the server, before any Host header. */
static bool http_parse_target(HttpRequest *request, const char *target) {
    const char *authority;

    if (strcmp(request->method, "CONNECT") == 0) {
        http_set_authority(request, target);
        request->path = g_strdup("");
        return true;
    }
    if (!g_ascii_strncasecmp(target, "http://", strlen("http://"))) {
        authority = target + strlen("http://");
        size_t length = strcspn(authority, "/?");
        g_autofree char *server = g_strndup(authority, length);
        http_set_authority(request, server);
        request->path = g_strdup_printf("%s%s", authority[length] == '/' ? "" : "/", &authority[length]);
        return true;
    }
    request->path = g_strdup(target);
    return target[0] == '/' || strcmp(target, "*") == 0;
}

/* RFC 2616 13.5.1, with Host, which the proxy writes itself (14.23). */
static bool http_is_forwarded(const char *name, char **connection_options) {
    static const char *const dropped[] = {
        "Connection", "Keep-Alive", "Proxy-Authenticate", "Proxy-Authorization", "Proxy-Connection", "TE", "Trailer",
        "Upgrade", "Host",
    };

    for (size_t i = 0; i < ARRAY_SIZE(dropped); i++) {
        if (g_ascii_strcasecmp(name, dropped[i]) == 0)
            return false;
    }
    for (char **option = connection_options; option && *option; option++) {
        if (g_ascii_strcasecmp(name, g_strstrip(*option)) == 0)
            return false;
    }
    return true;
}

static bool http_parse_header(HttpRequest *request, const char *name, const char *value, char **connection_options) {
    if (g_ascii_strcasecmp(name, "Host") == 0) {
        if (!request->host)
            http_set_authority(request, value);
    } else if (g_ascii_strcasecmp(name, "Content-Length") == 0) {
        if (!g_ascii_string_to_unsigned(value, 10, 0, INT64_MAX, &request->content_length, NULL))
            return false;
    } else if (g_ascii_strcasecmp(name, "Transfer-Encoding") == 0) {
        request->is_chunked = g_ascii_strcasecmp(value, "identity") != 0;
    } else if (g_ascii_strcasecmp(name, "Expect") == 0) {
        request->expects_continue = g_ascii_strcasecmp(value, "100-continue") == 0;
    }
    if (http_is_forwarded(name, connection_options))
        g_string_append_printf(request->headers, "%s: %s\r\n", name, value);
    return true;
}

static char **http_split_connection_options(char **lines) {
    for (char **line = lines; *line; line++) {
        if (g_ascii_strncasecmp(*line, "Connection:", strlen("Connection:")) == 0)
            return g_strsplit(*line + strlen("Connection:"), ",", -1);
    }
    return NULL;
}

/* RFC 2616 2.2: a line that starts with white space continues the header before it. */
static void http_unfold(char *head) {
    for (char *line = strstr(head, "\r\n"); line; line = strstr(line + 1, "\r\n")) {
        if (line[2] == ' ' || line[2] == '\t')
            line[0] = line[1] = ' ';
    }
}

static bool http_parse_head(HttpRequest *request, char *head) {
    http_unfold(head);
    g_auto(GStrv) lines = g_strsplit(head, "\r\n", -1);
    g_auto(GStrv) fields = g_strsplit(lines[0] ? lines[0] : "", " ", -1);
    if (!lines[0] || g_strv_length(fields) != 3 || !g_str_has_prefix(fields[2], "HTTP/1."))
        return false;

    request->method = g_strdup(fields[0]);
    request->version = g_strdup(fields[2]);
    request->headers = g_string_new(NULL);
    if (!http_parse_target(request, fields[1]))
        return false;
    g_auto(GStrv) connection_options = http_split_connection_options(&lines[1]);
    for (char **line = &lines[1]; *line; line++) {
        char *colon = strchr(*line, ':');
        if (!colon)
            return false;
        *colon = '\0';
        if (!http_parse_header(request, g_strstrip(*line), g_strstrip(colon + 1), connection_options))
            return false;
    }
    return true;
}

static void http_send_to_server(HttpConnection *connection) {
    const HttpRequest *request = &connection->request;
    GByteArray *output = connection->server.output;
    bool has_port = strcmp(request->port, DEFAULT_PORT) != 0;

    connection->state = HTTP_RELAYING;
    if (strcmp(request->method, "CONNECT") == 0) {
        http_put_text(connection->client.output, "HTTP/1.1 200 Connection established" HEAD_END);
    } else {
        g_autofree char *head = g_strdup_printf(
            "%s %s %s\r\nHost: %s%s%s\r\n%sVia: 1.1 " TYPE_GSM_BTS "\r\nConnection: close" HEAD_END,
            request->method, request->path, request->version, request->host, has_port ? ":" : "",
            has_port ? request->port : "", request->headers->str);
        http_put_text(output, head);
    }
    g_byte_array_append(output, connection->input->data, connection->input->len);
    g_byte_array_set_size(connection->input, 0);
}

static void http_handle_connected(QIOTask *task, void *opaque) {
    HttpConnection *connection = opaque;
    Error *error = NULL;
    bool is_connected = !qio_task_propagate_error(task, &error);

    connection->is_connecting = false;
    if (connection->state == HTTP_CLOSED) {
        error_free(error);
        http_release(connection);
        return;
    }
    if (is_connected && qio_channel_set_blocking(connection->server.channel, false, &error)) {
        http_send_to_server(connection);
    } else {
        http_reply(connection, "502 Bad Gateway", NULL);
    }
    error_free(error);
    http_advance(connection);
}

static void http_connect(HttpConnection *connection) {
    SocketAddress address = {
        .type = SOCKET_ADDRESS_TYPE_INET,
        .u.inet = { .host = connection->request.host, .port = connection->request.port },
    };
    QIOChannelSocket *socket = qio_channel_socket_new();

    connection->state = HTTP_CONNECTING;
    connection->is_connecting = true;
    connection->server.channel = QIO_CHANNEL(socket);
    qio_channel_socket_connect_async(socket, &address, http_handle_connected, connection, NULL, NULL);
}

static void http_handle_mms_request(HttpConnection *connection) {
    const HttpRequest *request = &connection->request;
    GSMBts *bts = connection->http->bts;
    g_autoptr(GByteArray) answer = g_byte_array_new();

    if (strcmp(request->method, "GET") == 0) {
        gsm_bts_mmsc_retrieve(bts, request->path, answer);
    } else if (strcmp(request->method, "POST") == 0) {
        gsm_bts_mmsc_handle_pdu(bts, connection->input->data, request->content_length, answer);
    } else {
        http_reply(connection, "405 Method Not Allowed\r\nAllow: GET, POST", NULL);
        return;
    }
    http_reply(connection, "200 OK", answer);
}

/* An HTTP/1.0 client may leave Host out of a request to an MMS center it reached without a proxy. */
static void http_handle_head(HttpConnection *connection) {
    const HttpRequest *request = &connection->request;
    bool is_connect = strcmp(request->method, "CONNECT") == 0;

    if (is_connect || (request->host && !gsm_bts_nat_is_mmsc(request->host))) {
        http_connect(connection);
    } else if (request->is_chunked) {
        http_reply(connection, "411 Length Required", NULL);
    } else if (request->content_length > GSM_BTS_MMS_MAX) {
        http_reply(connection, "413 Request Entity Too Large", NULL);
    } else {
        connection->state = HTTP_READING_BODY;
        if (request->expects_continue)
            http_put_text(connection->client.output, "HTTP/1.1 100 Continue" HEAD_END);
    }
}

static void http_read_head(HttpConnection *connection) {
    GByteArray *input = connection->input;
    const char *text = (const char *) input->data;
    const char *end = input->len > 0 ? g_strstr_len(text, input->len, HEAD_END) : NULL;

    if (!end) {
        if (input->len > HEAD_MAX)
            http_reply(connection, "400 Bad Request", NULL);
        return;
    }
    size_t length = end - text;
    g_autofree char *head = g_strndup(text, length);
    g_byte_array_remove_range(input, 0, length + strlen(HEAD_END));
    if (http_parse_head(&connection->request, head)) {
        http_handle_head(connection);
    } else {
        http_reply(connection, "400 Bad Request", NULL);
    }
}

/* Returns false when the other side is gone. */
static bool http_read(HttpStream *stream, GByteArray *target) {
    uint8_t buffer[READ_CHUNK];
    ssize_t count = qio_channel_read(stream->channel, buffer, sizeof(buffer), NULL);

    if (count == QIO_CHANNEL_ERR_BLOCK)
        return true;
    if (count < 0)
        return false;
    if (count == 0)
        stream->is_ended = true;
    g_byte_array_append(target, buffer, count);
    return true;
}

static bool http_write(HttpStream *stream) {
    ssize_t count = qio_channel_write(stream->channel, stream->output->data, stream->output->len, NULL);

    if (count == QIO_CHANNEL_ERR_BLOCK)
        return true;
    if (count < 0)
        return false;
    g_byte_array_remove_range(stream->output, 0, count);
    return true;
}

static void http_finish_fetch(HttpConnection *connection, const GByteArray *response) {
    GSMBtsHttpDone *done = connection->done;

    connection->done = NULL;
    done(connection->opaque, response);
}

static void http_lose(HttpConnection *connection) {
    if (connection->done)
        http_finish_fetch(connection, NULL);
    http_release(connection);
}

static gboolean http_handle_ready(QIOChannel *_channel, GIOCondition condition, void *opaque) {
    HttpStream *stream = opaque;
    HttpConnection *connection = stream->connection;
    HttpStream *other = stream == &connection->client ? &connection->server : &connection->client;
    bool is_alive = true;

    stream->watch = 0;
    if (condition & G_IO_OUT)
        is_alive = http_write(stream);
    if (is_alive && (condition & G_IO_IN))
        is_alive = http_read(stream, connection->state == HTTP_RELAYING ? other->output : connection->input);
    if (is_alive) {
        http_advance(connection);
    } else {
        http_lose(connection);
    }
    return G_SOURCE_REMOVE;
}

static void http_watch(HttpStream *stream, bool wants_input) {
    GIOCondition condition = (wants_input ? G_IO_IN : 0) | (stream->output->len > 0 ? G_IO_OUT : 0);

    if (stream->watch)
        g_source_remove(stream->watch);
    stream->watch = condition ?
        qio_channel_add_watch(stream->channel, condition, http_handle_ready, stream, NULL) : 0;
}

static bool http_is_finished(const HttpConnection *connection) {
    bool is_sent = connection->done || connection->client.output->len == 0;

    switch (connection->state) {
        case HTTP_READING_HEAD:
        case HTTP_READING_BODY:
            return connection->client.is_ended;
        case HTTP_RELAYING:
            return connection->server.is_ended && is_sent;
        case HTTP_REPLYING:
            return is_sent;
        case HTTP_CONNECTING:
        case HTTP_CLOSED:
            return false;
    }
    g_assert_not_reached();
}

/* Handles what has come, then waits for more or closes. */
static void http_advance(HttpConnection *connection) {
    HttpStream *client = &connection->client;
    HttpStream *server = &connection->server;

    if (connection->state == HTTP_READING_HEAD)
        http_read_head(connection);
    if (connection->state == HTTP_READING_BODY && connection->input->len >= connection->request.content_length)
        http_handle_mms_request(connection);
    if (http_is_finished(connection)) {
        if (connection->done)
            http_finish_fetch(connection, connection->client.output);
        http_release(connection);
        return;
    }
    if (connection->done && client->output->len >= FETCH_MAX) {
        http_lose(connection);
        return;
    }

    bool is_reading = connection->state == HTTP_READING_HEAD || connection->state == HTTP_READING_BODY;
    bool is_relaying = connection->state == HTTP_RELAYING;
    bool can_send = is_reading || (is_relaying && server->output->len < RELAY_BUFFER_MAX);
    bool can_receive = connection->done || client->output->len < RELAY_BUFFER_MAX;
    if (client->channel)
        http_watch(client, !client->is_ended && can_send);
    if (!is_relaying)
        return;
    http_watch(server, !server->is_ended && can_receive);
    if (client->is_ended && server->output->len == 0 && !server->is_shut) {
        server->is_shut = true;
        qio_channel_shutdown(server->channel, QIO_CHANNEL_SHUTDOWN_WRITE, NULL);
    }
}

static HttpConnection *http_create_connection(GSMBtsHttp *http) {
    if (http->connection_count >= CONNECTIONS_MAX)
        http_lose(QTAILQ_FIRST(&http->connections));

    HttpConnection *connection = g_new0(HttpConnection, 1);
    connection->http = http;
    connection->client.connection = connection;
    connection->client.output = g_byte_array_new();
    connection->server.connection = connection;
    connection->server.output = g_byte_array_new();
    connection->input = g_byte_array_new();
    QTAILQ_INSERT_TAIL(&http->connections, connection, next);
    http->connection_count++;
    return connection;
}

static gboolean http_handle_client(QIOChannel *_channel, GIOCondition _condition, void *opaque) {
    GSMBtsHttp *http = opaque;
    QIOChannelSocket *socket = qio_channel_socket_accept(http->listener, NULL);

    if (!socket)
        return G_SOURCE_CONTINUE;
    if (!qio_channel_set_blocking(QIO_CHANNEL(socket), false, NULL)) {
        object_unref(OBJECT(socket));
        return G_SOURCE_CONTINUE;
    }
    HttpConnection *connection = http_create_connection(http);
    connection->client.channel = QIO_CHANNEL(socket);
    http_advance(connection);
    return G_SOURCE_CONTINUE;
}

void gsm_bts_http_fetch(GSMBts *bts, const GByteArray *request, GSMBtsHttpDone *done, void *opaque) {
    HttpConnection *connection = http_create_connection(bts->http);

    connection->done = done;
    connection->opaque = opaque;
    g_byte_array_append(connection->input, request->data, request->len);
    http_advance(connection);
}

void gsm_bts_http_cancel(GSMBts *bts, void *opaque) {
    HttpConnection *connection;

    QTAILQ_FOREACH(connection, &bts->http->connections, next) {
        if (connection->done && connection->opaque == opaque) {
            connection->done = NULL;
            http_release(connection);
            return;
        }
    }
}

uint16_t gsm_bts_http_get_port(const GSMBts *bts) {
    return bts->http->port;
}

bool gsm_bts_http_init(GSMBts *bts, Error **errp) {
    SocketAddress any = {
        .type = SOCKET_ADDRESS_TYPE_INET,
        .u.inet = { .host = (char *) LOOPBACK, .port = (char *) "0" },
    };
    GSMBtsHttp *http = g_new0(GSMBtsHttp, 1);

    bts->http = http;
    http->bts = bts;
    QTAILQ_INIT(&http->connections);
    http->listener = qio_channel_socket_new();
    if (qio_channel_socket_listen_sync(http->listener, &any, CONNECTIONS_MAX, errp) < 0)
        return false;
    g_autoptr(SocketAddress) local = qio_channel_socket_get_local_address(http->listener, errp);
    if (!local)
        return false;
    http->port = g_ascii_strtoull(local->u.inet.port, NULL, 10);
    http->watch = qio_channel_add_watch(QIO_CHANNEL(http->listener), G_IO_IN, http_handle_client, http, NULL);
    return true;
}

void gsm_bts_http_cleanup(GSMBts *bts) {
    GSMBtsHttp *http = bts->http;

    if (!http)
        return;
    while (!QTAILQ_EMPTY(&http->connections))
        http_lose(QTAILQ_FIRST(&http->connections));
    if (http->watch)
        g_source_remove(http->watch);
    object_unref(OBJECT(http->listener));
    g_free(http);
}
