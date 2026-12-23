/* SPDX-License-Identifier: GPL-2.0-or-later */
#include "qemu/osdep.h"

#include "hw/core/bus-port.h"
#include "hw/core/pin-group.h"
#include "hw/core/pinmux.h"
#include "hw/core/qdev-properties.h"
#include "qapi/error.h"
#include "qemu/module.h"

enum TestRole {
    ROLE_TXD,
    ROLE_RXD,
    ROLE_RTS,
    ROLE_CTS,
    ROLES_COUNT,
};

static const PinRole test_serial_roles[ROLES_COUNT] = {
    [ROLE_TXD] = { "TXD", ROLE_RXD, PIN_ROLE_OUTPUT, true },
    [ROLE_RXD] = { "RXD", ROLE_TXD, PIN_ROLE_INPUT, true },
    [ROLE_RTS] = { "RTS", ROLE_CTS, PIN_ROLE_OUTPUT, false, true },
    [ROLE_CTS] = { "CTS", ROLE_RTS, PIN_ROLE_INPUT, false },
};

static const PinProtocol test_serial = {
    .name = "test-serial",
    .roles = test_serial_roles,
    .roles_count = ROLES_COUNT,
};

#define TYPE_TEST_SERIAL_BUS "pin-group-test-bus"
#define TYPE_TEST_ENDPOINT "pin-group-test-endpoint"
#define TYPE_TEST_CONTROLLER "pin-group-test-controller"
#define TYPE_TEST_PERIPHERAL "pin-group-test-peripheral"
OBJECT_DECLARE_SIMPLE_TYPE(TestController, TEST_CONTROLLER)
OBJECT_DECLARE_SIMPLE_TYPE(TestPeripheral, TEST_PERIPHERAL)

struct TestController {
    DeviceState parent_obj;
    BusState bus;
    qemu_irq txd;
    qemu_irq rts;
};

struct TestPeripheral {
    DeviceState parent_obj;
    QDevBusPort port;
    qemu_irq tx;
    bool owns_binding;
    BusState *linked_bus;
    unsigned linked_flow;
    unsigned links;
};

static void test_controller_handle_input(void *_opaque, int _n, int _level) {
}

static void test_controller_init(Object *obj) {
    TestController *controller = TEST_CONTROLLER(obj);
    DeviceState *dev = DEVICE(obj);
    static const char *const lines[ROLES_COUNT] = { "TXD", "RXD", "RTS", "CTS" };

    qbus_init(&controller->bus, sizeof(controller->bus), TYPE_TEST_SERIAL_BUS, dev, "SERIAL");
    qdev_init_gpio_out_named(dev, &controller->txd, "TXD", 1);
    qdev_init_gpio_out_named(dev, &controller->rts, "RTS", 1);
    qdev_init_gpio_in_named(dev, test_controller_handle_input, "RXD", 1);
    qdev_init_gpio_in_named(dev, test_controller_handle_input, "CTS", 1);
    pin_group_add_bus(dev, "SERIAL", &test_serial, lines, &controller->bus);
}

static DeviceState *test_create_endpoint(QDevBusPort *_port, Error **_errp) {
    return qdev_new(TYPE_TEST_ENDPOINT);
}

static void test_peripheral_init(Object *obj) {
    TestPeripheral *peripheral = TEST_PERIPHERAL(obj);
    DeviceState *dev = DEVICE(obj);

    qdev_init_bus_port(dev, &peripheral->port, "HCI", TYPE_TEST_SERIAL_BUS, test_create_endpoint);
    qdev_init_gpio_out_named(dev, &peripheral->tx, "TX_HCI", 1);
    qdev_init_gpio_in_named(dev, test_controller_handle_input, "RX_HCI", 1);
}

static void test_peripheral_link(DeviceState *dev, BusState *bus, unsigned flow) {
    TestPeripheral *peripheral = TEST_PERIPHERAL(dev);

    peripheral->linked_bus = bus;
    peripheral->linked_flow = flow;
    peripheral->links++;
}

static void test_peripheral_realize(DeviceState *dev, Error **_errp) {
    static const char *const lines[ROLES_COUNT] = { "TX_HCI", "RX_HCI", NULL, NULL };

    if (TEST_PERIPHERAL(dev)->owns_binding) {
        pin_group_add_port_link(dev, "HCI", &test_serial, lines, "HCI", test_peripheral_link);
    } else {
        pin_group_add_port(dev, "HCI", &test_serial, lines, "HCI");
    }
}

static const Property test_peripheral_properties[] = {
    DEFINE_PROP_BOOL("owns-binding", TestPeripheral, owns_binding, false),
};

static void test_peripheral_class_init(ObjectClass *klass, const void *_data) {
    DeviceClass *dc = DEVICE_CLASS(klass);

    dc->realize = test_peripheral_realize;
    device_class_set_props(dc, test_peripheral_properties);
}

static void test_endpoint_class_init(ObjectClass *klass, const void *_data) {
    DEVICE_CLASS(klass)->bus_type = TYPE_TEST_SERIAL_BUS;
}

static const TypeInfo test_types[] = {
    {
        .name = TYPE_TEST_SERIAL_BUS,
        .parent = TYPE_BUS,
        .instance_size = sizeof(BusState),
    },
    {
        .name = TYPE_TEST_ENDPOINT,
        .parent = TYPE_DEVICE,
        .instance_size = sizeof(DeviceState),
        .class_init = test_endpoint_class_init,
    },
    {
        .name = TYPE_TEST_CONTROLLER,
        .parent = TYPE_DEVICE,
        .instance_size = sizeof(TestController),
        .instance_init = test_controller_init,
    },
    {
        .name = TYPE_TEST_PERIPHERAL,
        .parent = TYPE_DEVICE,
        .instance_size = sizeof(TestPeripheral),
        .instance_init = test_peripheral_init,
        .class_init = test_peripheral_class_init,
    },
};

typedef struct TestBoard TestBoard;

struct TestBoard {
    Object *owner;
    PinNetList *nets;
    TestController *usart0;
    TestController *usart1;
    TestPeripheral *bt;
};

static DeviceState *test_device_new(Object *owner, const char *name, const char *type, bool owns_binding) {
    DeviceState *dev = qdev_new(type);

    if (owns_binding)
        qdev_prop_set_bit(dev, "owns-binding", true);
    object_property_add_child(owner, name, OBJECT(dev));
    qdev_realize_and_unref(dev, NULL, &error_abort);
    return dev;
}

static void test_board_init_binding(TestBoard *board, bool owns_binding) {
    board->owner = object_property_add_new_container(object_get_root(), "board");
    board->nets = pin_net_list_new(board->owner, "nets");
    board->usart0 = TEST_CONTROLLER(test_device_new(board->owner, "USART0", TYPE_TEST_CONTROLLER, false));
    board->usart1 = TEST_CONTROLLER(test_device_new(board->owner, "USART1", TYPE_TEST_CONTROLLER, false));
    board->bt = TEST_PERIPHERAL(test_device_new(board->owner, "BT", TYPE_TEST_PERIPHERAL, owns_binding));
}

static void test_board_init(TestBoard *board) {
    test_board_init_binding(board, false);
}

static void test_board_cleanup(TestBoard *board) {
    object_unparent(OBJECT(board->bt));
    object_unparent(board->owner);
}

static void test_attach(TestBoard *board, const char *net_name, void *dev, const char *line) {
    PinNet *net = pin_net_list_get(board->nets, net_name);

    pin_net_attach(net, DEVICE(dev), line, 0, &error_abort);
}

static void test_realize(TestBoard *board) {
    pin_net_list_realize(board->nets, &error_abort);
    pin_groups_resolve(board->nets, &error_abort);
}

static void test_assert_link(TestBoard *board, TestController *controller, unsigned flow) {
    BusState *bus = controller ? &controller->bus : NULL;

    g_assert(board->bt->port.bus == bus);
    g_assert_cmpuint(board->bt->port.flow, ==, flow);
}

static void test_direct(void) {
    TestBoard board;
    test_board_init(&board);

    test_attach(&board, "BT_RX", board.usart1, "RXD");
    test_attach(&board, "BT_RX", board.bt, "TX_HCI");
    test_attach(&board, "BT_TX", board.usart1, "TXD");
    test_attach(&board, "BT_TX", board.bt, "RX_HCI");
    test_realize(&board);
    test_assert_link(&board, board.usart1, QDEV_BUS_PORT_FLOW_ALL);
    g_assert_true(pin_groups_bus_is_linked(&board.usart1->bus));
    g_assert_false(pin_groups_bus_is_linked(&board.usart0->bus));
    test_board_cleanup(&board);
}

static void test_one_direction(void) {
    TestBoard board;
    test_board_init(&board);

    test_attach(&board, "BT_RX", board.usart1, "RXD");
    test_attach(&board, "BT_RX", board.bt, "TX_HCI");
    test_realize(&board);
    test_assert_link(&board, board.usart1, QDEV_BUS_PORT_FLOW_TO_BUS);
    test_board_cleanup(&board);
}

enum TestAlt {
    ALT_GPIO = 0,
    ALT_USART0 = 1,
    ALT_USART1 = 3,
};

static void test_select(PinPad *pad, int input_alt, int output_alt) {
    PinPadSelection selection = {
        .input_alt = input_alt,
        .output_alt = output_alt,
        .output_enable = output_alt != PIN_PAD_NONE,
        .pull = PIN_PAD_PULL_NONE,
    };

    pin_pad_select(pad, &selection);
}

/*
 * Two pads can reach either controller: BT_TX carries the controller TXD,
 * BT_RX its RXD. The firmware moves both pads between the controllers.
 */
static void test_pinmux(void) {
    TestBoard board;
    test_board_init(&board);
    PinPad *tx_pad = pin_pad_new(board.owner, "IRDA_TX");
    PinPad *rx_pad = pin_pad_new(board.owner, "USART1_RXD");

    pin_pad_add_function(tx_pad, ALT_USART0, DEVICE(board.usart0), "TXD", 0, PIN_PAD_OUTPUT, -1, &error_abort);
    pin_pad_add_function(tx_pad, ALT_USART1, DEVICE(board.usart1), "TXD", 0, PIN_PAD_OUTPUT, -1, &error_abort);
    pin_pad_add_function(rx_pad, ALT_USART0, DEVICE(board.usart0), "RXD", 0, PIN_PAD_INPUT, 1, &error_abort);
    pin_pad_add_function(rx_pad, ALT_USART1, DEVICE(board.usart1), "RXD", 0, PIN_PAD_INPUT, 1, &error_abort);
    test_attach(&board, "BT_TX", tx_pad, PIN_PAD_LINE);
    test_attach(&board, "BT_TX", board.bt, "RX_HCI");
    test_attach(&board, "BT_RX", rx_pad, PIN_PAD_LINE);
    test_attach(&board, "BT_RX", board.bt, "TX_HCI");
    test_realize(&board);
    test_assert_link(&board, NULL, 0);

    test_select(tx_pad, PIN_PAD_NONE, ALT_USART1);
    test_assert_link(&board, board.usart1, QDEV_BUS_PORT_FLOW_TO_PORT);
    test_select(rx_pad, ALT_USART1, PIN_PAD_NONE);
    test_assert_link(&board, board.usart1, QDEV_BUS_PORT_FLOW_ALL);
    g_assert_nonnull(board.bt->port.endpoint);

    test_select(rx_pad, ALT_GPIO, PIN_PAD_NONE);
    test_assert_link(&board, board.usart1, QDEV_BUS_PORT_FLOW_TO_PORT);

    test_select(tx_pad, PIN_PAD_NONE, ALT_USART0);
    test_select(rx_pad, ALT_USART0, PIN_PAD_NONE);
    test_assert_link(&board, board.usart0, QDEV_BUS_PORT_FLOW_ALL);

    test_select(tx_pad, PIN_PAD_NONE, PIN_PAD_NONE);
    test_select(rx_pad, PIN_PAD_NONE, PIN_PAD_NONE);
    test_assert_link(&board, NULL, 0);
    g_assert_null(board.bt->port.endpoint);
    test_board_cleanup(&board);
}

static void test_split_controllers(void) {
    TestBoard board;
    test_board_init(&board);
    Error *err = NULL;

    test_attach(&board, "BT_RX", board.usart1, "RXD");
    test_attach(&board, "BT_RX", board.bt, "TX_HCI");
    test_attach(&board, "BT_TX", board.usart0, "TXD");
    test_attach(&board, "BT_TX", board.bt, "RX_HCI");
    pin_net_list_realize(board.nets, &error_abort);
    g_assert_false(pin_groups_resolve(board.nets, &err));
    g_assert_nonnull(strstr(error_get_pretty(err), "HCI"));
    error_free(err);
    test_board_cleanup(&board);
}

static void test_no_controller(void) {
    TestBoard board;
    test_board_init(&board);
    Error *err = NULL;

    test_attach(&board, "BT_RX", board.usart1, "TXD");
    test_attach(&board, "BT_RX", board.bt, "TX_HCI");
    pin_net_list_realize(board.nets, &error_abort);
    g_assert_false(pin_groups_resolve(board.nets, &err));
    error_free(err);
    test_board_cleanup(&board);
}

static void test_required_line(void) {
    static const char *const lines[ROLES_COUNT] = { "TX_HCI", "RX_HCI", "RTS_HCI", NULL };
    TestBoard board;
    test_board_init(&board);
    Error *err = NULL;
    qemu_irq rts;

    qdev_init_gpio_out_named(DEVICE(board.bt), &rts, "RTS_HCI", 1);
    pin_group_add_port(DEVICE(board.bt), "HCI_RTS", &test_serial, lines, "HCI");
    test_attach(&board, "BT_RX", board.usart1, "RXD");
    test_attach(&board, "BT_RX", board.bt, "TX_HCI");
    pin_net_list_realize(board.nets, &error_abort);
    g_assert_false(pin_groups_resolve(board.nets, &err));
    g_assert_nonnull(strstr(error_get_pretty(err), "RTS_HCI"));
    error_free(err);
    test_board_cleanup(&board);
}

/*
 * A port whose device owns its binding learns the controller its lines can
 * reach, with the directions the pads carry, and the resolver leaves the
 * port itself unbound.
 */
static void test_owned_binding(void) {
    TestBoard board;
    test_board_init_binding(&board, true);
    PinPad *rx_pad = pin_pad_new(board.owner, "USART1_RXD");

    pin_pad_add_function(rx_pad, ALT_USART1, DEVICE(board.usart1), "RXD", 0, PIN_PAD_INPUT, 1, &error_abort);
    test_attach(&board, "BT_RX", rx_pad, PIN_PAD_LINE);
    test_attach(&board, "BT_RX", board.bt, "TX_HCI");
    test_realize(&board);
    g_assert(board.bt->linked_bus == &board.usart1->bus);
    g_assert_cmpuint(board.bt->linked_flow, ==, 0);

    test_select(rx_pad, ALT_USART1, PIN_PAD_NONE);
    g_assert(board.bt->linked_bus == &board.usart1->bus);
    g_assert_cmpuint(board.bt->linked_flow, ==, QDEV_BUS_PORT_FLOW_TO_BUS);
    g_assert_cmpuint(board.bt->links, ==, 2);
    g_assert_null(board.bt->port.bus);
    test_board_cleanup(&board);
}

int main(int argc, char **argv) {
    g_test_init(&argc, &argv, NULL);
    module_call_init(MODULE_INIT_QOM);
    object_property_add_new_container(object_property_add_new_container(object_get_root(), "machine"), "unattached");
    type_register_static_array(test_types, ARRAY_SIZE(test_types));

    g_test_add_func("/pin-group/direct", test_direct);
    g_test_add_func("/pin-group/one-direction", test_one_direction);
    g_test_add_func("/pin-group/pinmux", test_pinmux);
    g_test_add_func("/pin-group/split-controllers", test_split_controllers);
    g_test_add_func("/pin-group/no-controller", test_no_controller);
    g_test_add_func("/pin-group/required-line", test_required_line);
    g_test_add_func("/pin-group/owned-binding", test_owned_binding);
    return g_test_run();
}
