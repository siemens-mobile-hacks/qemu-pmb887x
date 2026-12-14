/* SPDX-License-Identifier: GPL-2.0-or-later */
#include "qemu/osdep.h"
#include "qemu/bswap.h"
#include "qom/object_interfaces.h"
#include "qemu/error-report.h"
#include "qemu/sockets.h"
#include "qemu/units.h"
#include "io/net-listener.h"
#include "hw/usb/slave-host.h"
#include "desc.h"

#define USBIP_VERSION 0x0111
#define USBIP_BUS_ID "1-1"
#define USBIP_DEVICE_ID 0x00010001
#define USBIP_URB_SHORT_NOT_OK 0x0001
#define USBIP_URB_ZERO_PACKET 0x0040
#define USBIP_MAX_TRANSFER (4 * MiB)
#define USBIP_MAX_BUFFERED (16 * MiB)
#define USBIP_MAX_REQUESTS 1024
#define USBIP_MAX_CLIENTS 16

typedef enum USBIPOperation {
    USBIP_REQ_IMPORT = 0x8003,
    USBIP_REP_IMPORT = 0x0003,
    USBIP_REQ_DEVLIST = 0x8005,
    USBIP_REP_DEVLIST = 0x0005,
} USBIPOperation;

typedef enum USBIPCommand {
    USBIP_CMD_SUBMIT = 1,
    USBIP_CMD_UNLINK = 2,
    USBIP_RET_SUBMIT = 3,
    USBIP_RET_UNLINK = 4,
} USBIPCommand;

typedef enum USBIPStatus {
    USBIP_OK = 0,
    USBIP_IO_ERROR = -5,
    USBIP_STALLED = -32,
    USBIP_OVERFLOW = -75,
    USBIP_SHORT = -121,
    USBIP_CANCELLED = -104,
} USBIPStatus;

typedef struct USBIPHeader USBIPHeader;
typedef struct USBIPDevice USBIPDevice;
typedef struct USBIPInterface USBIPInterface;
typedef struct USBIPMessage USBIPMessage;
#define TYPE_USB_SLAVE_USBIP "usb-slave-usbip"
OBJECT_DECLARE_SIMPLE_TYPE(USBIPServer, USB_SLAVE_USBIP)
typedef struct USBIPClient USBIPClient;
typedef struct USBIPRequest USBIPRequest;

struct USBIPHeader {
    uint16_t version;
    uint16_t operation;
    uint32_t status;
};

struct USBIPDevice {
    char path[256];
    char bus_id[32];
    uint32_t bus;
    uint32_t device;
    uint32_t speed;
    uint16_t vendor_id;
    uint16_t product_id;
    uint16_t revision;
    uint8_t device_class;
    uint8_t subclass;
    uint8_t protocol;
    uint8_t configuration;
    uint8_t configurations;
    uint8_t interfaces;
};

struct USBIPInterface {
    uint8_t class;
    uint8_t subclass;
    uint8_t protocol;
    uint8_t padding;
};

struct USBIPMessage {
    uint32_t command;
    uint32_t sequence;
    uint32_t device;
    uint32_t direction;
    uint32_t endpoint;
    union {
        uint32_t flags;
        uint32_t unlink_sequence;
        uint32_t status;
    };
    uint32_t length;
    uint32_t start_frame;
    uint32_t packets;
    uint32_t interval;
    USBSlaveSetup setup;
};

_Static_assert(sizeof(USBIPHeader) == 8, "USB/IP operation header");
_Static_assert(sizeof(USBIPDevice) == 312, "USB/IP device record");
_Static_assert(sizeof(USBIPInterface) == 4, "USB/IP interface record");
_Static_assert(sizeof(USBIPMessage) == 48, "USB/IP URB header");

struct USBIPServer {
    USBSlaveHost parent_obj;
    char *listen;
    bool auto_attach;
    QIONetListener *listener;
    GList *clients;
    USBIPClient *owner;
    USBIPDevice device;
    USBIPInterface interfaces[UINT8_MAX];
    bool available;
    char *attach_host;
    char *attach_port;
    guint attach_source;
    bool client_detached;
};

struct USBIPClient {
    USBIPServer *server;
    QIOChannel *channel;
    guint read_watch;
    guint write_watch;
    GByteArray *input;
    GByteArray *output;
    GHashTable *requests;
    size_t pending_bytes;
    bool close_after_write;
};

struct USBIPRequest {
    USBSlaveTransfer transfer;
    USBIPClient *client;
    uint32_t sequence;
    bool input;
    bool short_not_ok;
};

static gboolean usbip_write(QIOChannel *channel, GIOCondition condition, gpointer opaque);

static void usbip_client_close(USBIPClient *client) {
    USBIPServer *server = client->server;
    bool imported = server->owner == client;
    if (imported)
        server->owner = NULL;
    server->clients = g_list_remove(server->clients, client);
    if (client->read_watch)
        g_source_remove(client->read_watch);
    if (client->write_watch)
        g_source_remove(client->write_watch);
    qio_channel_close(client->channel, NULL);
    object_unref(OBJECT(client->channel));
    if (imported) {
        usb_slave_host_reset(&server->parent_obj);
        server->client_detached = true;
    }
    g_assert(g_hash_table_size(client->requests) == 0);
    g_hash_table_unref(client->requests);
    g_byte_array_unref(client->input);
    g_byte_array_unref(client->output);
    g_free(client);
}

static void usbip_queue(USBIPClient *client, const void *data, size_t length) {
    if (!length)
        return;
    g_byte_array_append(client->output, data, length);
    if (!client->write_watch) {
        client->write_watch = qio_channel_add_watch(client->channel, G_IO_OUT | G_IO_HUP | G_IO_ERR,
            usbip_write, client, NULL);
    }
}

static gboolean usbip_write(QIOChannel *channel, GIOCondition condition, gpointer opaque) {
    USBIPClient *client = opaque;
    GByteArray *output = client->output;
    ssize_t written = qio_channel_write(channel, output->data, output->len, NULL);
    if (written == QIO_CHANNEL_ERR_BLOCK && !(condition & (G_IO_HUP | G_IO_ERR)))
        return G_SOURCE_CONTINUE;
    if (written > 0) {
        g_byte_array_remove_range(output, 0, written);
        if (output->len)
            return G_SOURCE_CONTINUE;
    }
    client->write_watch = 0;
    if (written <= 0 || client->close_after_write)
        usbip_client_close(client);
    return G_SOURCE_REMOVE;
}

static USBIPStatus usbip_transfer_status(USBIPRequest *request, int status) {
    switch (status) {
        case USB_RET_SUCCESS:
            if (request->short_not_ok && request->transfer.actual < request->transfer.length)
                return USBIP_SHORT;
            return USBIP_OK;
        case USB_RET_STALL:
            return USBIP_STALLED;
        case USB_RET_BABBLE:
            return USBIP_OVERFLOW;
        default:
            return USBIP_IO_ERROR;
    }
}

static void usbip_complete(USBSlaveTransfer *transfer, int status) {
    USBIPRequest *request = container_of(transfer, USBIPRequest, transfer);
    USBIPClient *client = request->client;
    g_hash_table_remove(client->requests, GUINT_TO_POINTER(request->sequence));
    client->pending_bytes -= transfer->length;
    if (status != USB_RET_REMOVE_FROM_QUEUE && status != USB_RET_NODEV) {
        USBIPMessage reply = {
            .command = cpu_to_be32(USBIP_RET_SUBMIT),
            .sequence = request->sequence,
            .status = cpu_to_be32(usbip_transfer_status(request, status)),
            .length = cpu_to_be32(transfer->actual),
        };
        usbip_queue(client, &reply, sizeof(reply));
        if (request->input)
            usbip_queue(client, transfer->data, transfer->actual);
    }
    g_free(transfer->data);
    g_free(request);
}

static void usbip_unlink(USBIPClient *client, const USBIPMessage *message) {
    USBIPRequest *request = g_hash_table_lookup(client->requests, GUINT_TO_POINTER(message->unlink_sequence));
    USBIPMessage reply = {
        .command = cpu_to_be32(USBIP_RET_UNLINK),
        .sequence = message->sequence,
        .status = cpu_to_be32(request ? USBIP_CANCELLED : USBIP_OK),
    };
    if (request)
        usb_slave_cancel(&client->server->parent_obj, &request->transfer);
    usbip_queue(client, &reply, sizeof(reply));
}

static bool usbip_submit(USBIPClient *client, const USBIPMessage *message, const uint8_t *payload) {
    uint32_t ep = be32_to_cpu(message->endpoint);
    uint32_t direction = be32_to_cpu(message->direction);
    uint32_t size = be32_to_cpu(message->length);
    if (ep > USB_MAX_ENDPOINTS || direction > 1)
        return false;
    if (message->packets && message->packets != UINT32_MAX)
        return false;
    if (ep == 0 && (le16_to_cpu(message->setup.length) != size ||
        (size && (message->setup.type >> 7) != direction))) {
        return false;
    }
    if (g_hash_table_size(client->requests) >= USBIP_MAX_REQUESTS)
        return false;
    if (client->pending_bytes + client->output->len + size > USBIP_MAX_BUFFERED)
        return false;

    uint32_t flags = be32_to_cpu(message->flags);
    USBIPRequest *request = g_new0(USBIPRequest, 1);
    request->client = client;
    request->sequence = message->sequence;
    request->input = direction;
    request->short_not_ok = flags & USBIP_URB_SHORT_NOT_OK;
    request->transfer = (USBSlaveTransfer) {
        .endpoint = direction && ep ? ep | USB_DIR_IN : ep,
        .setup = message->setup,
        .length = size,
        .data = g_malloc(size),
        .zero_packet = ep && !direction && (flags & USBIP_URB_ZERO_PACKET),
        .complete = usbip_complete,
    };
    if (!direction && size)
        memcpy(request->transfer.data, payload, size);
    g_hash_table_insert(client->requests, GUINT_TO_POINTER(request->sequence), request);
    client->pending_bytes += size;
    if (!usb_slave_submit(&client->server->parent_obj, &request->transfer))
        usbip_complete(&request->transfer, USB_RET_STALL);
    return true;
}

static bool usbip_process_requests(USBIPClient *client) {
    GByteArray *input = client->input;
    while (input->len >= sizeof(USBIPMessage)) {
        const USBIPMessage *message = (const USBIPMessage *) input->data;
        if (be32_to_cpu(message->device) != USBIP_DEVICE_ID)
            return false;
        if (g_hash_table_contains(client->requests, GUINT_TO_POINTER(message->sequence)))
            return false;
        if (client->output->len >= USBIP_MAX_BUFFERED)
            return false;
        size_t length = sizeof(*message);
        switch (be32_to_cpu(message->command)) {
            case USBIP_CMD_UNLINK:
                usbip_unlink(client, message);
                break;
            case USBIP_CMD_SUBMIT: {
                uint32_t size = be32_to_cpu(message->length);
                if (size > USBIP_MAX_TRANSFER)
                    return false;
                if (!message->direction)
                    length += size;
                if (input->len < length)
                    return true;
                if (!usbip_submit(client, message, input->data + sizeof(*message)))
                    return false;
                break;
            }
            default:
                return false;
        }
        g_byte_array_remove_range(input, 0, length);
    }
    return true;
}

static bool usbip_process_operation(USBIPClient *client) {
    USBIPServer *server = client->server;
    GByteArray *input = client->input;
    if (input->len < sizeof(USBIPHeader))
        return true;
    const USBIPHeader *header = (const USBIPHeader *) input->data;
    if (be16_to_cpu(header->version) != USBIP_VERSION || header->status)
        return false;
    USBIPHeader reply = { .version = header->version };
    bool available = server->available && !server->owner;
    switch (be16_to_cpu(header->operation)) {
        case USBIP_REQ_DEVLIST: {
            reply.operation = cpu_to_be16(USBIP_REP_DEVLIST);
            uint32_t count = cpu_to_be32(available);
            usbip_queue(client, &reply, sizeof(reply));
            usbip_queue(client, &count, sizeof(count));
            if (available) {
                usbip_queue(client, &server->device, sizeof(server->device));
                usbip_queue(client, server->interfaces, sizeof(USBIPInterface) * server->device.interfaces);
            }
            client->close_after_write = true;
            return true;
        }
        case USBIP_REQ_IMPORT: {
            size_t length = sizeof(*header) + sizeof(server->device.bus_id);
            if (input->len < length)
                return true;
            reply.operation = cpu_to_be16(USBIP_REP_IMPORT);
            if (!available || memcmp(input->data + sizeof(*header), USBIP_BUS_ID, sizeof(USBIP_BUS_ID))) {
                reply.status = cpu_to_be32(1);
                usbip_queue(client, &reply, sizeof(reply));
                client->close_after_write = true;
                return true;
            }
            server->owner = client;
            usbip_queue(client, &reply, sizeof(reply));
            usbip_queue(client, &server->device, sizeof(server->device));
            g_byte_array_remove_range(input, 0, length);
            return usbip_process_requests(client);
        }
        default:
            return false;
    }
}

static gboolean usbip_read(QIOChannel *channel, GIOCondition condition, gpointer opaque) {
    USBIPClient *client = opaque;
    uint8_t buffer[16384];
    ssize_t size = qio_channel_read(channel, buffer, sizeof(buffer), NULL);
    if (size == QIO_CHANNEL_ERR_BLOCK && !(condition & (G_IO_HUP | G_IO_ERR)))
        return G_SOURCE_CONTINUE;
    if (size > 0) {
        g_byte_array_append(client->input, buffer, size);
        bool imported = client->server->owner == client;
        bool accepted = imported ? usbip_process_requests(client) : usbip_process_operation(client);
        if (accepted && !client->close_after_write)
            return G_SOURCE_CONTINUE;
        if (accepted) {
            client->read_watch = 0;
            return G_SOURCE_REMOVE;
        }
    }
    client->read_watch = 0;
    usbip_client_close(client);
    return G_SOURCE_REMOVE;
}

static void usbip_accept(QIONetListener *_listener, QIOChannelSocket *socket, gpointer opaque) {
    USBIPServer *server = opaque;
    if (g_list_length(server->clients) >= USBIP_MAX_CLIENTS)
        return;
    QIOChannel *channel = QIO_CHANNEL(socket);
    if (!qio_channel_set_blocking(channel, false, NULL))
        return;
    qio_channel_set_delay(channel, false);
    USBIPClient *client = g_new0(USBIPClient, 1);
    client->server = server;
    client->channel = QIO_CHANNEL(object_ref(OBJECT(channel)));
    client->input = g_byte_array_new();
    client->output = g_byte_array_new();
    client->requests = g_hash_table_new(NULL, NULL);
    client->read_watch = qio_channel_add_watch(channel, G_IO_IN | G_IO_HUP | G_IO_ERR, usbip_read, client, NULL);
    server->clients = g_list_prepend(server->clients, client);
}

static void usbip_attach_done(GPid pid, int status, gpointer _opaque) {
    if (status)
        error_report("USB/IP auto-attach failed for bus " USBIP_BUS_ID);
    g_spawn_close_pid(pid);
}

static gboolean usbip_attach(gpointer opaque) {
    USBIPServer *server = opaque;
    server->attach_source = 0;
    if (server->owner)
        return G_SOURCE_REMOVE;
    const char *args[] = {
        "usbip", "--tcp-port", server->attach_port,
        "attach", "-r", server->attach_host, "-b", USBIP_BUS_ID, NULL,
    };
    g_autoptr(GError) error = NULL;
    GPid pid;
    GSpawnFlags flags = G_SPAWN_SEARCH_PATH | G_SPAWN_DO_NOT_REAP_CHILD;
    if (g_spawn_async(NULL, (char **) args, NULL, flags, NULL, NULL, &pid, &error)) {
        g_child_watch_add(pid, usbip_attach_done, NULL);
    } else {
        error_report("USB/IP auto-attach failed: %s", error->message);
    }
    return G_SOURCE_REMOVE;
}

static void usbip_connected(USBSlaveHost *host, const USBSlaveDescriptors *descriptors) {
    USBIPServer *server = USB_SLAVE_USBIP(host);
    const USBDescriptor *device = (const USBDescriptor *) descriptors->device;
    const USBDescriptor *config = (const USBDescriptor *) descriptors->config;
    server->device = (USBIPDevice) {
        .path = "/sys/devices/virtual/usb1/" USBIP_BUS_ID,
        .bus_id = USBIP_BUS_ID,
        .bus = cpu_to_be32(USBIP_DEVICE_ID >> 16),
        .device = cpu_to_be32(USBIP_DEVICE_ID & 0xffff),
        .speed = cpu_to_be32(2),
        .vendor_id = cpu_to_be16(lduw_le_p(&device->u.device.idVendor_lo)),
        .product_id = cpu_to_be16(lduw_le_p(&device->u.device.idProduct_lo)),
        .revision = cpu_to_be16(lduw_le_p(&device->u.device.bcdDevice_lo)),
        .device_class = device->u.device.bDeviceClass,
        .subclass = device->u.device.bDeviceSubClass,
        .protocol = device->u.device.bDeviceProtocol,
        .configuration = config->u.config.bConfigurationValue,
        .configurations = device->u.device.bNumConfigurations,
    };

    size_t offset = 0;
    while (offset < descriptors->config_size) {
        const USBDescriptor *desc = (const USBDescriptor *) (descriptors->config + offset);
        offset += desc->bLength;
        if (desc->bDescriptorType != USB_DT_INTERFACE || desc->u.interface.bAlternateSetting)
            continue;
        if (server->device.interfaces == ARRAY_SIZE(server->interfaces))
            return;
        server->interfaces[server->device.interfaces++] = (USBIPInterface) {
            .class = desc->u.interface.bInterfaceClass,
            .subclass = desc->u.interface.bInterfaceSubClass,
            .protocol = desc->u.interface.bInterfaceProtocol,
        };
    }
    server->available = true;
    if (server->attach_host && !server->client_detached)
        server->attach_source = g_idle_add(usbip_attach, server);
}

static void usbip_disconnected(USBSlaveHost *host) {
    USBIPServer *server = USB_SLAVE_USBIP(host);
    server->available = false;
    server->client_detached = false;
    if (server->attach_source) {
        g_source_remove(server->attach_source);
        server->attach_source = 0;
    }
    if (server->owner) {
        USBIPClient *client = server->owner;
        server->owner = NULL;
        usbip_client_close(client);
    }
}

static void usbip_finalize(Object *obj) {
    USBIPServer *server = USB_SLAVE_USBIP(obj);
    if (server->listener) {
        qio_net_listener_disconnect(server->listener);
        object_unref(OBJECT(server->listener));
    }
    while (server->clients)
        usbip_client_close(server->clients->data);
    g_free(server->attach_host);
    g_free(server->attach_port);
    g_free(server->listen);
}

static void usbip_start(UserCreatable *uc, Error **errp) {
    USBIPServer *server = USB_SLAVE_USBIP(uc);
    if (!server->listen) {
        error_setg(errp, "USB/IP requires a TCP listen address");
        return;
    }
    g_autoptr(SocketAddress) address = socket_parse(server->listen, errp);
    if (!address)
        return;
    if (address->type != SOCKET_ADDRESS_TYPE_INET) {
        error_setg(errp, "Expected a TCP listen address for USB/IP");
        return;
    }
    if (!*address->u.inet.host) {
        g_free(address->u.inet.host);
        address->u.inet.host = g_strdup("127.0.0.1");
    }
    g_autoptr(QIONetListener) listener = qio_net_listener_new();
    if (!strcmp(address->u.inet.port, "0")) {
        g_autoptr(QIOChannelSocket) socket = qio_channel_socket_new();
        if (qio_channel_socket_listen_sync(socket, address, 8, errp) < 0)
            return;
        qapi_free_SocketAddress(address);
        address = qio_channel_socket_get_local_address(socket, errp);
        if (!address)
            return;
        qio_net_listener_add(listener, socket);

        const char *host = address->u.inet.host;
        g_free(server->listen);
        server->listen = g_strdup_printf(strchr(host, ':') ? "[%s]:%s" : "%s:%s", host, address->u.inet.port);
        info_report("USB/IP listening on %s", server->listen);
    } else if (qio_net_listener_open_sync(listener, address, 8, errp) < 0) {
        return;
    }
    server->listener = g_steal_pointer(&listener);
    if (server->auto_attach) {
        const char *name = address->u.inet.host;
        if (!strcmp(name, "0.0.0.0")) {
            name = "127.0.0.1";
        } else if (!strcmp(name, "::")) {
            name = "::1";
        }
        server->attach_host = g_strdup(name);
        server->attach_port = g_strdup(address->u.inet.port);
    }
    qio_net_listener_set_client_func(server->listener, usbip_accept, server, NULL);
}

static char *usbip_get_listen(Object *obj, Error **_errp) {
    return g_strdup(USB_SLAVE_USBIP(obj)->listen);
}

static void usbip_set_listen(Object *obj, const char *listen, Error **errp) {
    USBIPServer *server = USB_SLAVE_USBIP(obj);
    if (server->listener) {
        error_setg(errp, "USB/IP server is already listening");
        return;
    }
    g_free(server->listen);
    server->listen = g_strdup(listen);
}

static void usbip_set_auto_attach(Object *obj, bool enabled, Error **errp) {
    USBIPServer *server = USB_SLAVE_USBIP(obj);
    if (server->listener) {
        error_setg(errp, "USB/IP server is already listening");
        return;
    }
    server->auto_attach = enabled;
}

static void usbip_class_init(ObjectClass *klass, const void *_data) {
    USBSlaveHostClass *hc = USB_SLAVE_HOST_CLASS(klass);
    UserCreatableClass *ucc = USER_CREATABLE_CLASS(klass);
    hc->connected = usbip_connected;
    hc->disconnected = usbip_disconnected;
    ucc->complete = usbip_start;
    object_class_property_add_str(klass, "listen", usbip_get_listen, usbip_set_listen);
    object_class_property_add_bool(klass, "auto-attach", NULL, usbip_set_auto_attach);
}

static const TypeInfo usbip_info = {
    .name = TYPE_USB_SLAVE_USBIP,
    .parent = TYPE_USB_SLAVE_HOST,
    .instance_size = sizeof(USBIPServer),
    .class_init = usbip_class_init,
    .instance_finalize = usbip_finalize,
};

static void usbip_register_types(void) {
    type_register_static(&usbip_info);
}

type_init(usbip_register_types)
