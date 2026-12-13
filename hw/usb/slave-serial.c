/* SPDX-License-Identifier: GPL-2.0-or-later */
#include "qemu/osdep.h"
#include "qemu/bswap.h"
#include "qemu/error-report.h"
#include "qemu/timer.h"
#include "qapi/error.h"
#include "chardev/char-fe.h"
#include "chardev/char-serial.h"
#include "qom/object_interfaces.h"
#include "hw/usb/slave-serial.h"
#include "desc.h"

#define USB_SERIAL_PACKET_SIZE 64
#define USB_SERIAL_DTR 1
#define USB_SERIAL_RTS 2

typedef struct USBSerialLineCoding USBSerialLineCoding;
typedef struct USBSerialRead USBSerialRead;

typedef enum USBSerialRequest {
    USB_SERIAL_SET_LINE_CODING = 0x20,
    USB_SERIAL_SET_CONTROL_LINE_STATE = 0x22,
    USB_SERIAL_SEND_BREAK = 0x23,
} USBSerialRequest;

struct USBSerialLineCoding {
    uint32_t rate;
    uint8_t stop_bits;
    uint8_t parity;
    uint8_t data_bits;
} QEMU_PACKED;

_Static_assert(sizeof(USBSerialLineCoding) == 7, "CDC line coding");

struct USBSerialRead {
    USBSerialPort *port;
    USBSlaveTransfer transfer;
    uint8_t data[USB_SERIAL_PACKET_SIZE];
    size_t written;
};

struct USBSerialPort {
    Object parent_obj;
    USBSlaveHost *host;
    char *path;
    CharFrontend chr;
    USBSerialInterface interface;
    const USBSerialProtocol *protocol;
    bool writing;
    USBSlaveSetup setup[20];
    size_t count;
    size_t next;
    USBSlaveTransfer control;
    bool control_pending;
    USBSerialLineCoding line;
    USBSlaveTransfer interrupt;
    uint8_t notification[USB_SERIAL_PACKET_SIZE];
    uint8_t report[USB_SERIAL_PACKET_SIZE];
    size_t report_size;
    USBSerialRead reads[2];
    GQueue completed;
    GQueue stalled;
    USBSlaveTransfer clear_halt;
    guint watch;
    USBSlaveTransfer out;
    uint8_t buffer[4096];
    size_t buffered;
    QEMUTimer *flush;
};

static GSList *serial_drivers;

static void usb_serial_control_complete(USBSlaveTransfer *transfer, int status);
static void usb_serial_halt_cleared(USBSlaveTransfer *transfer, int status);
static gboolean usb_serial_write_ready(void *channel, GIOCondition condition, void *opaque);
static void usb_serial_send(void *opaque);

void usb_serial_add_endpoint(USBSerialInterface *endpoints, const USBDescriptor *desc) {
    uint8_t ep = desc->u.endpoint.bEndpointAddress;
    uint8_t type = desc->u.endpoint.bmAttributes & 3;
    uint8_t size = desc->u.endpoint.wMaxPacketSize_lo;
    if (type == USB_ENDPOINT_XFER_INT && (ep & USB_DIR_IN)) {
        endpoints->notify = ep;
        endpoints->notify_size = size;
    } else if (type == USB_ENDPOINT_XFER_BULK && (ep & USB_DIR_IN)) {
        endpoints->input = ep;
        endpoints->input_size = size;
    } else if (type == USB_ENDPOINT_XFER_BULK) {
        endpoints->output = ep;
        endpoints->output_size = size;
    }
}

static void usb_serial_stop(USBSerialPort *port) {
    qemu_chr_fe_set_open(&port->chr, false);
    usb_slave_cancel(port->host, &port->clear_halt);
    usb_slave_cancel(port->host, &port->control);
    usb_slave_cancel(port->host, &port->interrupt);
    usb_slave_cancel(port->host, &port->out);
    for (size_t i = 0; i < port->protocol->reads; i++)
        usb_slave_cancel(port->host, &port->reads[i].transfer);
    usb_serial_disconnect(port);
}

static void usb_serial_clear_halt(USBSerialPort *port) {
    USBSlaveTransfer *stalled = g_queue_peek_head(&port->stalled);
    port->clear_halt = (USBSlaveTransfer) {
        .setup = {
            .type = USB_RECIP_ENDPOINT,
            .request = USB_REQ_CLEAR_FEATURE,
            .index = cpu_to_le16(stalled->endpoint),
        },
        .complete = usb_serial_halt_cleared,
        .deadline_ns = usb_slave_host_time_ns(port->host) + USB_CONTROL_TIMEOUT_NS,
    };
    if (!usb_slave_submit(port->host, &port->clear_halt))
        usb_serial_halt_cleared(&port->clear_halt, USB_RET_IOERROR);
}

static void usb_serial_halt_cleared(USBSlaveTransfer *transfer, int status) {
    USBSerialPort *port = container_of(transfer, USBSerialPort, clear_halt);
    if (status == USB_RET_NODEV || status == USB_RET_REMOVE_FROM_QUEUE)
        return;

    uint8_t endpoint = le16_to_cpu(transfer->setup.index);
    for (GList *entry = port->stalled.head, *next; entry; entry = next) {
        next = entry->next;
        USBSlaveTransfer *pending = entry->data;
        if (pending->endpoint != endpoint)
            continue;
        g_queue_delete_link(&port->stalled, entry);
        if (status || !usb_slave_submit(port->host, pending)) {
            error_report("USB serial failed to resume endpoint 0x%02x", endpoint);
            usb_serial_stop(port);
            return;
        }
    }
    if (!g_queue_is_empty(&port->stalled))
        usb_serial_clear_halt(port);
}

static void usb_serial_transfer_error(USBSerialPort *port, USBSlaveTransfer *transfer, int status) {
    if (status == USB_RET_NODEV || !port->chr.fe_is_open)
        return;
    if (status != USB_RET_STALL) {
        error_report("USB serial endpoint 0x%02x failed (%d)", transfer->endpoint, status);
        usb_serial_stop(port);
        return;
    }
    g_queue_push_tail(&port->stalled, transfer);
    if (port->stalled.length == 1)
        usb_serial_clear_halt(port);
}

static void usb_serial_drain(USBSerialPort *port) {
    while (!g_queue_is_empty(&port->completed)) {
        USBSerialRead *read = g_queue_peek_head(&port->completed);
        if (read->written < read->transfer.actual) {
            int n = qemu_chr_fe_write(&port->chr, read->data + read->written, read->transfer.actual - read->written);
            if (n > 0)
                read->written += n;
            if (read->written < read->transfer.actual) {
                port->watch = qemu_chr_fe_add_watch(&port->chr, G_IO_OUT | G_IO_HUP, usb_serial_write_ready, port);
                if (!port->watch) {
                    error_report("USB serial chardev cannot resume a partial write");
                    usb_serial_stop(port);
                }
                return;
            }
        }
        g_queue_pop_head(&port->completed);
        usb_slave_submit(port->host, &read->transfer);
    }
}

static gboolean usb_serial_write_ready(void *_channel, GIOCondition condition, void *opaque) {
    USBSerialPort *port = opaque;
    port->watch = 0;
    if (!(condition & G_IO_HUP))
        usb_serial_drain(port);
    return G_SOURCE_REMOVE;
}

static void usb_serial_read_complete(USBSlaveTransfer *transfer, int status) {
    USBSerialRead *read = container_of(transfer, USBSerialRead, transfer);
    if (status) {
        usb_serial_transfer_error(read->port, transfer, status);
        return;
    }
    read->written = 0;
    g_queue_push_tail(&read->port->completed, read);
    if (!read->port->watch)
        usb_serial_drain(read->port);
}

void usb_serial_set_status(USBSerialPort *port, uint16_t state) {
    int lines = 0;
    if (state & USB_SERIAL_DCD)
        lines |= CHR_TIOCM_CAR;
    if (state & USB_SERIAL_DSR)
        lines |= CHR_TIOCM_DSR;
    if (state & USB_SERIAL_RI)
        lines |= CHR_TIOCM_RI;
    if (state & USB_SERIAL_CTS)
        lines |= CHR_TIOCM_CTS;
    qemu_chr_fe_ioctl(&port->chr, CHR_IOCTL_SERIAL_SET_TIOCM, &lines);
}

static void usb_serial_notify(USBSlaveTransfer *transfer, int status) {
    USBSerialPort *port = container_of(transfer, USBSerialPort, interrupt);
    if (status) {
        port->report_size = 0;
        usb_serial_transfer_error(port, transfer, status);
        return;
    }

    if (!transfer->actual || transfer->actual > sizeof(port->report) - port->report_size) {
        port->report_size = 0;
    } else {
        memcpy(port->report + port->report_size, transfer->data, transfer->actual);
        port->report_size += transfer->actual;
        if (port->protocol->handle_report(port, port->report, port->report_size))
            port->report_size = 0;
    }
    usb_slave_submit(port->host, transfer);
}

static int usb_serial_capacity(void *opaque) {
    USBSerialPort *port = opaque;
    return sizeof(port->buffer) - port->buffered;
}

static void usb_serial_queue_output(USBSerialPort *port) {
    if (port->writing || !port->buffered)
        return;

    if (port->buffered >= port->interface.output_size) {
        usb_serial_send(port);
    } else {
        timer_mod_ns(port->flush, usb_slave_host_time_ns(port->host) + 1000000);
    }
}

static void usb_serial_sent(USBSlaveTransfer *transfer, int status) {
    USBSerialPort *port = container_of(transfer, USBSerialPort, out);
    port->buffered -= transfer->actual;
    memmove(port->buffer, port->buffer + transfer->actual, port->buffered);
    if (status) {
        transfer->length -= transfer->actual;
        usb_serial_transfer_error(port, transfer, status);
        return;
    }
    port->writing = false;
    usb_serial_queue_output(port);
    qemu_chr_fe_accept_input(&port->chr);
}

static void usb_serial_send(void *opaque) {
    USBSerialPort *port = opaque;
    timer_del(port->flush);
    size_t packet = port->interface.output_size;
    size_t size = port->buffered;
    if (size >= packet)
        size -= size % packet;
    port->out = (USBSlaveTransfer) {
        .endpoint = port->interface.output,
        .data = port->buffer,
        .length = size,
        .complete = usb_serial_sent,
    };
    port->writing = usb_slave_submit(port->host, &port->out);
}

static void usb_serial_receive(void *opaque, const uint8_t *data, int size) {
    USBSerialPort *port = opaque;
    if (!port->chr.fe_is_open)
        return;
    memcpy(port->buffer + port->buffered, data, size);
    port->buffered += size;
    usb_serial_queue_output(port);
}

static void usb_serial_start(USBSerialPort *port) {
    qemu_chr_fe_set_open(&port->chr, true);
    if (port->interface.notify) {
        port->interrupt = (USBSlaveTransfer) {
            .endpoint = port->interface.notify,
            .length = port->interface.notify_size,
            .data = port->notification,
            .complete = usb_serial_notify,
        };
        usb_slave_submit(port->host, &port->interrupt);
    }
    for (size_t i = 0; i < port->protocol->reads; i++) {
        USBSerialRead *read = &port->reads[i];
        read->port = port;
        read->transfer = (USBSlaveTransfer) {
            .endpoint = port->interface.input,
            .length = port->interface.input_size,
            .data = read->data,
            .complete = usb_serial_read_complete,
        };
        usb_slave_submit(port->host, &read->transfer);
    }
    qemu_chr_fe_accept_input(&port->chr);
}

static void usb_serial_control_start(USBSerialPort *port) {
    USBSlaveSetup setup = port->setup[port->next++];
    if (setup.request == USB_SERIAL_SET_LINE_CODING)
        port->line = (USBSerialLineCoding) { .rate = cpu_to_le32(115200), .data_bits = 8 };
    port->control = (USBSlaveTransfer) {
        .setup = setup,
        .length = le16_to_cpu(setup.length),
        .data = (uint8_t *) &port->line,
        .complete = usb_serial_control_complete,
        .deadline_ns = usb_slave_host_time_ns(port->host) + USB_CONTROL_TIMEOUT_NS,
    };
    port->control_pending = usb_slave_submit(port->host, &port->control);
}

static void usb_serial_control_complete(USBSlaveTransfer *transfer, int status) {
    USBSerialPort *port = container_of(transfer, USBSerialPort, control);
    port->control_pending = false;
    if (status == USB_RET_NODEV || status == USB_RET_REMOVE_FROM_QUEUE)
        return;
    if (status && !(port->protocol->allow_stall && status == USB_RET_STALL && port->count > 1)) {
        error_report("USB serial control request 0x%02x failed (%d)", transfer->setup.request, status);
        return;
    }
    if (port->next < port->count) {
        usb_serial_control_start(port);
    } else if (!port->chr.fe_is_open) {
        usb_serial_start(port);
    }
}

void usb_serial_add_control(
    USBSerialPort *port,
    uint8_t type,
    uint8_t request,
    uint16_t value,
    uint16_t index,
    uint16_t length
) {
    assert(port->count < ARRAY_SIZE(port->setup));
    assert(length <= sizeof(port->line));
    port->setup[port->count++] = (USBSlaveSetup) {
        .type = type,
        .request = request,
        .value = cpu_to_le16(value),
        .index = cpu_to_le16(index),
        .length = cpu_to_le16(length),
    };
}

static void usb_serial_event(void *opaque, QEMUChrEvent event) {
    USBSerialPort *port = opaque;
    if (!port->chr.fe_is_open)
        return;
    if (event == CHR_EVENT_OPENED && !port->watch)
        usb_serial_drain(port);
    if (event != CHR_EVENT_BREAK || port->control_pending)
        return;
    port->count = 0;
    port->next = 0;
    usb_serial_add_control(port, USB_TYPE_CLASS | USB_RECIP_INTERFACE, USB_SERIAL_SEND_BREAK,
        250, port->interface.control, 0);
    usb_serial_control_start(port);
}

void usb_serial_connect(USBSerialPort *port, const USBSerialProtocol *protocol, const USBSerialInterface *interface) {
    const USBDescriptor *device = (const USBDescriptor *) port->host->descriptors.device;
    port->protocol = protocol;
    port->interface = *interface;
    uint8_t type = USB_TYPE_CLASS | USB_RECIP_INTERFACE;
    usb_serial_add_control(port, type, USB_SERIAL_SET_LINE_CODING, 0, port->interface.control, sizeof(port->line));
    usb_serial_add_control(port, type, USB_SERIAL_SET_CONTROL_LINE_STATE,
        USB_SERIAL_DTR | USB_SERIAL_RTS, port->interface.control, 0);
    usb_serial_control_start(port);
    info_report("USB serial %04x:%04x interface %u (%s)", lduw_le_p(&device->u.device.idVendor_lo),
        lduw_le_p(&device->u.device.idProduct_lo), interface->control, protocol->name);
}

void usb_serial_disconnect(void *opaque) {
    USBSerialPort *port = opaque;
    qemu_chr_fe_set_open(&port->chr, false);
    port->writing = false;
    port->buffered = 0;
    port->report_size = 0;
    port->count = 0;
    port->next = 0;
    port->protocol = NULL;
    port->interface = (USBSerialInterface) { 0 };
    if (port->watch) {
        g_source_remove(port->watch);
        port->watch = 0;
    }
    timer_del(port->flush);
    g_queue_clear(&port->completed);
    g_queue_clear(&port->stalled);
    qemu_chr_fe_accept_input(&port->chr);
}

static void usb_serial_set_host(Object *obj, const char *path, Error **errp) {
    USBSerialPort *port = USB_VIRTUAL_SERIAL(obj);
    if (port->host) {
        error_setg(errp, "USB serial host is already set");
        return;
    }
    Object *host = object_resolve_and_typecheck(path, "host", TYPE_USB_SLAVE_VIRTUAL, errp);
    if (host)
        port->host = USB_SLAVE_HOST(object_ref(host));
}

static void usb_serial_set_path(Object *obj, const char *path, Error **errp) {
    USBSerialPort *port = USB_VIRTUAL_SERIAL(obj);
    if (port->path) {
        error_setg(errp, "USB serial path is already set");
        return;
    }
    port->path = g_strdup(path);
}

void usb_serial_register_driver(const USBVirtualDriver *driver, bool fallback) {
    if (fallback) {
        serial_drivers = g_slist_append(serial_drivers, (void *) driver);
    } else {
        serial_drivers = g_slist_prepend(serial_drivers, (void *) driver);
    }
}

static void usb_serial_init_port(UserCreatable *uc, Error **errp) {
    USBSerialPort *port = USB_VIRTUAL_SERIAL(uc);
    if (!port->host || !port->path) {
        error_setg(errp, "USB serial requires a virtual host and a chardev path");
        return;
    }
    const char *id = object_get_canonical_path_component(OBJECT(port));
    Chardev *chr = qemu_chr_new(id, port->path, NULL);
    if (!chr) {
        error_setg(errp, "Failed to open USB serial chardev '%s'", port->path);
        return;
    }
    if (!qemu_chr_fe_init(&port->chr, chr, errp)) {
        object_unparent(OBJECT(chr));
        return;
    }
    port->flush = timer_new_ns(QEMU_CLOCK_VIRTUAL, usb_serial_send, port);
    qemu_chr_fe_set_handlers(&port->chr, usb_serial_capacity, usb_serial_receive, usb_serial_event, NULL, port, NULL, false);

    USBVirtualHost *host = USB_SLAVE_VIRTUAL(port->host);
    for (GSList *entry = serial_drivers; entry; entry = entry->next)
        usb_virtual_register_driver(host, entry->data, port);
}

static void usb_serial_finalize(Object *obj) {
    USBSerialPort *port = USB_VIRTUAL_SERIAL(obj);
    if (port->flush) {
        usb_virtual_unregister_drivers(USB_SLAVE_VIRTUAL(port->host), port);
        qemu_chr_fe_deinit(&port->chr, true);
        timer_free(port->flush);
    }
    object_unref(port->host);
    g_free(port->path);
}

static void usb_serial_class_init(ObjectClass *klass, const void *_data) {
    UserCreatableClass *ucc = USER_CREATABLE_CLASS(klass);
    ucc->complete = usb_serial_init_port;
    object_class_property_add_str(klass, "host", NULL, usb_serial_set_host);
    object_class_property_add_str(klass, "path", NULL, usb_serial_set_path);
}

static const TypeInfo usb_serial_info = {
    .name = TYPE_USB_VIRTUAL_SERIAL,
    .parent = TYPE_OBJECT,
    .instance_size = sizeof(USBSerialPort),
    .class_init = usb_serial_class_init,
    .instance_finalize = usb_serial_finalize,
    .interfaces = (const InterfaceInfo[]) {
        { TYPE_USER_CREATABLE },
        { NULL },
    },
};

static void usb_serial_register_types(void) {
    type_register_static(&usb_serial_info);
}

type_init(usb_serial_register_types)
