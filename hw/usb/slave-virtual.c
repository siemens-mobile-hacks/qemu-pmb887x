/* SPDX-License-Identifier: GPL-2.0-or-later */
#include "qemu/osdep.h"
#include "qemu/bswap.h"
#include "qemu/error-report.h"
#include "hw/usb/slave-virtual.h"
#include "desc.h"

typedef struct USBVirtualBinding USBVirtualBinding;

struct USBVirtualBinding {
    const USBVirtualDriver *driver;
    void *opaque;
};

struct USBVirtualHost {
    USBSlaveHost parent_obj;
    GSList *drivers;
    USBVirtualBinding *active;
    USBSlaveTransfer configure;
    bool configured;
};

static bool usb_virtual_probe(USBVirtualHost *host, USBVirtualBinding *binding) {
    if (!binding->driver->probe(binding->opaque, &host->parent_obj.descriptors))
        return false;
    host->active = binding;
    return true;
}

void usb_virtual_register_driver(USBVirtualHost *host, const USBVirtualDriver *driver, void *opaque) {
    USBVirtualBinding *binding = g_new(USBVirtualBinding, 1);
    binding->driver = driver;
    binding->opaque = opaque;
    host->drivers = g_slist_append(host->drivers, binding);
    if (host->configured && !host->active)
        usb_virtual_probe(host, binding);
}

void usb_virtual_unregister_drivers(USBVirtualHost *host, void *opaque) {
    if (host->active && host->active->opaque == opaque)
        usb_slave_host_reset(&host->parent_obj);
    GSList **link = &host->drivers;
    while (*link) {
        USBVirtualBinding *binding = (*link)->data;
        if (binding->opaque == opaque) {
            *link = g_slist_delete_link(*link, *link);
            g_free(binding);
        } else {
            link = &(*link)->next;
        }
    }
}

static void usb_virtual_configured(USBSlaveTransfer *transfer, int status) {
    USBVirtualHost *host = container_of(transfer, USBVirtualHost, configure);
    if (status == USB_RET_NODEV)
        return;
    if (status) {
        error_report("USB SET_CONFIGURATION failed (%d)", status);
        return;
    }
    host->configured = true;
    for (GSList *entry = host->drivers; entry; entry = entry->next) {
        if (usb_virtual_probe(host, entry->data))
            return;
    }
    const USBDescriptor *device = (const USBDescriptor *) host->parent_obj.descriptors.device;
    error_report("No virtual USB driver for %04x:%04x", lduw_le_p(&device->u.device.idVendor_lo),
        lduw_le_p(&device->u.device.idProduct_lo));
}

static void usb_virtual_connected(USBSlaveHost *bus, const USBSlaveDescriptors *descriptors) {
    USBVirtualHost *host = USB_SLAVE_VIRTUAL(bus);
    const USBDescriptor *config = (const USBDescriptor *) descriptors->config;
    host->configure = (USBSlaveTransfer) {
        .setup = {
            .type = USB_RECIP_DEVICE,
            .request = USB_REQ_SET_CONFIGURATION,
            .value = cpu_to_le16(config->u.config.bConfigurationValue),
        },
        .complete = usb_virtual_configured,
        .deadline_ns = usb_slave_host_time_ns(bus) + USB_CONTROL_TIMEOUT_NS,
    };
    usb_slave_submit(bus, &host->configure);
}

static void usb_virtual_disconnected(USBSlaveHost *bus) {
    USBVirtualHost *host = USB_SLAVE_VIRTUAL(bus);
    host->configured = false;
    if (host->active) {
        host->active->driver->disconnect(host->active->opaque);
        host->active = NULL;
    }
}

static void usb_virtual_finalize(Object *obj) {
    USBVirtualHost *host = USB_SLAVE_VIRTUAL(obj);
    g_slist_free_full(host->drivers, g_free);
}

static void usb_virtual_class_init(ObjectClass *klass, const void *_data) {
    USBSlaveHostClass *hc = USB_SLAVE_HOST_CLASS(klass);
    hc->connected = usb_virtual_connected;
    hc->disconnected = usb_virtual_disconnected;
}

static const TypeInfo usb_virtual_info = {
    .name = TYPE_USB_SLAVE_VIRTUAL,
    .parent = TYPE_USB_SLAVE_HOST,
    .instance_size = sizeof(USBVirtualHost),
    .class_init = usb_virtual_class_init,
    .instance_finalize = usb_virtual_finalize,
};

static void usb_virtual_register_types(void) {
    type_register_static(&usb_virtual_info);
}

type_init(usb_virtual_register_types)
