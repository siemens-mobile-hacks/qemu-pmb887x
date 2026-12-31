/* SPDX-License-Identifier: GPL-2.0-or-later */
#include "qemu/osdep.h"
#include "qemu/main-loop.h"
#include "qemu/config-file.h"
#include "qemu/module.h"
#include "qapi/error.h"
#include "system/system.h"
#include "qom/object_interfaces.h"
#include "chardev/char-fe.h"
#include "chardev/char.h"
#include "chardev/char-serial.h"
#include "qemu/timer.h"
#include "system/cpu-timers.h"
#include "hw/bluetooth/hci-transport.h"
#include "hw/core/bus-port.h"
#include "hw/core/irq.h"
#include "hw/usb/slave-serial.h"

#define TYPE_TEST_USB_CONTROLLER "test-usb-controller"

static const TypeInfo test_controller_info = {
    .name = TYPE_TEST_USB_CONTROLLER,
    .parent = TYPE_DEVICE,
};

static const uint8_t DEVICE_DESCRIPTOR[] = {
    18, USB_DT_DEVICE, 0x10, 1, 0, 0, 0, 8, 0x34, 0x12, 0x78, 0x56, 1, 0, 0, 0, 0, 1,
};
static const uint8_t CONFIG_DESCRIPTOR[] = {
    9, USB_DT_CONFIG, 117, 0, 5, 1, 0, 0x80, 25,
    9, USB_DT_INTERFACE, 0, 0, 1, USB_CLASS_COMM, 2, 0, 0,
    5, USB_DT_CS_INTERFACE, 6, 0, 1,
    7, USB_DT_ENDPOINT, 0x87, USB_ENDPOINT_XFER_INT, 8, 0, 1,
    9, USB_DT_INTERFACE, 1, 0, 2, USB_CLASS_CDC_DATA, 0, 0, 0,
    7, USB_DT_ENDPOINT, 0x85, USB_ENDPOINT_XFER_BULK, 64, 0, 0,
    7, USB_DT_ENDPOINT, 0x06, USB_ENDPOINT_XFER_BULK, 64, 0, 0,
    9, USB_DT_INTERFACE, 2, 0, 1, USB_CLASS_COMM, 2, 1, 0,
    7, USB_DT_ENDPOINT, 0x83, USB_ENDPOINT_XFER_INT, 10, 0, 2,
    9, USB_DT_INTERFACE, 3, 0, 0, 0xff, 0, 0, 0,
    9, USB_DT_INTERFACE, 3, 1, 1, 0xff, 0, 0, 0,
    7, USB_DT_ENDPOINT, 0x04, USB_ENDPOINT_XFER_BULK, 8, 0, 0,
    9, USB_DT_INTERFACE, 4, 0, 2, USB_CLASS_CDC_DATA, 0, 0, 0,
    7, USB_DT_ENDPOINT, 0x81, USB_ENDPOINT_XFER_BULK, 8, 0, 0,
    7, USB_DT_ENDPOINT, 0x02, USB_ENDPOINT_XFER_BULK, 8, 0, 0,
};
static const uint8_t SERIAL_REQUESTS[][8] = {
    { 0x21, 0x20, 0, 0, 2, 0, 7, 0 },
    { 0x21, 0x22, 3, 0, 2, 0, 0, 0 },
    { 0x21, 0x23, 250, 0, 2, 0, 0, 0 },
};
static const uint8_t PAYLOAD[] = "abcdefg";
static int64_t clock_ns;
static int modem_lines;

typedef struct TestDevice TestDevice;
struct TestDevice {
    USBSlaveHost *host;
    const uint8_t *descriptor;
    size_t offset;
    uint8_t address;
    uint8_t request;
    uint16_t frames;
    unsigned resets;
    unsigned setups;
    unsigned cancellations;
    unsigned retries;
    unsigned writes;
    unsigned alternate_writes;
    unsigned notifications;
    unsigned serial_requests;
    USBSlaveLink link;
    bool connected;
    bool invalid;
    bool stall;
    bool recover;
    bool reject_clear;
    bool duplicate;
    uint8_t halted;
    unsigned reads;
    unsigned clears;
};

typedef struct TestTransfer TestTransfer;
struct TestTransfer {
    USBSlaveTransfer transfer;
    USBSlaveHost *host;
    int status;
    unsigned completions;
};

static void test_link_changed(void *opaque, USBSlaveLink link);
static void test_reset(void *opaque);
static void test_sof(void *opaque, uint16_t frame);
static int test_packet(void *opaque, USBSlavePacket *packet);

static void test_transfer_cancel(void *opaque, uint8_t endpoint) {
    TestDevice *dev = opaque;
    g_assert_true(endpoint == 0x81 || endpoint == 0x83 || endpoint == 0x04);
    dev->cancellations++;
}

static const USBSlaveOps OPS = {
    .cancel = test_transfer_cancel,
    .link_changed = test_link_changed,
    .reset = test_reset,
    .sof = test_sof,
    .packet = test_packet,
};

int64_t cpus_get_virtual_clock(void) {
    return clock_ns;
}

void cpus_set_virtual_clock(int64_t new_time) {
    clock_ns = new_time;
}

static void test_notify(void *_opaque, QEMUClockType _type) {
}

static void test_link_changed(void *opaque, USBSlaveLink link) {
    TestDevice *dev = opaque;
    dev->link = link;
}

static void test_reset(void *opaque) {
    TestDevice *dev = opaque;
    dev->resets++;
    dev->address = 0;
    dev->frames = 0;
}

static void test_sof(void *opaque, uint16_t frame) {
    TestDevice *dev = opaque;
    g_assert_cmpuint(frame, ==, dev->frames & 0x7ff);
    dev->frames++;
}

static int test_serial_packet(TestDevice *dev, USBSlavePacket *packet) {
    if (packet->endpoint == 1) {
        if (!dev->reads++) {
            dev->halted |= BIT(1);
            return USB_RET_STALL;
        }
        g_assert_false(dev->halted & BIT(1));
        return USB_RET_NAK;
    }
    g_assert_cmpuint(packet->endpoint, ==, 2);
    g_assert_cmpuint(packet->length, ==, 8);
    switch (dev->writes++) {
        case 0:
            g_assert_false(packet->data1);
            g_assert_cmpmem(packet->data, 8, "abcdefgh", 8);
            return USB_RET_SUCCESS;
        case 1:
            g_assert_true(packet->data1);
            dev->halted |= BIT(2);
            return USB_RET_STALL;
        case 2:
            g_assert_false(dev->halted & BIT(2));
            g_assert_false(packet->data1);
            g_assert_cmpmem(packet->data, 8, "ijklmnop", 8);
            return USB_RET_SUCCESS;
        case 3:
            g_assert_true(packet->data1);
            g_assert_cmpmem(packet->data, 8, "qrstuvwx", 8);
            return USB_RET_SUCCESS;
        default:
            g_assert_not_reached();
    }
}

static int test_packet(void *opaque, USBSlavePacket *packet) {
    TestDevice *dev = opaque;
    g_assert_cmpuint(packet->address, ==, dev->address);
    if (dev->recover && (packet->endpoint == 1 || packet->endpoint == 2))
        return test_serial_packet(dev, packet);
    if (packet->endpoint == 1) {
        g_assert_cmpuint(packet->pid, ==, USB_TOKEN_IN);
        if (dev->stall)
            return USB_RET_STALL;
        if (!dev->writes) {
            dev->retries++;
            return USB_RET_NAK;
        }
        if (dev->duplicate) {
            dev->duplicate = false;
            packet->data1 = true;
            packet->length = 5;
            memcpy(packet->data, "stale", 5);
            return USB_RET_SUCCESS;
        }
        packet->data1 = false;
        packet->length = 3;
        memcpy(packet->data, "xyz", 3);
        return USB_RET_SUCCESS;
    }
    if (packet->endpoint == 2) {
        g_assert_cmpuint(packet->pid, ==, USB_TOKEN_OUT);
        g_assert_cmpint(packet->data1, ==, dev->writes % 2);
        if (dev->writes) {
            g_assert_cmpuint(packet->length, ==, 0);
        } else {
            g_assert_cmpmem(packet->data, packet->length, PAYLOAD, sizeof(PAYLOAD));
        }
        dev->writes++;
        return USB_RET_SUCCESS;
    }
    if (packet->endpoint == 3) {
        static const uint8_t REPORT[] = { 0xa1, 0x20, 0, 0, 2, 0, 2, 0, 3, 0 };
        g_assert_cmpuint(packet->pid, ==, USB_TOKEN_IN);
        g_assert_cmpuint(packet->length, ==, sizeof(REPORT));
        switch (dev->notifications++) {
            case 0:
                memcpy(packet->data, REPORT, sizeof(REPORT));
                break;
            case 1:
                memcpy(packet->data, REPORT, 8);
                packet->length = 8;
                break;
            case 2:
                packet->data[0] = 8;
                packet->data[1] = 0;
                packet->length = 2;
                break;
            default:
                return USB_RET_NAK;
        }
        return USB_RET_SUCCESS;
    }
    if (packet->endpoint == 4) {
        g_assert_cmpuint(packet->pid, ==, USB_TOKEN_OUT);
        g_assert_false(packet->data1);
        return dev->alternate_writes++ ? USB_RET_NAK : USB_RET_SUCCESS;
    }
    g_assert_cmpuint(packet->endpoint, ==, 0);
    if (packet->pid == USB_TOKEN_SETUP) {
        g_assert_false(packet->data1);
        g_assert_cmpuint(packet->length, ==, 8);
        if (packet->data[0] == (USB_TYPE_CLASS | USB_RECIP_INTERFACE)) {
            g_assert_cmpuint(dev->serial_requests, <, ARRAY_SIZE(SERIAL_REQUESTS));
            g_assert_cmpmem(packet->data, packet->length, SERIAL_REQUESTS[dev->serial_requests], sizeof(SERIAL_REQUESTS[0]));
            dev->serial_requests++;
        }
        if (packet->data[1] == USB_REQ_CLEAR_FEATURE) {
            uint8_t endpoint = dev->clears++ ? 2 : 0x81;
            uint8_t clear[] = { USB_RECIP_ENDPOINT, USB_REQ_CLEAR_FEATURE, 0, 0, endpoint, 0, 0, 0 };
            g_assert_cmpmem(packet->data, packet->length, clear, sizeof(clear));
            if (dev->reject_clear)
                return USB_RET_STALL;
            dev->halted &= ~BIT(endpoint & 0x7f);
        }
        dev->request = packet->data[1];
        dev->descriptor = packet->data[3] == USB_DT_DEVICE ? DEVICE_DESCRIPTOR : CONFIG_DESCRIPTOR;
        dev->offset = 0;
        dev->setups++;
    } else if (packet->length && packet->pid == USB_TOKEN_OUT) {
        static const uint8_t LINE_CODING[] = { 0x00, 0xc2, 0x01, 0x00, 0, 0, 8 };
        g_assert_cmpuint(dev->request, ==, 0x20);
        g_assert_cmpmem(packet->data, packet->length, LINE_CODING, sizeof(LINE_CODING));
    } else if (packet->length) {
        g_assert_cmpuint(packet->pid, ==, USB_TOKEN_IN);
        g_assert_cmpint(packet->data1, ==, (dev->offset / 8) % 2 == 0);
        size_t size = dev->descriptor == DEVICE_DESCRIPTOR ? sizeof(DEVICE_DESCRIPTOR) : sizeof(CONFIG_DESCRIPTOR);
        g_assert_cmpuint(dev->offset + packet->length, <=, size);
        memcpy(packet->data, dev->descriptor + dev->offset, packet->length);
        if (dev->invalid && dev->descriptor == CONFIG_DESCRIPTOR && dev->offset == 16)
            packet->data[2] = 0;
        dev->offset += packet->length;
    } else {
        g_assert_true(packet->data1);
        if (dev->request == USB_REQ_SET_ADDRESS) {
            g_assert_cmpuint(packet->pid, ==, USB_TOKEN_IN);
            dev->address = 1;
        } else if (dev->request == USB_REQ_GET_DESCRIPTOR) {
            g_assert_cmpuint(packet->pid, ==, USB_TOKEN_OUT);
        } else {
            g_assert_cmpuint(packet->pid, ==, USB_TOKEN_IN);
        }
    }
    return USB_RET_SUCCESS;
}

static bool test_connected(void *opaque, const USBSlaveDescriptors *descriptors) {
    TestDevice *dev = opaque;
    g_assert_cmpmem(descriptors->device, sizeof(descriptors->device), DEVICE_DESCRIPTOR, sizeof(DEVICE_DESCRIPTOR));
    g_assert_cmpmem(descriptors->config, descriptors->config_size, CONFIG_DESCRIPTOR, sizeof(CONFIG_DESCRIPTOR));
    dev->connected = true;
    return true;
}

static void test_disconnected(void *opaque) {
    TestDevice *dev = opaque;
    dev->connected = false;
}

static void test_complete(USBSlaveTransfer *transfer, int status) {
    TestTransfer *result = container_of(transfer, TestTransfer, transfer);
    result->completions++;
    result->status = status;
}

static void advance_ns(int64_t duration_ns) {
    int64_t end_ns = clock_ns + duration_ns;
    while (clock_ns < end_ns) {
        int64_t next_ns = qemu_clock_deadline_ns_all(QEMU_CLOCK_VIRTUAL, QEMU_TIMER_ATTR_ALL);
        clock_ns += qemu_soonest_timeout(end_ns - clock_ns, next_ns);
        qemu_clock_run_timers(QEMU_CLOCK_VIRTUAL);
    }
}

static const USBVirtualDriver TEST_DRIVER = {
    .probe = test_connected,
    .disconnect = test_disconnected,
};

static void test_attach(TestDevice *dev) {
    dev->host = USB_SLAVE_HOST(object_new(TYPE_USB_SLAVE_VIRTUAL));
    usb_virtual_register_driver(USB_SLAVE_VIRTUAL(dev->host), &TEST_DRIVER, dev);
    usb_slave_bind(dev->host, &OPS, dev, &error_abort);
    usb_slave_set_attached(dev->host, true);
    advance_ns(110000000);
    g_assert_cmpuint(dev->setups, ==, 0);
    advance_ns(3000000);
    g_assert_cmpuint(dev->frames, ==, 4);
    g_assert_cmpuint(dev->setups, ==, dev->invalid ? 5 : 6);
}

static void test_port(void) {
    Object *host = object_new_with_props(TYPE_USB_SLAVE_VIRTUAL, object_get_objects_root(), "usb-host", &error_abort, NULL);
    TestDevice dev = { .host = USB_SLAVE_HOST(host) };
    usb_virtual_register_driver(USB_SLAVE_VIRTUAL(dev.host), &TEST_DRIVER, &dev);
    DeviceState *controller = qdev_new(TYPE_TEST_USB_CONTROLLER);
    USBSlaveBus *bus = usb_slave_bus_init(controller, "USB", &OPS, &dev);
    qdev_realize(controller, NULL, &error_abort);
    BusState *usb = qdev_get_child_bus(controller, "USB");
    DeviceState *port = qdev_new(TYPE_USB_SLAVE_PORT);
    object_property_set_link(OBJECT(port), "host", host, &error_abort);
    qdev_realize(port, NULL, &error_abort);
    DeviceState *regulator = qdev_new(TYPE_TEST_USB_CONTROLLER);
    PinSupply *power = pin_supply_new_source(regulator, "VUSB");
    Object *owner = object_new(TYPE_CONTAINER);
    PinNetList *nets = pin_net_list_new(owner, "nets");
    PinNet *vusb = pin_net_list_get(nets, "VUSB");
    qdev_realize(regulator, NULL, &error_abort);
    pin_net_attach(vusb, regulator, "VUSB", 0, &error_abort);
    pin_net_attach(vusb, port, "POWER", 0, &error_abort);
    pin_net_list_realize(nets, &error_abort);
    qemu_irq pullup = qdev_get_gpio_in_named(port, "PULLUP", 0);

    usb_slave_bus_set_enabled(bus, true);
    g_assert_cmpint(dev.link, ==, USB_SLAVE_DISCONNECTED);
    pin_supply_set(power, 0);
    qdev_bus_port_bind(port, "DEVICE", usb, &error_abort);
    advance_ns(113000000);
    g_assert_cmpuint(dev.resets, ==, 0);
    qemu_irq_lower(pullup);
    pin_supply_set(power, 3100);
    advance_ns(113000000);
    g_assert_cmpuint(dev.resets, ==, 0);
    qemu_irq_raise(pullup);
    advance_ns(113000000);
    g_assert_true(dev.connected);

    DeviceState *other = qdev_new(TYPE_USB_SLAVE_PORT);
    qdev_realize(other, NULL, &error_abort);
    Error *err = NULL;
    g_assert_false(qdev_bus_port_bind(other, "DEVICE", usb, &err));
    error_free(err);

    uint8_t buf[8];
    TestTransfer input = { .transfer = {
        .endpoint = 0x81, .data = buf, .length = sizeof(buf), .complete = test_complete,
    } };
    g_assert_true(usb_slave_submit(dev.host, &input.transfer));
    advance_ns(100000);
    qdev_bus_port_bind(port, "DEVICE", NULL, &error_abort);
    g_assert_cmpint(dev.link, ==, USB_SLAVE_DISCONNECTED);
    g_assert_cmpint(input.status, ==, USB_RET_NODEV);
    g_assert_false(dev.connected);
    g_assert_false(user_creatable_del("usb-host", NULL));

    qdev_bus_port_bind(other, "DEVICE", usb, &error_abort);
    g_assert_cmpint(dev.link, ==, USB_SLAVE_DISCONNECTED);
    object_unparent(OBJECT(other));
    object_unref(other);
    qdev_bus_port_bind(port, "DEVICE", usb, &error_abort);
    advance_ns(113000000);
    g_assert_true(dev.connected);
    g_assert_cmpuint(input.completions, ==, 1);
    usb_slave_bus_set_enabled(bus, false);
    g_assert_cmpint(dev.link, ==, USB_SLAVE_DISABLED);
    g_assert_false(dev.connected);
    object_unparent(OBJECT(port));
    object_unref(port);
    object_unref(owner);
    object_unref(regulator);
    object_unparent(OBJECT(controller));
    object_unref(controller);
    g_assert_true(user_creatable_del("usb-host", &error_abort));
}

static void test_duplex(gconstpointer delayed) {
    TestDevice dev = { 0 };
    test_attach(&dev);
    g_assert_true(dev.connected);
    uint8_t buf[16];
    TestTransfer input = { .transfer = {
        .endpoint = 0x81, .data = buf, .length = sizeof(buf), .complete = test_complete,
    } };
    TestTransfer output = { .transfer = {
        .endpoint = 2, .data = (uint8_t *) PAYLOAD, .length = sizeof(PAYLOAD),
        .zero_packet = true, .complete = test_complete,
    } };
    g_assert_true(usb_slave_submit(dev.host, &input.transfer));
    g_assert_true(usb_slave_submit(dev.host, &output.transfer));
    advance_ns(13000);
    g_assert_cmpuint(dev.retries, ==, 0);
    if (delayed) {
        clock_ns += 17000;
        qemu_clock_run_timers(QEMU_CLOCK_VIRTUAL);
    } else {
        advance_ns(17000);
    }
    g_assert_cmpuint(dev.retries, ==, 1);
    g_assert_cmpuint(dev.writes, ==, 1);
    g_assert_cmpuint(output.completions, ==, 0);
    advance_ns(100000);
    g_assert_cmpuint(dev.writes, ==, 2);
    g_assert_cmpuint(output.completions, ==, 1);
    g_assert_cmpint(output.status, ==, USB_RET_SUCCESS);
    g_assert_cmpuint(input.completions, ==, 1);
    g_assert_cmpint(input.status, ==, USB_RET_SUCCESS);
    g_assert_cmpmem(buf, input.transfer.actual, "xyz", 3);
    usb_slave_unbind(dev.host);
    object_unref(dev.host);
}

static void test_duplicate_in(void) {
    TestDevice dev = { .duplicate = true, .writes = 1 };
    test_attach(&dev);
    uint8_t buf[8] = { 0 };
    static const uint8_t EXPECTED[8] = { 'x', 'y', 'z' };
    TestTransfer input = { .transfer = {
        .endpoint = 0x81, .data = buf, .length = sizeof(buf), .complete = test_complete,
    } };
    g_assert_true(usb_slave_submit(dev.host, &input.transfer));
    advance_ns(30000);
    g_assert_cmpuint(input.completions, ==, 1);
    g_assert_cmpint(input.status, ==, USB_RET_SUCCESS);
    g_assert_cmpuint(input.transfer.actual, ==, 3);
    g_assert_cmpmem(buf, sizeof(buf), EXPECTED, sizeof(EXPECTED));
    usb_slave_unbind(dev.host);
    object_unref(dev.host);
}

static void test_cancel(void) {
    TestDevice dev = { 0 };
    test_attach(&dev);
    uint8_t buf[8];
    TestTransfer first = { .transfer = {
        .endpoint = 0x81, .data = buf, .length = sizeof(buf), .complete = test_complete,
    } };
    TestTransfer second = first;
    g_assert_true(usb_slave_submit(dev.host, &first.transfer));
    g_assert_true(usb_slave_submit(dev.host, &second.transfer));
    advance_ns(100000);
    usb_slave_cancel(dev.host, &second.transfer);
    g_assert_cmpint(second.status, ==, USB_RET_REMOVE_FROM_QUEUE);
    g_assert_cmpuint(dev.cancellations, ==, 0);

    g_assert_true(usb_slave_submit(dev.host, &second.transfer));
    usb_slave_cancel(dev.host, &first.transfer);
    g_assert_cmpuint(dev.cancellations, ==, 1);
    dev.stall = true;
    advance_ns(100000);
    g_assert_cmpuint(first.completions, ==, 1);
    g_assert_cmpint(first.status, ==, USB_RET_REMOVE_FROM_QUEUE);
    g_assert_cmpuint(second.completions, ==, 2);
    g_assert_cmpint(second.status, ==, USB_RET_STALL);
    g_assert_true(usb_slave_submit(dev.host, &second.transfer));
    usb_slave_host_reset(dev.host);
    g_assert_false(dev.connected);
    g_assert_cmpuint(second.completions, ==, 3);
    g_assert_cmpint(second.status, ==, USB_RET_NODEV);
    advance_ns(13000000);
    g_assert_true(dev.connected);
    usb_slave_set_attached(dev.host, false);
    advance_ns(3000000);
    g_assert_cmpuint(dev.frames, ==, 4);
    g_assert_false(dev.connected);
    usb_slave_unbind(dev.host);
    object_unref(dev.host);
}

static bool test_bt_probe(void *opaque, const USBSlaveDescriptors *descriptors) {
    TestDevice *dev = opaque;
    dev->connected = descriptors->device[4] == 0xe0;
    return dev->connected;
}

static enum hci_send_result test_bt_send(HCIChardev *_controller, const uint8_t *packet, size_t size) {
    const uint8_t blocked[69] = { 2, 1, 0x20, 64, 0 };
    if (size == sizeof(blocked)) {
        g_assert_cmpmem(packet, size, blocked, sizeof(blocked));
        return HCI_SEND_RETRY;
    }
    const uint8_t expected[] = { 2, 2, 0x20, 1, 0, 0xaa };
    g_assert_cmpmem(packet, size, expected, sizeof(expected));
    return HCI_SEND_OK;
}

static void test_bt_class_init(ObjectClass *klass, const void *_data) {
    HCI_CHARDEV_CLASS(klass)->send = test_bt_send;
}

static const TypeInfo test_bt_info = {
    .name = "chardev-test-bt",
    .parent = TYPE_HCI_CHARDEV,
    .class_init = test_bt_class_init,
};

static void test_bt_cancel(void) {
    static const USBVirtualDriver DRIVER = { .probe = test_bt_probe, .disconnect = test_disconnected };
    Object *root = object_get_objects_root();
    Object *host = object_new_with_props(TYPE_USB_SLAVE_VIRTUAL, root, "usb-host", &error_abort, NULL);
    TestDevice dev = { .host = USB_SLAVE_HOST(host) };
    usb_virtual_register_driver(USB_SLAVE_VIRTUAL(host), &DRIVER, &dev);
    Chardev *chr = qemu_chardev_new("hci", test_bt_info.name, NULL, NULL, &error_abort);
    qemu_chr_be_event(chr, CHR_EVENT_OPENED);
    Object *bt = object_new_with_props("usb-slave-bluetooth", root, "bt", &error_abort,
        "host", "usb-host", "chardev", "hci", NULL);
    advance_ns(114000000);
    g_assert_true(dev.connected);

    uint8_t blocked[68] = { 1, 0x20, 64, 0 };
    TestTransfer first = { .transfer = {
        .endpoint = 2, .data = blocked, .length = sizeof(blocked), .complete = test_complete,
    } };
    g_assert_true(usb_slave_submit(dev.host, &first.transfer));
    advance_ns(2000000);
    g_assert_cmpuint(first.transfer.actual, ==, 64);
    usb_slave_cancel(dev.host, &first.transfer);
    g_assert_cmpint(first.status, ==, USB_RET_REMOVE_FROM_QUEUE);

    uint8_t next[] = { 2, 0x20, 1, 0, 0xaa };
    TestTransfer second = { .transfer = {
        .endpoint = 2, .data = next, .length = sizeof(next), .complete = test_complete,
    } };
    g_assert_true(usb_slave_submit(dev.host, &second.transfer));
    advance_ns(2000000);
    g_assert_cmpuint(second.completions, ==, 1);
    g_assert_cmpint(second.status, ==, USB_RET_SUCCESS);
    object_unparent(bt);
    object_unparent(OBJECT(chr));
    object_unparent(host);
}

static void test_reconnect(void) {
    TestDevice dev = { 0 };
    test_attach(&dev);
    usb_slave_host_reset(dev.host);
    usb_slave_set_attached(dev.host, false);
    usb_slave_set_attached(dev.host, true);
    advance_ns(99000000);
    usb_slave_set_attached(dev.host, false);
    advance_ns(12000000);
    g_assert_cmpuint(dev.resets, ==, 1);
    g_assert_cmpuint(dev.setups, ==, 6);
    g_assert_false(dev.connected);

    usb_slave_set_attached(dev.host, true);
    advance_ns(113000000);
    g_assert_cmpuint(dev.resets, ==, 2);
    g_assert_cmpuint(dev.setups, ==, 12);
    g_assert_true(dev.connected);
    usb_slave_unbind(dev.host);
    object_unref(dev.host);
}

static void test_driver_switch(void) {
    TestDevice dev = { 0 };
    TestDevice replacement = { 0 };
    test_attach(&dev);
    USBVirtualHost *host = USB_SLAVE_VIRTUAL(dev.host);
    usb_virtual_register_driver(host, &TEST_DRIVER, &replacement);
    g_assert_false(replacement.connected);
    usb_virtual_unregister_drivers(host, &dev);
    g_assert_false(dev.connected);
    advance_ns(13000000);
    g_assert_false(dev.connected);
    g_assert_true(replacement.connected);

    usb_virtual_unregister_drivers(host, &replacement);
    advance_ns(13000000);
    g_assert_false(replacement.connected);
    usb_virtual_register_driver(host, &TEST_DRIVER, &dev);
    g_assert_true(dev.connected);
    usb_slave_unbind(dev.host);
    g_assert_false(dev.connected);
    object_unref(dev.host);
}

static void test_invalid_config(void) {
    TestDevice dev = { .invalid = true };
    test_attach(&dev);
    g_assert_false(dev.connected);
    usb_slave_unbind(dev.host);
    object_unref(dev.host);
}

static void test_complete_and_resubmit(USBSlaveTransfer *transfer, int status) {
    test_complete(transfer, status);
    g_assert_false(usb_slave_submit(container_of(transfer, TestTransfer, transfer)->host, transfer));
}

static void select_setting(TestDevice *dev, uint8_t recipient, uint8_t request, uint16_t value, uint16_t index) {
    TestTransfer select = {
        .transfer = {
            .setup = {
                .type = recipient,
                .request = request,
                .value = cpu_to_le16(value),
                .index = cpu_to_le16(index),
            },
            .complete = test_complete,
        },
    };
    g_assert_true(usb_slave_submit(dev->host, &select.transfer));
    advance_ns(3000000);
    g_assert_cmpuint(select.completions, ==, 1);
    g_assert_cmpint(select.status, ==, USB_RET_SUCCESS);
}

static void test_alternate_setting(void) {
    TestDevice dev = { 0 };
    test_attach(&dev);
    uint8_t data[] = "12345";
    TestTransfer first = { .transfer = { .endpoint = 4, .data = data, .length = 5, .complete = test_complete } };
    TestTransfer pending = first;
    pending.host = dev.host;
    pending.transfer.complete = test_complete_and_resubmit;
    g_assert_false(usb_slave_submit(dev.host, &first.transfer));

    select_setting(&dev, USB_RECIP_INTERFACE, USB_REQ_SET_INTERFACE, 1, 3);
    g_assert_true(usb_slave_submit(dev.host, &first.transfer));
    advance_ns(1000000);
    g_assert_cmpuint(first.completions, ==, 1);
    g_assert_cmpint(first.status, ==, USB_RET_SUCCESS);

    select_setting(&dev, USB_RECIP_INTERFACE, USB_REQ_SET_INTERFACE, 1, 3);
    g_assert_true(usb_slave_submit(dev.host, &pending.transfer));
    select_setting(&dev, USB_RECIP_INTERFACE, USB_REQ_SET_INTERFACE, 0, 0x103);
    g_assert_cmpuint(pending.completions, ==, 0);
    select_setting(&dev, USB_RECIP_INTERFACE, USB_REQ_SET_INTERFACE, 0, 3);
    g_assert_cmpuint(pending.completions, ==, 1);
    g_assert_cmpint(pending.status, ==, USB_RET_IOERROR);
    g_assert_cmpuint(dev.cancellations, ==, 1);
    g_assert_false(usb_slave_submit(dev.host, &pending.transfer));

    select_setting(&dev, USB_RECIP_INTERFACE, USB_REQ_SET_INTERFACE, 1, 3);
    select_setting(&dev, USB_RECIP_DEVICE, USB_REQ_SET_CONFIGURATION, 1, 0);
    g_assert_false(usb_slave_submit(dev.host, &pending.transfer));
    usb_slave_unbind(dev.host);
    object_unref(dev.host);
}

static int test_ioctl(Chardev *_chr, int cmd, void *arg) {
    g_assert_cmpint(cmd, ==, CHR_IOCTL_SERIAL_SET_TIOCM);
    modem_lines = *(int *) arg;
    return 0;
}

static void test_serial(gconstpointer recover) {
    TestDevice dev = { .recover = recover != NULL };
    Object *root = object_get_objects_root();
    Object *host = object_new_with_props(TYPE_USB_SLAVE_VIRTUAL, root, "usb-host", &error_abort, NULL);
    Object *serial = object_new_with_props(TYPE_USB_VIRTUAL_SERIAL, root, "usb-serial", &error_abort,
        "host", "usb-host", "path", "null", NULL);
    dev.host = USB_SLAVE_HOST(host);
    usb_slave_bind(dev.host, &OPS, &dev, &error_abort);
    Chardev *chr = qemu_chr_find("usb-serial");
    ChardevClass *backend = CHARDEV_GET_CLASS(chr);
    g_assert_null(backend->chr_ioctl);
    backend->chr_ioctl = test_ioctl;
    usb_slave_set_attached(dev.host, true);
    advance_ns(114000000);
    g_assert_cmpuint(dev.notifications, ==, 1);
    g_assert_cmpint(modem_lines, ==, CHR_TIOCM_CAR | CHR_TIOCM_DSR);
    advance_ns(2000000);
    g_assert_cmpuint(dev.notifications, ==, 2);
    g_assert_cmpint(modem_lines, ==, CHR_TIOCM_CAR | CHR_TIOCM_DSR);
    advance_ns(2000000);
    g_assert_cmpint(modem_lines, ==, CHR_TIOCM_RI);
    if (recover) {
        g_assert_cmpuint(dev.reads, >, 1);
        g_assert_cmpint(qemu_chr_be_can_write(chr), >=, 21);
        qemu_chr_be_write(chr, (const uint8_t *) "abcdefghijklmnopqrstu", 21);
        g_assert_cmpint(qemu_chr_be_can_write(chr), >=, 3);
        qemu_chr_be_write(chr, (const uint8_t *) "vwx", 3);
        advance_ns(1000000);
        g_assert_cmpuint(dev.clears, ==, 2);
        g_assert_cmpuint(dev.writes, ==, 4);
        g_assert_cmpint(qemu_chr_be_can_write(chr), >=, 16);
    }
    qemu_chr_be_event(chr, CHR_EVENT_BREAK);
    advance_ns(1000000);
    g_assert_cmpuint(dev.serial_requests, ==, ARRAY_SIZE(SERIAL_REQUESTS));
    if (recover) {
        dev.reject_clear = true;
        dev.reads = 0;
        dev.clears = 0;
        advance_ns(5000000);
        g_assert_cmpuint(dev.clears, ==, 1);
        g_assert_false(chr->fe->fe_is_open);
    } else {
        qemu_chr_be_write(chr, (const uint8_t *) "pending", 7);
        usb_slave_set_attached(dev.host, false);
        g_assert_cmpint(qemu_chr_be_can_write(chr), >=, 5);
        qemu_chr_be_write(chr, (const uint8_t *) "stale", 5);
        dev.serial_requests = 0;
        usb_slave_set_attached(dev.host, true);
        advance_ns(114000000);
        qemu_chr_be_write(chr, PAYLOAD, sizeof(PAYLOAD));
        advance_ns(1000000);
        g_assert_cmpuint(dev.writes, ==, 1);
    }
    backend->chr_ioctl = NULL;
    usb_slave_unbind(dev.host);
    g_assert_false(user_creatable_del("usb-host", NULL));
    object_unparent(serial);
    g_assert_true(user_creatable_del("usb-host", &error_abort));
}

int main(int argc, char **argv) {
    g_test_init(&argc, &argv, NULL);
    qemu_virtual_timers_on_vcpu = true;
    qemu_init_clocks(test_notify);
    qemu_clock_enable(QEMU_CLOCK_VIRTUAL, true);
    qemu_clock_set_virtual_timers_thread();
    rust_bql_mock_lock();
    module_call_init(MODULE_INIT_QOM);
    type_register_static(&test_controller_info);
    type_register_static(&test_bt_info);
    Object *machine = object_property_add_new_container(object_get_root(), "machine");
    object_property_add_new_container(machine, "unattached");
    qemu_add_opts(&qemu_chardev_opts);
    g_test_add_func("/usb-slave/port", test_port);
    g_test_add_func("/usb-slave/driver-switch", test_driver_switch);
    g_test_add_data_func("/usb-slave/serial", NULL, test_serial);
    g_test_add_data_func("/usb-slave/serial-stall", GINT_TO_POINTER(1), test_serial);
    g_test_add_data_func("/usb-slave/duplex", NULL, test_duplex);
    g_test_add_data_func("/usb-slave/late-timer", GINT_TO_POINTER(1), test_duplex);
    g_test_add_func("/usb-slave/duplicate-in", test_duplicate_in);
    g_test_add_func("/usb-slave/cancel", test_cancel);
    g_test_add_func("/usb-slave/bt-cancel", test_bt_cancel);
    g_test_add_func("/usb-slave/reconnect", test_reconnect);
    g_test_add_func("/usb-slave/invalid-config", test_invalid_config);
    g_test_add_func("/usb-slave/alternate-setting", test_alternate_setting);
    return g_test_run();
}
