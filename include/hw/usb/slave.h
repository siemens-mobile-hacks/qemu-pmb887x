/* SPDX-License-Identifier: GPL-2.0-or-later */
#ifndef HW_USB_SLAVE_H
#define HW_USB_SLAVE_H

#include "hw/core/pin-group.h"
#include "hw/usb/usb.h"

#define TYPE_USB_SLAVE_PORT "usb-slave-port"

typedef struct USBSlaveBus USBSlaveBus;
typedef enum USBSlaveLink USBSlaveLink;
typedef struct USBSlavePacket USBSlavePacket;
typedef struct USBSlaveOps USBSlaveOps;
typedef struct USBSlaveSetup USBSlaveSetup;

struct USBSlaveSetup {
    uint8_t type;
    uint8_t request;
    uint16_t value;
    uint16_t index;
    uint16_t length;
};

struct USBSlavePacket {
    uint8_t address;
    uint8_t endpoint;
    uint8_t pid;
    bool data1;
    bool transfer_start;
    uint8_t *data;
    size_t length;
};

enum USBSlaveLink {
    USB_SLAVE_DISABLED,
    USB_SLAVE_DISCONNECTED,
    USB_SLAVE_ATTACHED,
};

struct USBSlaveOps {
    void (*link_changed)(void *device, USBSlaveLink link);
    void (*reset)(void *device);
    void (*sof)(void *device, uint16_t frame);
    int (*packet)(void *device, USBSlavePacket *packet);
    void (*cancel)(void *device, uint8_t endpoint);
};

USBSlaveBus *usb_slave_bus_init(DeviceState *parent, const char *name, const USBSlaveOps *ops, void *device);

/* Roles of usb_pin_protocol: the device controller lines, then the cable lines of a usb-slave-port. */
enum USBPin {
    USB_PIN_DEVICE_DPLUS,
    USB_PIN_DEVICE_DMINUS,
    USB_PIN_PORT_DPLUS,
    USB_PIN_PORT_DMINUS,
    USB_PINS,
};

extern const PinProtocol usb_pin_protocol;
void usb_slave_bus_set_enabled(USBSlaveBus *bus, bool enabled);

#endif
