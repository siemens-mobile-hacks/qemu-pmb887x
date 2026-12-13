/* SPDX-License-Identifier: GPL-2.0-or-later */
#include "qemu/osdep.h"
#include "qemu/bswap.h"
#include "qemu/module.h"
#include "hw/usb/slave-serial.h"
#include "desc.h"

#define USB_CDC_SERIAL_STATE 0x20
#define USB_CDC_ACM_SUBCLASS 2
#define USB_CDC_UNION_SUBTYPE 6

typedef struct USBCdcUnion USBCdcUnion;
typedef struct USBSerialCandidate USBSerialCandidate;
typedef struct USBCdcState USBCdcState;

struct USBCdcUnion {
    uint8_t length;
    uint8_t type;
    uint8_t subtype;
    uint8_t control;
    uint8_t data;
};

_Static_assert(sizeof(USBCdcUnion) == 5, "CDC union with one subordinate interface");

struct USBSerialCandidate {
    USBSerialInterface endpoints;
    USBSerialCandidate *paired;
    bool is_control;
    bool is_data;
    bool reserved;
};

struct USBCdcState {
    USBSlaveSetup header;
    uint16_t state;
};

_Static_assert(sizeof(USBCdcState) == 10, "CDC serial state");

static bool usb_cdc_handle_report(USBSerialPort *port, const uint8_t *data, size_t length) {
    USBCdcState report;
    if (length < sizeof(report.header))
        return false;
    if (length > sizeof(report))
        return true;
    memcpy(&report, data, length);
    if (report.header.request != USB_CDC_SERIAL_STATE || le16_to_cpu(report.header.length) != sizeof(report.state))
        return true;
    if (length < sizeof(report))
        return false;
    usb_serial_set_status(port, le16_to_cpu(report.state) & (USB_SERIAL_DCD | USB_SERIAL_DSR | USB_SERIAL_RI));
    return true;
}

static const USBSerialProtocol CDC_ACM = {
    .name = "CDC ACM",
    .reads = 1,
    .handle_report = usb_cdc_handle_report,
};

static bool usb_cdc_has_bulk_pair(const USBSerialCandidate *candidate) {
    return candidate->endpoints.input && candidate->endpoints.output;
}

static bool usb_cdc_probe(void *opaque, const USBSlaveDescriptors *descriptors) {
    USBSerialInterface selected = { 0 };
    USBSerialCandidate interfaces[UINT8_MAX + 1] = { 0 };
    USBSerialCandidate *current = NULL;
    size_t offset = 0;
    while (offset < descriptors->config_size) {
        const USBDescriptor *desc = (const USBDescriptor *) (descriptors->config + offset);
        offset += desc->bLength;
        if (desc->bDescriptorType == USB_DT_INTERFACE) {
            current = NULL;
            if (desc->u.interface.bAlternateSetting)
                continue;
            uint8_t number = desc->u.interface.bInterfaceNumber;
            uint8_t class = desc->u.interface.bInterfaceClass;
            current = &interfaces[number];
            current->endpoints.control = number;
            bool acm = class == USB_CLASS_COMM && desc->u.interface.bInterfaceSubClass == USB_CDC_ACM_SUBCLASS &&
                desc->u.interface.bInterfaceProtocol <= 6;
            current->is_control = acm;
            current->is_data = class == USB_CLASS_CDC_DATA;
            continue;
        }
        if (!current)
            continue;
        if (desc->bDescriptorType == USB_DT_CS_INTERFACE && current->is_control) {
            const USBCdcUnion *link = (const USBCdcUnion *) desc;
            if (desc->bLength >= sizeof(*link) && link->subtype == USB_CDC_UNION_SUBTYPE &&
                link->control == current->endpoints.control) {
                current->paired = &interfaces[link->data];
                current->paired->reserved = true;
            }
        } else if (desc->bDescriptorType == USB_DT_ENDPOINT) {
            usb_serial_add_endpoint(&current->endpoints, desc);
        }
    }

    for (size_t i = 0; i < ARRAY_SIZE(interfaces); i++) {
        USBSerialCandidate *control = &interfaces[i];
        if (!control->is_control)
            continue;
        if (usb_cdc_has_bulk_pair(control)) {
            selected = control->endpoints;
            continue;
        }

        USBSerialCandidate *data = control->paired;
        if (data) {
            if (!data->is_data || !usb_cdc_has_bulk_pair(data))
                continue;
        } else {
            for (size_t j = 1; j < ARRAY_SIZE(interfaces); j++) {
                USBSerialCandidate *candidate = &interfaces[(i + j) % ARRAY_SIZE(interfaces)];
                if (candidate->is_data && !candidate->reserved && usb_cdc_has_bulk_pair(candidate)) {
                    data = candidate;
                    break;
                }
            }
            if (!data)
                continue;
            data->reserved = true;
        }
        selected = data->endpoints;
        selected.control = i;
        selected.notify = control->endpoints.notify;
        selected.notify_size = control->endpoints.notify_size;
    }
    if (!selected.input)
        return false;
    usb_serial_connect(opaque, &CDC_ACM, &selected);
    return true;
}

static void usb_cdc_acm_register(void) {
    static const USBVirtualDriver DRIVER = {
        .probe = usb_cdc_probe,
        .disconnect = usb_serial_disconnect,
    };
    usb_serial_register_driver(&DRIVER, true);
}

type_init(usb_cdc_acm_register)
