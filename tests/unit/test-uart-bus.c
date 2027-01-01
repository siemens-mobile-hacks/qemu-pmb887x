/* SPDX-License-Identifier: GPL-2.0-or-later */
#include "qemu/osdep.h"
#include "chardev/char-fe.h"
#include "hw/char/uart-bus.h"
#include "hw/core/qdev-properties-system.h"
#include "qapi/error.h"
#include "qemu/config-file.h"
#include "qemu/main-loop.h"
#include "qemu/module.h"
#include "qemu/timer.h"
#include "system/cpu-timers.h"
#include "system/system.h"

#define TYPE_TEST_UART "test-uart"

static const TypeInfo test_uart_info = {
    .name = TYPE_TEST_UART,
    .parent = TYPE_DEVICE,
};

const PropertyInfo qdev_prop_chr = { .type = "str" };

static int64_t clock_ns;
static int64_t frame_ns;
static uint32_t starts;
static uint8_t received[4];
static int64_t deadlines[4];
static size_t count;
static bool blocked;
static bool close_on_write;
static uint8_t output[8];
static size_t written;

int64_t cpus_get_virtual_clock(void) {
    return clock_ns;
}

void cpus_set_virtual_clock(int64_t new_time) {
    clock_ns = new_time;
}

static void test_notify(void *_opaque, QEMUClockType _type) {
}

static int64_t test_frame_ns(DeviceState *_dev) {
    return frame_ns;
}

static void test_start(DeviceState *_dev, uint8_t _byte, int64_t _frame_end_ns) {
    starts++;
}

static void test_receive(DeviceState *_dev, uint8_t byte, uint32_t baud, int64_t end_ns) {
    g_assert_cmpuint(baud, ==, UART_BAUD_AUTO);
    g_assert_cmpuint(count, <, ARRAY_SIZE(received));
    received[count] = byte;
    deadlines[count++] = end_ns;
}

static int test_write(Chardev *chr, const uint8_t *buf, int _size) {
    if (close_on_write) {
        qemu_chr_be_event(chr, CHR_EVENT_CLOSED);
        errno = EIO;
        return -1;
    }
    if (blocked) {
        errno = EAGAIN;
        return -1;
    }
    g_assert_cmpuint(written, <, ARRAY_SIZE(output));
    output[written++] = buf[0];
    return 1;
}

static gboolean test_dispatch(GSource *_source, GSourceFunc callback, void *opaque) {
    FEWatchFunc writable = (FEWatchFunc) callback;
    return writable(NULL, G_IO_OUT, opaque);
}

static GSource *test_watch(Chardev *_chr, GIOCondition _condition) {
    static GSourceFuncs funcs = { .dispatch = test_dispatch };
    GSource *source = g_source_new(&funcs, sizeof(GSource));
    g_source_set_ready_time(source, 0);
    return source;
}

static void test_frame_timing(UARTBus *uart, Chardev *chr) {
    frame_ns = 100;
    qemu_chr_be_write(chr, (const uint8_t *) "ABC", 3);
    clock_ns = 40;
    frame_ns = 0;
    uart_bus_accept_input(uart);
    clock_ns = 1040;
    qemu_clock_run_timers(QEMU_CLOCK_VIRTUAL);
    g_assert_cmpuint(count, ==, 0);
    frame_ns = 200;
    uart_bus_accept_input(uart);
    clock_ns = 1410;
    qemu_clock_run_timers(QEMU_CLOCK_VIRTUAL);
    g_assert_cmpuint(count, ==, 2);
    g_assert_cmpint(deadlines[0], ==, 1160);
    g_assert_cmpint(deadlines[1], ==, 1360);
    frame_ns = 100;
    uart_bus_accept_input(uart);
    clock_ns = 1485;
    qemu_clock_run_timers(QEMU_CLOCK_VIRTUAL);
    g_assert_cmpmem(received, count, "ABC", 3);
    g_assert_cmpint(deadlines[2], ==, 1485);
    g_assert_cmpuint(starts, ==, 3);
}

static void test_backpressure(UARTBus *uart, Chardev *chr, DeviceState *bridge) {
    blocked = true;
    uart_bus_send(uart, 'A', 115200, clock_ns);
    uart_bus_send(uart, 'B', 115200, clock_ns);
    qemu_chr_be_event(chr, CHR_EVENT_CLOSED);
    g_main_context_iteration(NULL, false);
    blocked = false;
    g_main_context_iteration(NULL, false);
    g_assert_cmpmem(output, written, "AB", 2);

    size_t before = count;
    qemu_chr_be_write(chr, (const uint8_t *) "D", 1);
    blocked = true;
    uart_bus_send(uart, 'X', 115200, clock_ns);
    device_cold_reset(bridge);
    blocked = false;
    uart_bus_send(uart, 'Y', 115200, clock_ns);
    g_assert_cmpmem(output, written, "ABY", 3);
    clock_ns += frame_ns;
    qemu_clock_run_timers(QEMU_CLOCK_VIRTUAL);
    g_assert_cmpuint(count, ==, before);

    qemu_chr_set_feature(chr, QEMU_CHAR_FEATURE_RECONNECTABLE);
    qemu_chr_be_event(chr, CHR_EVENT_OPENED);
    blocked = true;
    uart_bus_send(uart, 'Z', 115200, clock_ns);
    qemu_chr_be_event(chr, CHR_EVENT_CLOSED);
    qemu_chr_be_event(chr, CHR_EVENT_OPENED);
    blocked = false;
    uart_bus_send(uart, 'W', 115200, clock_ns);
    g_assert_cmpmem(output, written, "ABYW", 4);

    blocked = true;
    uart_bus_send(uart, 'R', 115200, clock_ns);
    blocked = false;
    close_on_write = true;
    g_main_context_iteration(NULL, false);
    close_on_write = false;
    qemu_chr_be_event(chr, CHR_EVENT_OPENED);
    uart_bus_send(uart, 'S', 115200, clock_ns);
    g_assert_cmpmem(output, written, "ABYWS", 5);
}

static void test_uart(void) {
    DeviceState *controller = qdev_new(TYPE_TEST_UART);
    qdev_realize(controller, NULL, &error_abort);
    BusState *bus = qbus_new(TYPE_UART_BUS, controller, "UART");
    UARTBus *uart = UART_BUS(bus);
    uart->rx_frame_ns = test_frame_ns;
    uart->rx_start = test_start;
    uart->receive = test_receive;

    Chardev *chr = qemu_chr_new("uart", "null", NULL);
    ChardevClass *backend = CHARDEV_GET_CLASS(chr);
    backend->chr_write = test_write;
    backend->chr_add_watch = test_watch;
    DeviceState *bridge = qdev_new("uart-chardev");
    ObjectProperty *prop = object_property_find(OBJECT(bridge), "chardev");
    CharFrontend *frontend = object_field_prop_ptr(OBJECT(bridge), prop->opaque);
    qemu_chr_fe_init(frontend, chr, &error_abort);
    qdev_realize(bridge, bus, &error_abort);

    DeviceState *other = qdev_new("uart-chardev");
    g_assert_false(qdev_set_parent_bus(other, bus, NULL));
    object_unref(other);

    test_frame_timing(uart, chr);
    test_backpressure(uart, chr, bridge);

    size_t before = written;
    qdev_unrealize(bridge);
    uart_bus_send(uart, 'Q', 115200, clock_ns);
    g_assert_cmpuint(written, ==, before);
    qemu_chr_fe_deinit(frontend, true);
    object_unparent(OBJECT(bridge));
    object_unref(bridge);
    object_unparent(OBJECT(controller));
    object_unref(controller);
}

#define TYPE_TEST_UART_PEER "test-uart-peer"

typedef struct TestUARTPeer TestUARTPeer;

struct TestUARTPeer {
    DeviceState parent_obj;
    UARTPort port;
    uint8_t received[4];
    size_t count;
};

static void test_peer_receive(UARTPort *port, uint8_t byte, uint32_t _baud, int64_t _frame_end_ns) {
    TestUARTPeer *peer = container_of(port, TestUARTPeer, port);
    peer->received[peer->count++] = byte;
}

static const UARTPortOps test_peer_ops = {
    .receive = test_peer_receive,
};

static void test_peer_init(Object *obj) {
    TestUARTPeer *peer = (TestUARTPeer *) obj;
    uart_port_init(DEVICE(obj), &peer->port, "HCI", &test_peer_ops);
}

static const TypeInfo test_uart_peer_info = {
    .name = TYPE_TEST_UART_PEER,
    .parent = TYPE_DEVICE,
    .instance_size = sizeof(TestUARTPeer),
    .instance_init = test_peer_init,
};

static void test_port_flow(void) {
    DeviceState *controller = qdev_new(TYPE_TEST_UART);
    qdev_realize(controller, NULL, &error_abort);
    BusState *bus = qbus_new(TYPE_UART_BUS, controller, "UART");
    UART_BUS(bus)->receive = test_receive;
    DeviceState *dev = qdev_new(TYPE_TEST_UART_PEER);
    TestUARTPeer *peer = (TestUARTPeer *) dev;
    qdev_realize(dev, NULL, &error_abort);
    qdev_bus_port_bind(dev, "HCI", bus, &error_abort);
    count = 0;

    uart_bus_send(UART_BUS(bus), 'A', 115200, 0);
    uart_port_send(&peer->port, 'a', UART_BAUD_AUTO, 0);
    g_assert_cmpmem(peer->received, peer->count, "A", 1);
    g_assert_cmpmem(received, count, "a", 1);

    qdev_bus_port_set_flow(dev, "HCI", QDEV_BUS_PORT_FLOW_TO_BUS, &error_abort);
    uart_bus_send(UART_BUS(bus), 'B', 115200, 0);
    uart_port_send(&peer->port, 'b', UART_BAUD_AUTO, 0);
    g_assert_cmpmem(peer->received, peer->count, "A", 1);
    g_assert_cmpmem(received, count, "ab", 2);

    qdev_bus_port_set_flow(dev, "HCI", QDEV_BUS_PORT_FLOW_TO_PORT, &error_abort);
    uart_bus_send(UART_BUS(bus), 'C', 115200, 0);
    uart_port_send(&peer->port, 'c', UART_BAUD_AUTO, 0);
    g_assert_cmpmem(peer->received, peer->count, "AC", 2);
    g_assert_cmpmem(received, count, "ab", 2);

    qdev_bus_port_set_flow(dev, "HCI", QDEV_BUS_PORT_FLOW_ALL | QDEV_BUS_PORT_FLOW_ECHO, &error_abort);
    uart_bus_send(UART_BUS(bus), 'E', UART_BAUD_AUTO, 0);
    g_assert_cmpmem(peer->received, peer->count, "ACE", 3);
    g_assert_cmpmem(received, count, "abE", 3);

    qdev_bus_port_bind(dev, "HCI", NULL, &error_abort);
    uart_port_send(&peer->port, 'd', UART_BAUD_AUTO, 0);
    g_assert_cmpmem(received, count, "abE", 3);
    object_unparent(OBJECT(dev));
    object_unref(dev);
    object_unparent(OBJECT(controller));
    object_unref(controller);
}

static void test_baud_tolerance(void) {
    g_assert_false(uart_is_baud_compatible(9499, 10000));
    g_assert_true(uart_is_baud_compatible(9500, 10000));
    g_assert_true(uart_is_baud_compatible(10500, 10000));
    g_assert_false(uart_is_baud_compatible(10501, 10000));
    g_assert_true(uart_is_baud_compatible(300, UART_BAUD_AUTO));
}

int main(int argc, char **argv) {
    g_test_init(&argc, &argv, NULL);
    qemu_virtual_timers_on_vcpu = true;
    qemu_init_clocks(test_notify);
    qemu_clock_enable(QEMU_CLOCK_VIRTUAL, true);
    qemu_clock_set_virtual_timers_thread();
    rust_bql_mock_lock();
    module_call_init(MODULE_INIT_QOM);
    type_register_static(&test_uart_info);
    type_register_static(&test_uart_peer_info);
    Object *machine = object_property_add_new_container(object_get_root(), "machine");
    object_property_add_new_container(machine, "unattached");
    qemu_add_opts(&qemu_chardev_opts);
    g_test_add_func("/uart/bridge", test_uart);
    g_test_add_func("/uart/port-flow", test_port_flow);
    g_test_add_func("/uart/baud-tolerance", test_baud_tolerance);
    return g_test_run();
}
