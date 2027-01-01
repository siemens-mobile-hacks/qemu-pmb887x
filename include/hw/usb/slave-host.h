/* SPDX-License-Identifier: GPL-2.0-or-later */
#ifndef HW_USB_SLAVE_HOST_H
#define HW_USB_SLAVE_HOST_H

#include "hw/usb/slave.h"

#define TYPE_USB_SLAVE_HOST "usb-slave-host"
OBJECT_DECLARE_TYPE(USBSlaveHost, USBSlaveHostClass, USB_SLAVE_HOST)

typedef struct USBSlaveTransfer USBSlaveTransfer;
typedef struct USBSlaveDescriptors USBSlaveDescriptors;

struct USBSlaveDescriptors {
    uint8_t device[18];
    uint8_t *config;
    size_t config_size;
};

struct USBSlaveHostClass {
    ObjectClass parent_class;
    void (*connected)(USBSlaveHost *host, const USBSlaveDescriptors *descriptors);
    void (*disconnected)(USBSlaveHost *host);
};

typedef enum USBSlaveStage {
    USB_SLAVE_SETUP,
    USB_SLAVE_DATA,
    USB_SLAVE_STATUS,
} USBSlaveStage;

struct USBSlaveTransfer {
    uint8_t endpoint;
    USBSlaveSetup setup;
    uint8_t *data;
    size_t length;
    bool zero_packet;
    void (*complete)(USBSlaveTransfer *transfer, int status);
    size_t actual;
    bool started;
    USBSlaveStage stage;
    int64_t deadline_ns;
};

#define USB_CONTROL_TIMEOUT_NS 500000000
#define USB_PIPE_COUNT (2 * (USB_MAX_ENDPOINTS + 1))

typedef struct USBSlavePipe USBSlavePipe;

struct USBSlavePipe {
    GQueue queue;
    uint8_t max_packet;
    uint8_t interface;
    bool data1;
    int64_t interval_ns;
    int64_t ready_ns;
};

typedef enum USBEnumeration {
    USB_ENUM_ATTACH,
    USB_ENUM_RESET,
    USB_ENUM_PREFIX,
    USB_ENUM_ADDRESS,
    USB_ENUM_DEVICE,
    USB_ENUM_CONFIG_HEADER,
    USB_ENUM_CONFIG,
    USB_ENUM_READY,
    USB_ENUM_FAILED,
} USBEnumeration;

struct USBSlaveHost {
    Object parent_obj;
    const USBSlaveOps *ops;
    void *device;
    bool attached;
    USBEnumeration state;
    USBSlaveDescriptors descriptors;
    uint8_t config_header[9];
    USBSlaveTransfer control;
    uint8_t address;
    uint16_t frame;
    int64_t next_frame_ns;
    USBSlavePipe pipes[USB_PIPE_COUNT];
    uint8_t next_pipe;
    USBSlavePipe *active;
    int64_t event_ns;
    bool dispatching;
    QEMUTimer *timer;
};

bool usb_slave_bind(USBSlaveHost *host, const USBSlaveOps *ops, void *device, Error **errp);
void usb_slave_unbind(USBSlaveHost *host);
void usb_slave_set_attached(USBSlaveHost *host, bool attached);

int64_t usb_slave_host_time_ns(USBSlaveHost *host);
void usb_slave_host_reset(USBSlaveHost *host);
bool usb_slave_submit(USBSlaveHost *host, USBSlaveTransfer *transfer);
void usb_slave_cancel(USBSlaveHost *host, USBSlaveTransfer *transfer);

#endif
