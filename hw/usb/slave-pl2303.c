/* SPDX-License-Identifier: GPL-2.0-or-later */
#include "qemu/osdep.h"
#include "qemu/bswap.h"
#include "qemu/module.h"
#include "hw/usb/slave-serial.h"
#include "desc.h"

typedef enum SiemensProduct {
    SIEMENS_MOBILE_CABLE = 0x0003,
    SIEMENS_X75 = 0x0004,
    SIEMENS_DCA140 = 0x1004,
} SiemensProduct;

static void usb_pl2303_init(USBSerialPort *port, const USBSerialInterface *interface, bool legacy) {
    static const struct pl2303_command {
        uint16_t value;
        uint16_t index;
        bool read;
    } COMMANDS[] = {
        { 0x8484, 0, true },
        { 0x0404, 0, false },
        { 0x8484, 0, true },
        { 0x8383, 0, true },
        { 0x8484, 0, true },
        { 0x0404, 1, false },
        { 0x8484, 0, true },
        { 0x8383, 0, true },
        { 0, 1, false },
        { 1, 0, false },
    };
    for (size_t i = 0; i < ARRAY_SIZE(COMMANDS); i++) {
        const struct pl2303_command *cmd = &COMMANDS[i];
        uint8_t type = USB_TYPE_VENDOR | (cmd->read ? USB_DIR_IN : USB_DIR_OUT);
        usb_serial_add_control(port, type, 1, cmd->value, cmd->index, cmd->read ? 1 : 0);
    }
    usb_serial_add_control(port, USB_TYPE_VENDOR, 1, 2, legacy ? 0x24 : 0x44, 0);
    if (legacy) {
        usb_serial_add_control(port, USB_RECIP_ENDPOINT, USB_REQ_CLEAR_FEATURE, 0, interface->output, 0);
        usb_serial_add_control(port, USB_RECIP_ENDPOINT, USB_REQ_CLEAR_FEATURE, 0, interface->input, 0);
    } else {
        usb_serial_add_control(port, USB_TYPE_VENDOR, 1, 8, 0, 0);
        usb_serial_add_control(port, USB_TYPE_VENDOR, 1, 9, 0, 0);
    }
}

static bool usb_pl2303_handle_report(USBSerialPort *port, const uint8_t *data, size_t _length) {
    usb_serial_set_status(port, data[0]);
    return true;
}

static bool usb_pl2303_probe(void *opaque, const USBSlaveDescriptors *descriptors) {
    static const USBSerialProtocol PL2303 = {
        .name = "DCA-140",
        .reads = 2,
        .allow_stall = true,
        .handle_report = usb_pl2303_handle_report,
    };
    const USBDescriptor *device = (const USBDescriptor *) descriptors->device;
    if (lduw_le_p(&device->u.device.idVendor_lo) != 0x11f5)
        return false;
    uint16_t product = lduw_le_p(&device->u.device.idProduct_lo);
    if (product != SIEMENS_MOBILE_CABLE && product != SIEMENS_X75 && product != SIEMENS_DCA140)
        return false;

    USBSerialInterface selected = { 0 };
    USBSerialInterface current = { 0 };
    bool active = false;
    size_t offset = 0;
    while (offset < descriptors->config_size) {
        const USBDescriptor *desc = (const USBDescriptor *) (descriptors->config + offset);
        offset += desc->bLength;
        if (desc->bDescriptorType == USB_DT_INTERFACE) {
            active = !desc->u.interface.bAlternateSetting;
            current = (USBSerialInterface) { .control = desc->u.interface.bInterfaceNumber };
        } else if (active && desc->bDescriptorType == USB_DT_ENDPOINT) {
            usb_serial_add_endpoint(&current, desc);
            if (current.input && current.output && current.control >= selected.control)
                selected = current;
        }
    }
    if (!selected.input)
        return false;

    bool legacy = device->u.device.bDeviceClass == USB_CLASS_COMM || device->u.device.bMaxPacketSize0 != 64;
    usb_pl2303_init(opaque, &selected, legacy);
    usb_serial_connect(opaque, &PL2303, &selected);
    return true;
}

static void usb_pl2303_register(void) {
    static const USBVirtualDriver DRIVER = {
        .probe = usb_pl2303_probe,
        .disconnect = usb_serial_disconnect,
    };
    usb_serial_register_driver(&DRIVER, false);
}

type_init(usb_pl2303_register)
