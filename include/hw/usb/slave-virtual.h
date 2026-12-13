/* SPDX-License-Identifier: GPL-2.0-or-later */
#ifndef HW_USB_SLAVE_VIRTUAL_H
#define HW_USB_SLAVE_VIRTUAL_H

#include "hw/usb/slave-host.h"

#define TYPE_USB_SLAVE_VIRTUAL "usb-slave-virtual"
OBJECT_DECLARE_SIMPLE_TYPE(USBVirtualHost, USB_SLAVE_VIRTUAL)

typedef struct USBVirtualDriver USBVirtualDriver;

struct USBVirtualDriver {
    bool (*probe)(void *opaque, const USBSlaveDescriptors *descriptors);
    void (*disconnect)(void *opaque);
};

void usb_virtual_register_driver(USBVirtualHost *host, const USBVirtualDriver *driver, void *opaque);
void usb_virtual_unregister_drivers(USBVirtualHost *host, void *opaque);

#endif
