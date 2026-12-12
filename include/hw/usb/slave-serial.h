/* SPDX-License-Identifier: GPL-2.0-or-later */
#ifndef HW_USB_SLAVE_SERIAL_H
#define HW_USB_SLAVE_SERIAL_H

#include "hw/usb/slave-virtual.h"

#define TYPE_USB_VIRTUAL_SERIAL "usb-virtual-serial"
OBJECT_DECLARE_SIMPLE_TYPE(USBSerialPort, USB_VIRTUAL_SERIAL)

#define USB_SERIAL_DCD 0x01
#define USB_SERIAL_DSR 0x02
#define USB_SERIAL_RI 0x08
#define USB_SERIAL_CTS 0x80

struct USBDescriptor;
typedef struct USBSerialInterface USBSerialInterface;
typedef struct USBSerialProtocol USBSerialProtocol;

struct USBSerialInterface {
    uint8_t control;
    uint8_t notify;
    uint8_t input;
    uint8_t output;
    uint8_t notify_size;
    uint8_t input_size;
    uint8_t output_size;
};

struct USBSerialProtocol {
    const char *name;
    unsigned reads;
    bool allow_stall;
    bool (*handle_report)(USBSerialPort *port, const uint8_t *data, size_t length);
};

void usb_serial_add_endpoint(USBSerialInterface *interface, const struct USBDescriptor *desc);
void usb_serial_connect(USBSerialPort *port, const USBSerialProtocol *protocol, const USBSerialInterface *interface);
void usb_serial_disconnect(void *opaque);
void usb_serial_set_status(USBSerialPort *port, uint16_t state);
void usb_serial_add_control(
    USBSerialPort *port,
    uint8_t type,
    uint8_t request,
    uint16_t value,
    uint16_t index,
    uint16_t length
);
void usb_serial_register_driver(const USBVirtualDriver *driver, bool fallback);

#endif
