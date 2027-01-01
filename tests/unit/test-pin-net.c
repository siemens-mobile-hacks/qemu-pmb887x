/* SPDX-License-Identifier: GPL-2.0-or-later */
#include "qemu/osdep.h"

#include "hw/core/irq.h"
#include "hw/core/pin-net.h"
#include "qapi/error.h"
#include "qemu/module.h"

#define TYPE_TEST_PINS "pin-net-test-pins"
OBJECT_DECLARE_SIMPLE_TYPE(TestPins, TEST_PINS)

#define TEST_LINES 2

struct TestPins {
    DeviceState parent_obj;
    qemu_irq out[TEST_LINES];
    qemu_irq io_out;
    int in[TEST_LINES];
    int io_in;
    unsigned in_events[TEST_LINES];
};

static void test_pins_handle_in(void *opaque, int n, int level) {
    TestPins *pins = opaque;

    pins->in[n] = level;
    pins->in_events[n]++;
}

static void test_pins_handle_io(void *opaque, int _n, int level) {
    TestPins *pins = opaque;

    pins->io_in = level;
}

static void test_pins_init(Object *obj) {
    TestPins *pins = TEST_PINS(obj);
    DeviceState *dev = DEVICE(obj);

    qdev_init_gpio_out_named(dev, pins->out, "OUT", TEST_LINES);
    qdev_init_gpio_in_named(dev, test_pins_handle_in, "IN", TEST_LINES);
    qdev_init_gpio_out_named(dev, &pins->io_out, "IO", 1);
    qdev_init_gpio_in_named(dev, test_pins_handle_io, "IO", 1);
    pin_switch_init_lines(dev, "SW", 3);
    for (int i = 0; i < TEST_LINES; i++)
        pins->in[i] = -1;
    pins->io_in = -1;
}

static const TypeInfo test_pins_info = {
    .name = TYPE_TEST_PINS,
    .parent = TYPE_DEVICE,
    .instance_size = sizeof(TestPins),
    .instance_init = test_pins_init,
};

typedef struct TestBoard TestBoard;

struct TestBoard {
    Object *owner;
    PinNetList *nets;
    TestPins *a;
    TestPins *b;
};

static TestPins *test_pins_new(void) {
    DeviceState *dev = qdev_new(TYPE_TEST_PINS);

    qdev_realize(dev, NULL, &error_abort);
    return TEST_PINS(dev);
}

static void test_board_init(TestBoard *board) {
    board->owner = object_new(TYPE_CONTAINER);
    board->nets = pin_net_list_new(board->owner, "nets");
    board->a = test_pins_new();
    board->b = test_pins_new();
}

static void test_board_cleanup(TestBoard *board) {
    object_unref(board->owner);
    object_unref(OBJECT(board->a));
    object_unref(OBJECT(board->b));
}

static void test_attach(PinNet *net, TestPins *pins, const char *line, int n) {
    pin_net_attach(net, DEVICE(pins), line, n, &error_abort);
}

static void test_single_driver(void) {
    TestBoard board;
    test_board_init(&board);
    PinNet *net = pin_net_list_get(board.nets, "TX");

    test_attach(net, board.a, "OUT", 0);
    test_attach(net, board.b, "IN", 0);
    pin_net_list_realize(board.nets, &error_abort);
    g_assert_cmpint(board.b->in_events[0], ==, 0);

    qemu_set_irq(board.a->out[0], 1);
    g_assert_cmpint(board.b->in[0], ==, 1);
    qemu_set_irq(board.a->out[0], 1);
    g_assert_cmpint(board.b->in_events[0], ==, 1);
    qemu_set_irq(board.a->out[0], 0);
    g_assert_cmpint(board.b->in[0], ==, 0);
    g_assert_cmpint(board.b->in_events[0], ==, 2);
    test_board_cleanup(&board);
}

static void test_level_before_realize(void) {
    TestBoard board;
    test_board_init(&board);
    PinNet *net = pin_net_list_get(board.nets, "AC_RX");

    test_attach(net, board.a, "OUT", 0);
    test_attach(net, board.b, "IN", 0);
    qemu_set_irq(board.a->out[0], 1);
    g_assert_cmpint(board.b->in_events[0], ==, 0);
    pin_net_list_realize(board.nets, &error_abort);
    g_assert_cmpint(board.b->in[0], ==, 1);
    test_board_cleanup(&board);
}

static void test_wired_and(void) {
    TestBoard board;
    test_board_init(&board);
    PinNet *net = pin_net_list_get(board.nets, "INT");

    test_attach(net, board.a, "OUT", 0);
    test_attach(net, board.a, "OUT", 1);
    test_attach(net, board.b, "IN", 0);
    pin_net_list_realize(board.nets, &error_abort);

    qemu_set_irq(board.a->out[0], 1);
    qemu_set_irq(board.a->out[1], 1);
    g_assert_cmpint(board.b->in[0], ==, 1);
    qemu_set_irq(board.a->out[1], 0);
    g_assert_cmpint(board.b->in[0], ==, 0);
    qemu_set_irq(board.a->out[0], 0);
    qemu_set_irq(board.a->out[1], 1);
    g_assert_cmpint(board.b->in[0], ==, 0);
    qemu_set_irq(board.a->out[0], 1);
    g_assert_cmpint(board.b->in[0], ==, 1);
    test_board_cleanup(&board);
}

static void test_drive_strength(void) {
    TestBoard board;
    test_board_init(&board);
    PinNet *net = pin_net_list_get(board.nets, "KP_IN0");

    test_attach(net, board.a, "OUT", 0);
    test_attach(net, board.a, "OUT", 1);
    test_attach(net, board.b, "IN", 0);
    pin_net_list_realize(board.nets, &error_abort);

    qemu_set_irq(board.a->out[0], PIN_NET_WEAK_HIGH);
    g_assert_cmpint(board.b->in[0], ==, 1);
    qemu_set_irq(board.a->out[1], PIN_NET_LOW);
    g_assert_cmpint(board.b->in[0], ==, 0);
    qemu_set_irq(board.a->out[1], PIN_NET_RELEASED);
    g_assert_cmpint(board.b->in[0], ==, 1);
    qemu_set_irq(board.a->out[1], PIN_NET_LEAK_LOW);
    g_assert_cmpint(board.b->in[0], ==, 1);
    qemu_set_irq(board.a->out[1], PIN_NET_RELEASED);
    qemu_set_irq(board.a->out[0], PIN_NET_RELEASED);
    g_assert_cmpint(board.b->in[0], ==, 1);
    qemu_set_irq(board.a->out[1], PIN_NET_LEAK_LOW);
    g_assert_cmpint(board.b->in[0], ==, 0);
    test_board_cleanup(&board);
}

static void test_external_pull(void) {
    TestBoard board;
    test_board_init(&board);
    PinNet *net = pin_net_list_get(board.nets, "I2C_SDA");

    pin_net_pull(net, true);
    test_attach(net, board.a, "OUT", 0);
    test_attach(net, board.a, "OUT", 1);
    test_attach(net, board.b, "IN", 0);
    pin_net_list_realize(board.nets, &error_abort);
    g_assert_cmpint(board.b->in[0], ==, 1);

    qemu_set_irq(board.a->out[0], PIN_NET_WEAK_LOW);
    g_assert_cmpint(board.b->in[0], ==, 1);
    qemu_set_irq(board.a->out[1], PIN_NET_LOW);
    g_assert_cmpint(board.b->in[0], ==, 0);
    qemu_set_irq(board.a->out[1], PIN_NET_RELEASED);
    g_assert_cmpint(board.b->in[0], ==, 1);
    test_board_cleanup(&board);
}

static void test_pull_to_supply(void) {
    TestBoard board;
    test_board_init(&board);
    PinNet *supply = pin_net_list_get(board.nets, "DVDD");
    PinNet *net = pin_net_list_get(board.nets, "SCL");

    pin_net_pull_to(net, supply);
    test_attach(supply, board.a, "OUT", 0);
    test_attach(net, board.a, "OUT", 1);
    test_attach(net, board.b, "IN", 0);
    pin_net_list_realize(board.nets, &error_abort);

    qemu_set_irq(board.a->out[0], 1);
    g_assert_cmpint(board.b->in[0], ==, 1);
    qemu_set_irq(board.a->out[1], PIN_NET_LOW);
    g_assert_cmpint(board.b->in[0], ==, 0);
    qemu_set_irq(board.a->out[1], PIN_NET_RELEASED);
    g_assert_cmpint(board.b->in[0], ==, 1);
    qemu_set_irq(board.a->out[0], 0);
    g_assert_cmpint(board.b->in[0], ==, 0);
    test_board_cleanup(&board);
}

static void test_tie(void) {
    TestBoard board;
    test_board_init(&board);
    PinNet *gnd = pin_net_list_get(board.nets, "GND");
    PinNet *vcc = pin_net_list_get(board.nets, "VCC");

    pin_net_tie(gnd, false);
    pin_net_tie(vcc, true);
    test_attach(gnd, board.b, "IN", 0);
    test_attach(vcc, board.b, "IN", 1);
    pin_net_list_realize(board.nets, &error_abort);
    g_assert_cmpint(board.b->in[0], ==, 0);
    g_assert_cmpint(board.b->in[1], ==, 1);
    test_board_cleanup(&board);
}

static void test_bidirectional(void) {
    TestBoard board;
    test_board_init(&board);
    PinNet *net = pin_net_list_get(board.nets, "SDA");

    pin_net_pull(net, true);
    test_attach(net, board.a, "IO", 0);
    test_attach(net, board.b, "IO", 0);
    pin_net_list_realize(board.nets, &error_abort);
    g_assert_cmpint(board.a->io_in, ==, 1);

    qemu_set_irq(board.a->io_out, 1);
    qemu_set_irq(board.b->io_out, 0);
    g_assert_cmpint(board.a->io_in, ==, 0);
    g_assert_cmpint(board.b->io_in, ==, 0);
    qemu_set_irq(board.b->io_out, 1);
    g_assert_cmpint(board.a->io_in, ==, 1);
    test_board_cleanup(&board);
}

static void test_names(void) {
    TestBoard board;
    test_board_init(&board);
    PinNet *net = pin_net_list_get(board.nets, "USART1_RXD");
    PinNet *other = pin_net_list_get(board.nets, "BT_TX");
    Error *err = NULL;

    pin_net_list_add_name(board.nets, net, "BT_RX", &error_abort);
    g_assert(pin_net_list_get(board.nets, "BT_RX") == net);
    g_assert(pin_net_list_find(board.nets, "NONE") == NULL);
    g_assert_false(pin_net_list_add_name(board.nets, net, "BT_TX", &err));
    g_assert_nonnull(err);
    error_free(err);
    g_assert(pin_net_list_find(board.nets, "BT_TX") == other);
    test_board_cleanup(&board);
}

static void test_device_line(void) {
    TestBoard board;
    test_board_init(&board);
    DEVICE(board.a)->id = g_strdup("PMIC");

    PinNet *net = pin_net_list_get_line(board.nets, DEVICE(board.a), "OUT", 1, &error_abort);
    g_assert(pin_net_list_get_line(board.nets, DEVICE(board.a), "OUT", 1, &error_abort) == net);
    g_assert(pin_net_list_find(board.nets, "PMIC:OUT[1]") == net);
    test_attach(net, board.b, "IN", 0);
    pin_net_list_realize(board.nets, &error_abort);
    qemu_set_irq(board.a->out[1], 1);
    g_assert_cmpint(board.b->in[0], ==, 1);
    test_board_cleanup(&board);
}

static void test_errors(void) {
    TestBoard board;
    test_board_init(&board);
    PinNet *undriven = pin_net_list_get(board.nets, "UNDRIVEN");
    Error *err = NULL;

    g_assert_false(pin_net_attach(undriven, DEVICE(board.a), "NONE", 0, &err));
    error_free(err);
    err = NULL;

    test_attach(undriven, board.b, "IN", 0);
    g_assert_false(pin_net_list_realize(board.nets, &err));
    g_assert_nonnull(strstr(error_get_pretty(err), "UNDRIVEN"));
    error_free(err);
    test_board_cleanup(&board);

    test_board_init(&board);
    PinNet *tied = pin_net_list_get(board.nets, "TIED");
    err = NULL;
    pin_net_tie(tied, false);
    test_attach(tied, board.a, "OUT", 0);
    g_assert_false(pin_net_list_realize(board.nets, &err));
    g_assert_nonnull(strstr(error_get_pretty(err), "TIED"));
    error_free(err);
    test_board_cleanup(&board);
}

/* A closed key gives a released column the pull-up of its row; a column driven low pulls the row low. */
static void test_switch_pull(void) {
    TestBoard board;
    test_board_init(&board);
    PinNet *row = pin_net_list_get(board.nets, "ROW");
    PinNet *column = pin_net_list_get(board.nets, "COLUMN");
    PinSwitch *key = pin_switch_new(DEVICE(board.a), "SW0", "SW1");

    pin_net_pull(row, true);
    test_attach(row, board.a, "SW0", 0);
    test_attach(row, board.b, "IN", 0);
    test_attach(column, board.a, "SW1", 0);
    test_attach(column, board.a, "OUT", 0);
    test_attach(column, board.b, "IN", 1);
    pin_net_list_realize(board.nets, &error_abort);
    g_assert_cmpint(board.b->in[0], ==, 1);
    g_assert_cmpint(board.b->in[1], ==, -1);

    pin_switch_set_closed(key, true);
    g_assert_cmpint(board.b->in[1], ==, 1);
    qemu_set_irq(board.a->out[0], 0);
    g_assert_cmpint(board.b->in[0], ==, 0);
    pin_switch_set_closed(key, false);
    g_assert_cmpint(board.b->in[0], ==, 1);
    g_assert_cmpint(board.b->in[1], ==, 0);
    test_board_cleanup(&board);
}

/* A key to GND pulls its row low; the tie is not driven by the key. A switch line without a switch is attachable. */
static void test_switch_tie(void) {
    TestBoard board;
    test_board_init(&board);
    PinNet *gnd = pin_net_list_get(board.nets, "GND");
    PinNet *row = pin_net_list_get(board.nets, "ROW");
    PinSwitch *key = pin_switch_new(DEVICE(board.a), "SW0", "SW1");

    pin_net_tie(gnd, false);
    pin_net_pull(row, true);
    test_attach(gnd, board.a, "SW0", 0);
    test_attach(row, board.a, "SW1", 0);
    test_attach(row, board.a, "SW2", 0);
    test_attach(row, board.b, "IN", 0);
    pin_net_list_realize(board.nets, &error_abort);
    g_assert_cmpint(board.b->in[0], ==, 1);

    pin_switch_set_closed(key, true);
    g_assert_cmpint(board.b->in[0], ==, 0);
    pin_switch_set_closed(key, false);
    g_assert_cmpint(board.b->in[0], ==, 1);
    test_board_cleanup(&board);
}

int main(int argc, char **argv) {
    g_test_init(&argc, &argv, NULL);
    module_call_init(MODULE_INIT_QOM);
    object_property_add_new_container(object_property_add_new_container(object_get_root(), "machine"), "unattached");
    type_register_static(&test_pins_info);

    g_test_add_func("/pin-net/single-driver", test_single_driver);
    g_test_add_func("/pin-net/level-before-realize", test_level_before_realize);
    g_test_add_func("/pin-net/wired-and", test_wired_and);
    g_test_add_func("/pin-net/drive-strength", test_drive_strength);
    g_test_add_func("/pin-net/external-pull", test_external_pull);
    g_test_add_func("/pin-net/pull-to-supply", test_pull_to_supply);
    g_test_add_func("/pin-net/tie", test_tie);
    g_test_add_func("/pin-net/bidirectional", test_bidirectional);
    g_test_add_func("/pin-net/names", test_names);
    g_test_add_func("/pin-net/device-line", test_device_line);
    g_test_add_func("/pin-net/errors", test_errors);
    g_test_add_func("/pin-net/switch-pull", test_switch_pull);
    g_test_add_func("/pin-net/switch-tie", test_switch_tie);
    return g_test_run();
}
