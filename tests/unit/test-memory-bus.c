/* SPDX-License-Identifier: GPL-2.0-or-later */
#include "qemu/osdep.h"
#include "qemu-main.h"

#include "hw/core/irq.h"
#include "hw/core/memory-bus.h"
#include "qapi/error.h"
#include "qemu/module.h"
#include "system/system.h"

int (*qemu_main)(void);

#define TYPE_TEST_CONTROLLER "memory-bus-test-controller"
OBJECT_DECLARE_SIMPLE_TYPE(TestController, TEST_CONTROLLER)

#define TYPE_TEST_SELECTING_CONTROLLER "memory-bus-test-selecting-controller"
#define TYPE_TEST_SELECTLESS_CONTROLLER "memory-bus-test-selectless-controller"
#define TYPE_TEST_WIDE_CONTROLLER "memory-bus-test-wide-controller"

#define TYPE_TEST_CHIP "memory-bus-test-chip"
OBJECT_DECLARE_SIMPLE_TYPE(TestChip, TEST_CHIP)

#define TYPE_TEST_WIDE_CHIP "memory-bus-test-wide-chip"

#define DATA_LINES 16
#define WIDE_DATA_LINES 32
#define SELECT_LINES 2
#define CONTROLLER_ADDRESS_LINES 2
#define CHIP_ADDRESS_LINES 3
#define CHIP_SIZE (2 << CHIP_ADDRESS_LINES)

static const char *const data_lines[WIDE_DATA_LINES] = {
    "D0", "D1", "D2", "D3", "D4", "D5", "D6", "D7",
    "D8", "D9", "D10", "D11", "D12", "D13", "D14", "D15",
    "D16", "D17", "D18", "D19", "D20", "D21", "D22", "D23",
    "D24", "D25", "D26", "D27", "D28", "D29", "D30", "D31",
};
static const char *const address_lines[CHIP_ADDRESS_LINES] = { "A0", "A1", "A2" };
static const char *const select_lines[SELECT_LINES] = { "CS0", "CS1" };

struct TestController {
    DeviceState parent_obj;
    MemoryBus *bus;
    qemu_irq lines[WIDE_DATA_LINES + CONTROLLER_ADDRESS_LINES + SELECT_LINES + 2];
    qemu_irq gpio;
    MemoryBusWindow windows[SELECT_LINES];
    int updates;
};

struct TestChip {
    DeviceState parent_obj;
    MemoryRegion region;
    MemoryBusPort port;
    uint16_t words[CHIP_SIZE / sizeof(uint16_t)];
};

static void test_controller_set_window(DeviceState *dev, int select, const MemoryBusWindow *window) {
    TestController *controller = TEST_CONTROLLER(dev);

    controller->windows[select] = *window;
    controller->updates++;
}

static void test_controller_init(Object *obj) {
    TestController *controller = TEST_CONTROLLER(obj);
    DeviceState *dev = DEVICE(obj);
    int data_lines_count = object_dynamic_cast(obj, TYPE_TEST_WIDE_CONTROLLER) ? WIDE_DATA_LINES : DATA_LINES;
    const MemoryBusPins pins = {
        .write_enable = "WR",
        .output_enable = "RD",
        .data_lines = data_lines,
        .data_lines_count = data_lines_count,
        .address_lines = address_lines,
        .address_lines_count = CONTROLLER_ADDRESS_LINES,
    };
    qemu_irq *line = controller->lines;

    for (int i = 0; i < data_lines_count; i++)
        qdev_init_gpio_out_named(dev, line++, data_lines[i], 1);
    for (int i = 0; i < CONTROLLER_ADDRESS_LINES; i++)
        qdev_init_gpio_out_named(dev, line++, address_lines[i], 1);
    for (int i = 0; i < SELECT_LINES; i++)
        qdev_init_gpio_out_named(dev, line++, select_lines[i], 1);
    qdev_init_gpio_out_named(dev, line++, "WR", 1);
    qdev_init_gpio_out_named(dev, line++, "RD", 1);
    qdev_init_gpio_out_named(dev, &controller->gpio, "GPIO", 1);
    controller->bus = memory_bus_new(dev, "MEMORY", &pins);
}

static void test_selecting_controller_init(Object *obj) {
    memory_bus_set_select_lines(TEST_CONTROLLER(obj)->bus, select_lines, SELECT_LINES, test_controller_set_window);
}

static void test_selectless_controller_init(Object *obj) {
    memory_bus_map_device(TEST_CONTROLLER(obj)->bus, test_controller_set_window);
}

static uint64_t test_chip_read(void *opaque, hwaddr offset, unsigned _size) {
    return TEST_CHIP(opaque)->words[offset / sizeof(uint16_t)];
}

static void test_chip_write(void *opaque, hwaddr offset, uint64_t value, unsigned _size) {
    TEST_CHIP(opaque)->words[offset / sizeof(uint16_t)] = value;
}

static const MemoryRegionOps test_chip_ops = {
    .read = test_chip_read,
    .write = test_chip_write,
    .endianness = DEVICE_LITTLE_ENDIAN,
};

static void test_chip_init(Object *obj) {
    TestChip *chip = TEST_CHIP(obj);
    const MemoryBusPins pins = {
        .select = "CE",
        .write_enable = "WE",
        .output_enable = "OE",
        .data_lines = data_lines,
        .data_lines_count = object_dynamic_cast(obj, TYPE_TEST_WIDE_CHIP) ? WIDE_DATA_LINES : DATA_LINES,
        .address_lines = address_lines,
        .address_lines_count = CHIP_ADDRESS_LINES,
    };

    memory_region_init_io(&chip->region, obj, &test_chip_ops, obj, "chip", CHIP_SIZE);
    memory_bus_port_init(&chip->port, DEVICE(obj), "BUS", &chip->region, &pins);
}

static const TypeInfo test_types[] = {
    {
        .name = TYPE_TEST_CONTROLLER,
        .parent = TYPE_DEVICE,
        .instance_size = sizeof(TestController),
        .instance_init = test_controller_init,
    },
    {
        .name = TYPE_TEST_SELECTING_CONTROLLER,
        .parent = TYPE_TEST_CONTROLLER,
        .instance_init = test_selecting_controller_init,
    },
    {
        .name = TYPE_TEST_SELECTLESS_CONTROLLER,
        .parent = TYPE_TEST_CONTROLLER,
        .instance_init = test_selectless_controller_init,
    },
    {
        .name = TYPE_TEST_WIDE_CONTROLLER,
        .parent = TYPE_TEST_SELECTING_CONTROLLER,
    },
    {
        .name = TYPE_TEST_CHIP,
        .parent = TYPE_DEVICE,
        .instance_size = sizeof(TestChip),
        .instance_init = test_chip_init,
    },
    {
        .name = TYPE_TEST_WIDE_CHIP,
        .parent = TYPE_TEST_CHIP,
    },
};

typedef struct TestBoard TestBoard;

struct TestBoard {
    Object *owner;
    PinNetList *nets;
    TestController *controller;
    TestChip *chips[2];
    DeviceState *gate;
};

static DeviceState *test_device_new(TestBoard *board, const char *name, const char *type) {
    DeviceState *dev = qdev_new(type);

    object_property_add_child(board->owner, name, OBJECT(dev));
    qdev_realize_and_unref(dev, NULL, &error_abort);
    return dev;
}

static void test_attach(TestBoard *board, const char *net, void *dev, const char *line) {
    pin_net_attach(pin_net_list_get(board->nets, net), DEVICE(dev), line, 0, &error_abort);
}

static void test_board_init_with(TestBoard *board, const char *controller_type) {
    static const char *const other_lines[] = { "CS0", "CS1", "WR", "RD", "GPIO" };

    *board = (TestBoard) { };
    board->owner = object_property_add_new_container(object_get_root(), "board");
    board->nets = pin_net_list_new(board->owner, "nets");
    board->controller = TEST_CONTROLLER(test_device_new(board, "controller", controller_type));
    for (int i = 0; i < DATA_LINES; i++)
        test_attach(board, data_lines[i], board->controller, data_lines[i]);
    for (int i = 0; i < CONTROLLER_ADDRESS_LINES; i++)
        test_attach(board, address_lines[i], board->controller, address_lines[i]);
    for (int i = 0; i < ARRAY_SIZE(other_lines); i++)
        test_attach(board, other_lines[i], board->controller, other_lines[i]);
}

static void test_board_init(TestBoard *board) {
    test_board_init_with(board, TYPE_TEST_SELECTING_CONTROLLER);
}

static TestChip *test_board_add_chip_with(TestBoard *board, int index, const char *type, const char *select) {
    g_autofree char *name = g_strdup_printf("chip%d", index);
    TestChip *chip = TEST_CHIP(test_device_new(board, name, type));

    board->chips[index] = chip;
    for (int i = 0; i < DATA_LINES; i++)
        test_attach(board, data_lines[i], chip, data_lines[i]);
    test_attach(board, "WR", chip, "WE");
    test_attach(board, "RD", chip, "OE");
    test_attach(board, select, chip, "CE");
    return chip;
}

static TestChip *test_board_add_chip(TestBoard *board, int index, const char *select) {
    return test_board_add_chip_with(board, index, TYPE_TEST_CHIP, select);
}

static void test_board_wire_address(TestBoard *board, TestChip *chip, const char *a2) {
    test_attach(board, "A0", chip, "A0");
    test_attach(board, "A1", chip, "A1");
    test_attach(board, a2, chip, "A2");
}

static void test_board_add_gate(TestBoard *board, const char *a, const char *b) {
    board->gate = test_device_new(board, "gate", "and-gate");
    test_attach(board, a, board->gate, "A");
    test_attach(board, b, board->gate, "B");
    test_attach(board, "Y", board->gate, "Y");
}

static bool test_board_resolve(TestBoard *board, Error **errp) {
    pin_net_list_realize(board->nets, &error_abort);
    pin_groups_resolve(board->nets, &error_abort);
    return memory_bus_resolve(board->controller->bus, board->nets, errp);
}

static void test_board_expect_error(TestBoard *board, const char *text) {
    Error *err = NULL;

    g_assert_false(test_board_resolve(board, &err));
    g_assert_nonnull(strstr(error_get_pretty(err), text));
    error_free(err);
}

static void test_board_cleanup(TestBoard *board) {
    for (int i = 0; i < ARRAY_SIZE(board->chips); i++) {
        if (board->chips[i])
            object_unparent(OBJECT(board->chips[i]));
    }
    object_unparent(board->owner);
}

static void test_assert_window(TestBoard *board, int select, TestChip *chip, hwaddr offset) {
    const MemoryBusWindow *window = &board->controller->windows[select];

    g_assert(window->region == (chip ? &chip->region : NULL));
    g_assert_cmpuint(window->offset, ==, offset);
    g_assert_cmpuint(window->size, ==, chip ? CHIP_SIZE / 2 : 0);
}

static void test_gate(void) {
    TestBoard board;
    test_board_init(&board);
    test_board_add_gate(&board, "CS0", "CS1");
    TestChip *chip = test_board_add_chip(&board, 0, "Y");
    test_board_wire_address(&board, chip, "CS0");

    test_board_resolve(&board, &error_abort);
    test_assert_window(&board, 0, chip, 0);
    test_assert_window(&board, 1, chip, CHIP_SIZE / 2);
    test_board_cleanup(&board);
}

static void test_bank_switch(void) {
    TestBoard board;
    test_board_init(&board);
    TestChip *chip = test_board_add_chip(&board, 0, "CS0");
    test_board_wire_address(&board, chip, "GPIO");
    qemu_set_irq(board.controller->gpio, 0);

    test_board_resolve(&board, &error_abort);
    test_assert_window(&board, 0, chip, 0);
    test_assert_window(&board, 1, NULL, 0);
    g_assert_cmpuint(board.controller->updates, ==, SELECT_LINES);

    qemu_set_irq(board.controller->gpio, 1);
    test_assert_window(&board, 0, chip, CHIP_SIZE / 2);
    g_assert_cmpuint(board.controller->updates, ==, SELECT_LINES + 1);

    qemu_set_irq(board.controller->gpio, 0);
    test_assert_window(&board, 0, chip, 0);
    test_board_cleanup(&board);
}

/* The gate output does not move when the GPIO does, because CS0 idles low here. */
static void test_gated_select(void) {
    TestBoard board;
    test_board_init(&board);
    test_board_add_gate(&board, "CS0", "GPIO");
    TestChip *chip = test_board_add_chip(&board, 0, "Y");
    test_board_wire_address(&board, chip, "CS0");
    qemu_set_irq(qdev_get_gpio_in_named(board.gate, "A", 0), 0);
    qemu_set_irq(board.controller->gpio, 1);

    test_board_resolve(&board, &error_abort);
    test_assert_window(&board, 0, chip, 0);
    test_assert_window(&board, 1, NULL, 0);

    qemu_set_irq(board.controller->gpio, 0);
    test_assert_window(&board, 0, chip, 0);
    test_assert_window(&board, 1, chip, CHIP_SIZE / 2);
    test_board_cleanup(&board);
}

static void test_selectless(void) {
    TestBoard board;
    test_board_init_with(&board, TYPE_TEST_SELECTLESS_CONTROLLER);
    TestChip *chip = test_board_add_chip(&board, 0, "GPIO");
    test_board_wire_address(&board, chip, "GND");
    pin_net_tie(pin_net_list_get(board.nets, "GND"), false);
    qemu_set_irq(board.controller->gpio, 0);

    test_board_resolve(&board, &error_abort);
    test_assert_window(&board, 0, chip, 0);

    qemu_set_irq(board.controller->gpio, 1);
    test_assert_window(&board, 0, NULL, 0);
    g_assert_cmpuint(board.controller->updates, ==, 2);
    test_board_cleanup(&board);
}

static void test_cycles(void) {
    TestBoard board;
    test_board_init_with(&board, TYPE_TEST_CONTROLLER);
    TestChip *chip = test_board_add_chip(&board, 0, "GND");
    MemoryBus *bus = board.controller->bus;
    test_board_wire_address(&board, chip, "GND");
    pin_net_tie(pin_net_list_get(board.nets, "GND"), false);
    test_board_resolve(&board, &error_abort);

    memory_bus_write(bus, 1, 0x1111);
    memory_bus_write(bus, 2, 0x2222);
    g_assert_cmphex(chip->words[1], ==, 0x1111);
    g_assert_cmphex(chip->words[2], ==, 0x2222);

    chip->words[3] = 0x3333;
    g_assert_cmphex(memory_bus_read(bus, 3), ==, 0x3333);
    test_board_cleanup(&board);
}

static void test_two_chips(void) {
    TestBoard board;
    test_board_init(&board);
    for (int i = 0; i < ARRAY_SIZE(board.chips); i++)
        test_board_wire_address(&board, test_board_add_chip(&board, i, "CS1"), "CS0");

    test_board_expect_error(&board, "CS1 selects both");
    test_board_cleanup(&board);
}

static void test_missing_address(void) {
    TestBoard board;
    test_board_init(&board);
    TestChip *chip = test_board_add_chip(&board, 0, "CS0");
    test_attach(&board, "A0", chip, "A0");
    test_attach(&board, "A1", chip, "A1");

    test_board_expect_error(&board, "'A2' is not connected");
    test_board_cleanup(&board);
}

static void test_address_order(void) {
    TestBoard board;
    test_board_init(&board);
    TestChip *chip = test_board_add_chip(&board, 0, "CS0");
    test_attach(&board, "A0", chip, "A0");
    test_attach(&board, "CS1", chip, "A1");
    test_attach(&board, "A1", chip, "A2");

    test_board_expect_error(&board, "'A2' is wired out of order to 'A1'");
    test_board_cleanup(&board);
}

static void test_board_add_wide_chip(TestBoard *board, const char *type) {
    TestChip *chip = test_board_add_chip_with(board, 0, type, "CS0");

    for (int i = DATA_LINES; i < WIDE_DATA_LINES; i++)
        test_attach(board, data_lines[i], board->controller, data_lines[i]);
    test_board_wire_address(board, chip, "CS1");
}

static void test_wide(void) {
    TestBoard board;
    test_board_init_with(&board, TYPE_TEST_WIDE_CONTROLLER);
    test_board_add_wide_chip(&board, TYPE_TEST_WIDE_CHIP);
    for (int i = DATA_LINES; i < WIDE_DATA_LINES; i++)
        test_attach(&board, data_lines[i], board.chips[0], data_lines[i]);

    test_board_resolve(&board, &error_abort);
    g_assert(board.controller->windows[0].region == &board.chips[0]->region);
    test_board_cleanup(&board);
}

static void test_narrow_chip_on_wide_bus(void) {
    TestBoard board;
    test_board_init_with(&board, TYPE_TEST_WIDE_CONTROLLER);
    test_board_add_wide_chip(&board, TYPE_TEST_CHIP);

    test_board_resolve(&board, &error_abort);
    g_assert(board.controller->windows[0].region == &board.chips[0]->region);
    test_board_cleanup(&board);
}

static void test_swapped_upper_data(void) {
    TestBoard board;
    Error *err = NULL;
    test_board_init_with(&board, TYPE_TEST_WIDE_CONTROLLER);
    test_board_add_wide_chip(&board, TYPE_TEST_WIDE_CHIP);
    for (int i = DATA_LINES; i < WIDE_DATA_LINES; i++)
        test_attach(&board, data_lines[i ^ 1], board.chips[0], data_lines[i]);

    pin_net_list_realize(board.nets, &error_abort);
    g_assert_false(pin_groups_resolve(board.nets, &err));
    g_assert_nonnull(strstr(error_get_pretty(err), "reaches no single"));
    error_free(err);
    test_board_cleanup(&board);
}

int main(int argc, char **argv) {
    g_test_init(&argc, &argv, NULL);
    g_auto(GStrv) args = g_strsplit("test-memory-bus -machine none -display none -nodefaults -S", " ", -1);
    qemu_init(g_strv_length(args), args);
    type_register_static_array(test_types, ARRAY_SIZE(test_types));

    g_test_add_func("/memory-bus/gate", test_gate);
    g_test_add_func("/memory-bus/bank-switch", test_bank_switch);
    g_test_add_func("/memory-bus/gated-select", test_gated_select);
    g_test_add_func("/memory-bus/selectless", test_selectless);
    g_test_add_func("/memory-bus/cycles", test_cycles);
    g_test_add_func("/memory-bus/two-chips", test_two_chips);
    g_test_add_func("/memory-bus/missing-address", test_missing_address);
    g_test_add_func("/memory-bus/address-order", test_address_order);
    g_test_add_func("/memory-bus/wide", test_wide);
    g_test_add_func("/memory-bus/narrow-chip-on-wide-bus", test_narrow_chip_on_wide_bus);
    g_test_add_func("/memory-bus/swapped-upper-data", test_swapped_upper_data);
    return g_test_run();
}
