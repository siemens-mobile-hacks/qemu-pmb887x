/* SPDX-License-Identifier: GPL-2.0-or-later */
#include "qemu/osdep.h"
#include "qemu/bswap.h"
#include "qapi/error.h"
#include "qom/object_interfaces.h"
#include "qemu/host-utils.h"
#include "qemu/timer.h"
#include "hw/usb/slave-host.h"
#include "desc.h"

#define USB_FRAME_NS 1000000
#define USB_FS_RATE_MBPS 12
#define USB_TRANSACTION_OVERHEAD_BITS 96
#define USB_NAK_RETRY_NS 50000
#define USB_DEBOUNCE_NS 100000000
#define USB_RESET_NS 10000000
#define USB_ADDRESS_RECOVERY_NS 2000000
#define USB_CONTROL_RECOVERY_NS 100000
#define USB_FS_MAX_PACKET 64

_Static_assert(sizeof(USBSlaveSetup) == 8, "USB setup packet size");

static void usb_host_schedule(USBSlaveHost *host);
static void usb_host_enumerate(USBSlaveHost *host, USBEnumeration state);

static USBSlavePipe *usb_host_pipe(USBSlaveHost *host, uint8_t endpoint) {
    unsigned number = endpoint & 0x7f;
    if (number > USB_MAX_ENDPOINTS)
        return NULL;
    if (number && (endpoint & USB_DIR_IN))
        number += USB_MAX_ENDPOINTS + 1;
    return &host->pipes[number];
}

static void usb_host_complete(USBSlaveHost *host, USBSlavePipe *pipe, int status) {
    USBSlaveTransfer *transfer = g_queue_pop_head(&pipe->queue);
    if (host->active == pipe)
        host->active = NULL;
    transfer->complete(transfer, status);
}

static void usb_host_stop(USBSlaveHost *host) {
    timer_del(host->timer);
    bool connected = host->state == USB_ENUM_READY;
    host->state = USB_ENUM_RESET;
    host->active = NULL;
    for (size_t i = 0; i < USB_PIPE_COUNT; i++) {
        USBSlavePipe *pipe = &host->pipes[i];
        while (!g_queue_is_empty(&pipe->queue))
            usb_host_complete(host, pipe, USB_RET_NODEV);
        *pipe = (USBSlavePipe) { 0 };
    }
    if (connected || !host->attached)
        USB_SLAVE_HOST_GET_CLASS(host)->disconnected(host);
    g_free(host->descriptors.config);
    host->descriptors = (USBSlaveDescriptors) { 0 };
}

int64_t usb_slave_host_time_ns(USBSlaveHost *host) {
    return host->dispatching ? host->event_ns : qemu_clock_get_ns(QEMU_CLOCK_VIRTUAL);
}

static void usb_host_start_reset(USBSlaveHost *host, int64_t delay_ns) {
    host->address = 0;
    host->frame = 0;
    host->next_pipe = 0;
    host->pipes[0].max_packet = 8;
    host->state = USB_ENUM_ATTACH;
    host->next_frame_ns = usb_slave_host_time_ns(host) + delay_ns;
    host->event_ns = host->next_frame_ns;
    timer_mod_ns(host->timer, host->event_ns);
}

void usb_slave_host_reset(USBSlaveHost *host) {
    if (!host->attached)
        return;
    usb_host_stop(host);
    usb_host_start_reset(host, 0);
}

void usb_slave_set_attached(USBSlaveHost *host, bool attached) {
    if (host->attached == attached)
        return;
    host->attached = attached;
    if (attached) {
        usb_host_start_reset(host, USB_DEBOUNCE_NS);
    } else {
        usb_host_stop(host);
    }
}

static void usb_host_enqueue(USBSlavePipe *pipe, USBSlaveTransfer *transfer) {
    transfer->actual = 0;
    transfer->started = false;
    transfer->stage = transfer->endpoint ? USB_SLAVE_DATA : USB_SLAVE_SETUP;
    g_queue_push_tail(&pipe->queue, transfer);
}

bool usb_slave_submit(USBSlaveHost *host, USBSlaveTransfer *transfer) {
    if (host->state != USB_ENUM_READY)
        return false;
    USBSlavePipe *pipe = usb_host_pipe(host, transfer->endpoint);
    if (!pipe || !pipe->max_packet || transfer->endpoint == USB_DIR_IN)
        return false;
    if (!transfer->endpoint && le16_to_cpu(transfer->setup.length) != transfer->length)
        return false;
    usb_host_enqueue(pipe, transfer);
    usb_host_schedule(host);
    return true;
}

void usb_slave_cancel(USBSlaveHost *host, USBSlaveTransfer *transfer) {
    USBSlavePipe *pipe = usb_host_pipe(host, transfer->endpoint);
    if (!pipe)
        return;
    if (host->active == pipe && g_queue_peek_head(&pipe->queue) == transfer)
        host->active = NULL;
    if (!g_queue_remove(&pipe->queue, transfer))
        return;
    if (transfer->started && host->ops->cancel)
        host->ops->cancel(host->device, transfer->endpoint);
    transfer->complete(transfer, USB_RET_REMOVE_FROM_QUEUE);
    if (host->state == USB_ENUM_READY)
        usb_host_schedule(host);
}

static bool usb_host_open_pipe(USBSlaveHost *host, uint8_t interface, const USBDescriptor *desc) {
    if (desc->bLength < 7)
        return false;
    USBSlavePipe *pipe = usb_host_pipe(host, desc->u.endpoint.bEndpointAddress);
    if (!pipe || pipe == host->pipes || pipe->max_packet)
        return false;
    uint8_t type = desc->u.endpoint.bmAttributes & 3;
    if (type != USB_ENDPOINT_XFER_BULK && type != USB_ENDPOINT_XFER_INT)
        return true;
    uint16_t packet = lduw_le_p(&desc->u.endpoint.wMaxPacketSize_lo);
    if (!packet || packet > USB_FS_MAX_PACKET)
        return false;
    pipe->max_packet = packet;
    pipe->interface = interface;
    if (type == USB_ENDPOINT_XFER_INT)
        pipe->interval_ns = MAX(1, desc->u.endpoint.bInterval) * USB_FRAME_NS;
    return true;
}

static void usb_host_close_pipe(USBSlaveHost *host, USBSlavePipe *pipe) {
    pipe->max_packet = 0;
    USBSlaveTransfer *transfer;
    while ((transfer = g_queue_peek_head(&pipe->queue))) {
        if (transfer->started && host->ops->cancel)
            host->ops->cancel(host->device, transfer->endpoint);
        usb_host_complete(host, pipe, USB_RET_IOERROR);
    }
    *pipe = (USBSlavePipe) { 0 };
}

static void usb_host_set_interface(USBSlaveHost *host, uint16_t interface, uint16_t setting) {
    for (size_t i = 1; i < USB_PIPE_COUNT; i++) {
        USBSlavePipe *pipe = &host->pipes[i];
        if (pipe->max_packet && pipe->interface == interface)
            usb_host_close_pipe(host, pipe);
    }

    const uint8_t *data = host->descriptors.config;
    const uint8_t *end = data + host->descriptors.config_size;
    bool selected = false;
    for (; data < end; data += data[0]) {
        const USBDescriptor *desc = (const USBDescriptor *) data;
        if (desc->bDescriptorType == USB_DT_INTERFACE) {
            selected = desc->u.interface.bInterfaceNumber == interface &&
                desc->u.interface.bAlternateSetting == setting;
        } else if (desc->bDescriptorType == USB_DT_ENDPOINT && selected) {
            usb_host_open_pipe(host, interface, desc);
        }
    }
}

static bool usb_host_parse_config(USBSlaveHost *host) {
    const uint8_t *data = host->descriptors.config;
    size_t remaining = host->descriptors.config_size;
    if (memcmp(data, host->config_header, sizeof(host->config_header)))
        return false;
    bool selected = false;
    uint8_t interface = 0;
    while (remaining) {
        const USBDescriptor *desc = (const USBDescriptor *) data;
        if (remaining < 2 || desc->bLength < 2 || desc->bLength > remaining)
            return false;
        if (desc->bDescriptorType == USB_DT_INTERFACE) {
            if (desc->bLength < 9)
                return false;
            interface = desc->u.interface.bInterfaceNumber;
            selected = desc->u.interface.bAlternateSetting == 0;
        } else if (desc->bDescriptorType == USB_DT_ENDPOINT && selected) {
            if (!usb_host_open_pipe(host, interface, desc))
                return false;
        }
        remaining -= desc->bLength;
        data += desc->bLength;
    }
    return true;
}

static void usb_host_descriptor_complete(USBSlaveTransfer *transfer, int status) {
    USBSlaveHost *host = container_of(transfer, USBSlaveHost, control);
    if (host->state == USB_ENUM_RESET)
        return;
    USBEnumeration state = host->state;
    host->state = USB_ENUM_FAILED;
    if (status || transfer->actual != transfer->length)
        return;

    switch (state) {
        case USB_ENUM_PREFIX: {
            const USBDescriptor *device = (const USBDescriptor *) host->descriptors.device;
            if (device->bLength != sizeof(host->descriptors.device) || device->bDescriptorType != USB_DT_DEVICE)
                return;
            uint8_t packet = device->u.device.bMaxPacketSize0;
            if (packet < 8 || packet > USB_FS_MAX_PACKET || !is_power_of_2(packet))
                return;
            host->pipes[0].max_packet = packet;
            usb_host_enumerate(host, USB_ENUM_ADDRESS);
            break;
        }
        case USB_ENUM_ADDRESS:
            host->address = 1;
            host->pipes[0].ready_ns = usb_slave_host_time_ns(host) + USB_ADDRESS_RECOVERY_NS;
            usb_host_enumerate(host, USB_ENUM_DEVICE);
            break;
        case USB_ENUM_DEVICE:
            usb_host_enumerate(host, USB_ENUM_CONFIG_HEADER);
            break;
        case USB_ENUM_CONFIG_HEADER: {
            const USBDescriptor *config = (const USBDescriptor *) host->config_header;
            uint16_t size = lduw_le_p(&config->u.config.wTotalLength_lo);
            if (config->bLength != sizeof(host->config_header) ||
                config->bDescriptorType != USB_DT_CONFIG || size < sizeof(host->config_header)) {
                return;
            }
            host->descriptors.config_size = size;
            host->descriptors.config = g_malloc(size);
            usb_host_enumerate(host, USB_ENUM_CONFIG);
            break;
        }
        case USB_ENUM_CONFIG:
            if (!usb_host_parse_config(host))
                return;
            host->state = USB_ENUM_READY;
            USB_SLAVE_HOST_GET_CLASS(host)->connected(host, &host->descriptors);
            break;
        default:
            g_assert_not_reached();
    }
}

static void usb_host_enumerate(USBSlaveHost *host, USBEnumeration state) {
    USBSlaveTransfer *transfer = &host->control;
    *transfer = (USBSlaveTransfer) {
        .setup = {
            .type = USB_DIR_IN,
            .request = USB_REQ_GET_DESCRIPTOR,
            .value = cpu_to_le16(USB_DT_DEVICE << 8),
        },
        .complete = usb_host_descriptor_complete,
        .deadline_ns = usb_slave_host_time_ns(host) + USB_CONTROL_TIMEOUT_NS,
    };
    switch (state) {
        case USB_ENUM_PREFIX:
        case USB_ENUM_DEVICE:
            transfer->data = host->descriptors.device;
            transfer->length = state == USB_ENUM_PREFIX ? 8 : sizeof(host->descriptors.device);
            break;
        case USB_ENUM_ADDRESS:
            transfer->setup = (USBSlaveSetup) {
                .request = USB_REQ_SET_ADDRESS,
                .value = cpu_to_le16(1),
            };
            break;
        case USB_ENUM_CONFIG_HEADER:
            transfer->data = host->config_header;
            transfer->length = sizeof(host->config_header);
            transfer->setup.value = cpu_to_le16(USB_DT_CONFIG << 8);
            break;
        case USB_ENUM_CONFIG:
            transfer->data = host->descriptors.config;
            transfer->length = host->descriptors.config_size;
            transfer->setup.value = cpu_to_le16(USB_DT_CONFIG << 8);
            break;
        default:
            g_assert_not_reached();
    }
    transfer->setup.length = cpu_to_le16(transfer->length);
    host->state = state;
    usb_host_enqueue(&host->pipes[0], transfer);
}

static size_t usb_host_packet_size(USBSlavePipe *pipe, USBSlaveTransfer *transfer) {
    switch (transfer->stage) {
        case USB_SLAVE_SETUP:
            return sizeof(transfer->setup);
        case USB_SLAVE_STATUS:
            return 0;
        case USB_SLAVE_DATA:
            return MIN(pipe->max_packet, transfer->length - transfer->actual);
    }
    g_assert_not_reached();
}

static int64_t usb_host_next_event(USBSlaveHost *host, int64_t now_ns) {
    int64_t next_ns = host->next_frame_ns;
    for (size_t i = 0; i < USB_PIPE_COUNT; i++) {
        unsigned index = (host->next_pipe + i) % USB_PIPE_COUNT;
        USBSlavePipe *pipe = &host->pipes[index];
        USBSlaveTransfer *transfer = g_queue_peek_head(&pipe->queue);
        if (!transfer)
            continue;
        if (pipe->ready_ns > now_ns) {
            next_ns = MIN(next_ns, pipe->ready_ns);
            continue;
        }
        size_t bytes = usb_host_packet_size(pipe, transfer);
        int64_t transaction_bits = USB_TRANSACTION_OVERHEAD_BITS + 8 * bytes;
        int64_t completion_ns = now_ns + DIV_ROUND_UP(transaction_bits * 1000, USB_FS_RATE_MBPS);
        if (completion_ns >= host->next_frame_ns)
            continue;
        host->next_pipe = (index + 1) % USB_PIPE_COUNT;
        host->active = pipe;
        return completion_ns;
    }
    return next_ns;
}

static void usb_host_schedule(USBSlaveHost *host) {
    if (host->active || host->dispatching || !host->attached)
        return;
    host->event_ns = usb_host_next_event(host, qemu_clock_get_ns(QEMU_CLOCK_VIRTUAL));
    timer_mod_ns(host->timer, host->event_ns);
}

static void usb_host_control_complete(USBSlaveHost *host, USBSlaveSetup *setup) {
    if (setup->type == USB_RECIP_ENDPOINT && setup->request == USB_REQ_CLEAR_FEATURE && !setup->value) {
        uint16_t endpoint = le16_to_cpu(setup->index);
        if (endpoint > UINT8_MAX)
            return;
        USBSlavePipe *pipe = usb_host_pipe(host, endpoint);
        if (pipe)
            pipe->data1 = false;
    } else if (setup->type == USB_RECIP_DEVICE && setup->request == USB_REQ_SET_CONFIGURATION) {
        for (size_t i = 1; i < USB_PIPE_COUNT; i++)
            usb_host_close_pipe(host, &host->pipes[i]);
        if (setup->value)
            usb_host_parse_config(host);
    } else if (setup->type == USB_RECIP_INTERFACE && setup->request == USB_REQ_SET_INTERFACE) {
        usb_host_set_interface(host, le16_to_cpu(setup->index), le16_to_cpu(setup->value));
    }
}

static void usb_host_transaction(USBSlaveHost *host, int64_t now_ns) {
    USBSlavePipe *pipe = host->active;
    USBSlaveTransfer *transfer = g_queue_peek_head(&pipe->queue);
    host->active = NULL;
    if (transfer->deadline_ns && now_ns >= transfer->deadline_ns) {
        usb_host_complete(host, pipe, USB_RET_IOERROR);
        return;
    }

    bool input = (transfer->endpoint ? transfer->endpoint : transfer->setup.type) & USB_DIR_IN;
    uint8_t input_data[USB_FS_MAX_PACKET];
    USBSlavePacket packet = {
        .address = host->address,
        .transfer_start = !transfer->started,
        .endpoint = transfer->endpoint & 0x7f,
        .length = usb_host_packet_size(pipe, transfer),
    };
    switch (transfer->stage) {
        case USB_SLAVE_SETUP:
            packet.pid = USB_TOKEN_SETUP;
            packet.data = (uint8_t *) &transfer->setup;
            break;
        case USB_SLAVE_DATA:
            packet.pid = input ? USB_TOKEN_IN : USB_TOKEN_OUT;
            packet.data1 = pipe->data1;
            if (packet.length)
                packet.data = input ? input_data : transfer->data + transfer->actual;
            break;
        case USB_SLAVE_STATUS:
            packet.pid = input && transfer->length ? USB_TOKEN_OUT : USB_TOKEN_IN;
            packet.data1 = true;
            break;
    }

    transfer->started = true;
    size_t capacity = packet.length;
    int status = host->ops->packet(host->device, &packet);
    pipe->ready_ns = now_ns + pipe->interval_ns;
    if (status == USB_RET_NAK) {
        pipe->ready_ns = now_ns + MAX(pipe->interval_ns, USB_NAK_RETRY_NS);
        return;
    }
    if (status || packet.length > capacity) {
        usb_host_complete(host, pipe, status ? status : USB_RET_BABBLE);
        return;
    }

    switch (transfer->stage) {
        case USB_SLAVE_SETUP:
            pipe->data1 = true;
            transfer->stage = transfer->length ? USB_SLAVE_DATA : USB_SLAVE_STATUS;
            return;
        case USB_SLAVE_STATUS:
            pipe->ready_ns = now_ns + USB_CONTROL_RECOVERY_NS;
            usb_host_control_complete(host, &transfer->setup);
            break;
        case USB_SLAVE_DATA:
            if (input && packet.data1 != pipe->data1)
                return;
            if (input && packet.length)
                memcpy(transfer->data + transfer->actual, input_data, packet.length);
            pipe->data1 = !pipe->data1;
            transfer->actual += packet.length;
            if (packet.length == pipe->max_packet &&
                (transfer->actual < transfer->length || (!input && transfer->zero_packet))) {
                return;
            }
            if (!transfer->endpoint) {
                transfer->stage = USB_SLAVE_STATUS;
                return;
            }
            break;
    }
    usb_host_complete(host, pipe, USB_RET_SUCCESS);
}

static void usb_host_timer(void *opaque) {
    USBSlaveHost *host = opaque;
    int64_t now_ns = qemu_clock_get_ns(QEMU_CLOCK_VIRTUAL);
    host->dispatching = true;
    do {
        if (host->active) {
            usb_host_transaction(host, host->event_ns);
        } else if (host->event_ns == host->next_frame_ns) {
            if (host->state == USB_ENUM_ATTACH) {
                host->state = USB_ENUM_RESET;
                host->ops->reset(host->device);
                host->next_frame_ns += USB_RESET_NS;
            } else {
                host->ops->sof(host->device, host->frame);
                host->frame = (host->frame + 1) & 0x7ff;
                host->next_frame_ns += USB_FRAME_NS;
                if (host->state == USB_ENUM_RESET)
                    usb_host_enumerate(host, USB_ENUM_PREFIX);
            }
        }
        if (!host->attached)
            break;
        host->event_ns = usb_host_next_event(host, host->event_ns);
    } while (host->event_ns <= now_ns && host->event_ns <= qemu_clock_get_batch_end_ns());
    host->dispatching = false;
    if (host->attached)
        timer_mod_ns(host->timer, host->event_ns);
}

bool usb_slave_bind(USBSlaveHost *host, const USBSlaveOps *ops, void *device, Error **errp) {
    if (host->ops) {
        error_setg(errp, "USB host already has a device");
        return false;
    }
    host->ops = ops;
    host->device = device;
    host->timer = timer_new_ns(QEMU_CLOCK_VIRTUAL, usb_host_timer, host);
    return true;
}

void usb_slave_unbind(USBSlaveHost *host) {
    usb_slave_set_attached(host, false);
    timer_free(host->timer);
    host->timer = NULL;
    host->ops = NULL;
    host->device = NULL;
}

static bool usb_host_prepare_delete(UserCreatable *uc, Error **errp) {
    if (USB_SLAVE_HOST(uc)->ops || qatomic_read(&OBJECT(uc)->ref) > 1) {
        error_setg(errp, "USB host is in use");
        return false;
    }
    return true;
}

static void usb_host_class_init(ObjectClass *klass, const void *_data) {
    UserCreatableClass *ucc = USER_CREATABLE_CLASS(klass);
    ucc->prepare_delete = usb_host_prepare_delete;
}

static const TypeInfo usb_host_info = {
    .name = TYPE_USB_SLAVE_HOST,
    .parent = TYPE_OBJECT,
    .abstract = true,
    .instance_size = sizeof(USBSlaveHost),
    .class_size = sizeof(USBSlaveHostClass),
    .class_init = usb_host_class_init,
    .interfaces = (const InterfaceInfo[]) {
        { TYPE_USER_CREATABLE },
        { NULL },
    },
};

static void usb_host_register_types(void) {
    type_register_static(&usb_host_info);
}

type_init(usb_host_register_types)
