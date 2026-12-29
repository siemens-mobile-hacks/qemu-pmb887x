/* SPDX-License-Identifier: GPL-2.0-or-later */
#include "qemu/osdep.h"

#include "migration/vmstate.h"
#include "hw/core/irq.h"
#include "hw/core/qdev-properties.h"
#include "hw/power/power-pin.h"
#include "qapi/error.h"
#include "qemu/module.h"

#define TYPE_TEST_CHIP "power-pin-test-chip"
OBJECT_DECLARE_SIMPLE_TYPE(TestChip, TEST_CHIP)

const VMStateInfo vmstate_info_uint8;

struct TestChip {
    DeviceState parent_obj;
    PowerOutput vout;
    PowerInput vdd;
    qemu_irq out;
    int in;
    unsigned vdd_changes;
};

typedef struct TestBoard TestBoard;

struct TestBoard {
    Object *owner;
    PinNetList *nets;
    TestChip *pmic;
    TestChip *chip;
};

static const PowerInputSpec test_vdd = {
    .name = "VDD",
    .min_mv = 1700,
    .max_mv = 1900,
    .absolute_max_mv = 2500,
};

static void test_chip_vdd_changed(PowerInput *input) {
    container_of(input, TestChip, vdd)->vdd_changes++;
}

static void test_chip_handle_in(void *opaque, int _n, int level) {
    TEST_CHIP(opaque)->in = level;
}

static void test_chip_init(Object *obj) {
    TestChip *chip = TEST_CHIP(obj);
    DeviceState *dev = DEVICE(obj);

    power_output_init(&chip->vout, dev, "VOUT", 0);
    power_input_init(&chip->vdd, dev, &test_vdd, test_chip_vdd_changed);
    qdev_init_gpio_out_named(dev, &chip->out, "OUT", 1);
    qdev_init_gpio_in_named(dev, test_chip_handle_in, "IN", 1);
    chip->in = -1;
}

static const TypeInfo test_chip_info = {
    .name = TYPE_TEST_CHIP,
    .parent = TYPE_DEVICE,
    .instance_size = sizeof(TestChip),
    .instance_init = test_chip_init,
};

static TestChip *test_chip_new(void) {
    DeviceState *dev = qdev_new(TYPE_TEST_CHIP);
    qdev_realize(dev, NULL, &error_abort);
    return TEST_CHIP(dev);
}

static void test_board_init(TestBoard *board) {
    board->owner = object_new(TYPE_CONTAINER);
    board->nets = pin_net_list_new(board->owner, "nets");
    board->pmic = test_chip_new();
    board->chip = test_chip_new();
}

static void test_board_cleanup(TestBoard *board) {
    object_unref(board->owner);
    object_unref(OBJECT(board->pmic));
    object_unref(OBJECT(board->chip));
}

static void test_attach(TestBoard *board, const char *net, void *dev, const char *line) {
    pin_net_attach(pin_net_list_get(board->nets, net), DEVICE(dev), line, 0, &error_abort);
}

static void assert_realize_fails(TestBoard *board, const char *message) {
    Error *err = NULL;
    g_assert_false(pin_net_list_realize(board->nets, &err));
    g_assert_nonnull(strstr(error_get_pretty(err), message));
    error_free(err);
}

static void test_limits(void) {
    static const struct {
        uint32_t millivolts;
        bool is_on;
    } steps[] = {
        { 1800, true }, { 1699, false }, { 1700, true }, { 0, false }, { 2500, true }, { 0, false },
        { 2501, false }, { 0, false }, { 1800, false },
    };
    TestBoard board;
    test_board_init(&board);
    test_attach(&board, "1V8", board.pmic, "VOUT");
    test_attach(&board, "1V8", board.chip, "VDD");
    pin_net_list_realize(board.nets, &error_abort);
    g_assert_false(power_input_is_on(&board.chip->vdd));

    for (size_t i = 0; i < ARRAY_SIZE(steps); i++) {
        power_output_set(&board.pmic->vout, steps[i].millivolts);
        g_assert_cmpint(power_input_is_on(&board.chip->vdd), ==, steps[i].is_on);
    }
    g_assert_cmpint(board.chip->vdd_changes, ==, 6);
    g_assert_cmpint(board.chip->vdd.state, ==, POWER_INPUT_BURNT);
    test_board_cleanup(&board);
}

static void test_voltage_before_realize(void) {
    TestBoard board;
    test_board_init(&board);
    test_attach(&board, "1V8", board.chip, "VDD");
    test_attach(&board, "1V8", board.pmic, "VOUT");
    power_output_set(&board.pmic->vout, 1800);
    g_assert_false(power_input_is_on(&board.chip->vdd));
    pin_net_list_realize(board.nets, &error_abort);
    g_assert_true(power_input_is_on(&board.chip->vdd));
    test_board_cleanup(&board);
}

/* A GPIO input and a pull-up to the supply see the voltage as a level. */
static void test_logic_level(void) {
    TestBoard board;
    test_board_init(&board);
    test_attach(&board, "1V8", board.pmic, "VOUT");
    test_attach(&board, "1V8", board.pmic, "IN");
    pin_net_pull_to(pin_net_list_get(board.nets, "SCL"), pin_net_list_get(board.nets, "1V8"));
    test_attach(&board, "SCL", board.chip, "IN");
    pin_net_list_realize(board.nets, &error_abort);
    g_assert_cmpint(board.pmic->in, ==, 0);

    power_output_set(&board.pmic->vout, 1800);
    g_assert_cmpint(board.pmic->in, ==, 1);
    g_assert_cmpint(board.chip->in, ==, 1);
    power_output_set(&board.pmic->vout, 0);
    g_assert_cmpint(board.pmic->in, ==, 0);
    g_assert_cmpint(board.chip->in, ==, 0);
    test_board_cleanup(&board);
}

static void test_net_errors(void) {
    TestBoard board;
    test_board_init(&board);
    test_attach(&board, "CIF_PD", board.pmic, "OUT");
    test_attach(&board, "CIF_PD", board.chip, "VDD");
    assert_realize_fails(&board, "'CIF_PD' supplies a chip but has no supply source");
    test_board_cleanup(&board);

    Error *err = NULL;
    test_board_init(&board);
    test_attach(&board, "1V8", board.pmic, "VOUT");
    g_assert_false(pin_net_attach(pin_net_list_get(board.nets, "1V8"), DEVICE(board.chip), "VOUT", 0, &err));
    g_assert_nonnull(strstr(error_get_pretty(err), "more than one supply source"));
    error_free(err);
    test_board_cleanup(&board);

    test_board_init(&board);
    test_attach(&board, "GND", board.pmic, "VOUT");
    pin_net_tie(pin_net_list_get(board.nets, "GND"), false);
    assert_realize_fails(&board, "'GND' is tied to GND");
    test_board_cleanup(&board);
}

static void test_analog_voltage(void) {
    TestChip *pmic = test_chip_new();
    power_output_set(&pmic->vout, 2900);
    AnalogLoad load = analog_wire_get_load(pmic->vout.wire, NULL);
    g_assert_cmpfloat_with_epsilon(load.current / load.conductance, 2.9, 1e-6);
    object_unref(OBJECT(pmic));
}

static void test_regulator_attach(TestBoard *board, DeviceState *dev) {
    qdev_realize(dev, NULL, &error_abort);
    test_attach(board, "VBAT", board->pmic, "VOUT");
    test_attach(board, "EN", board->pmic, "OUT");
    test_attach(board, "VBAT", dev, "VIN");
    test_attach(board, "EN", dev, "EN");
    test_attach(board, "1V8", dev, "VOUT");
    test_attach(board, "1V8", board->chip, "VDD");
    pin_net_list_realize(board->nets, &error_abort);
}

static void test_ldo(void) {
    TestBoard board;
    test_board_init(&board);
    DeviceState *ldo = qdev_new("ldo");
    qdev_prop_set_uint32(ldo, "voltage", 1800);
    qdev_prop_set_uint32(ldo, "voltage-high", 2500);
    test_regulator_attach(&board, ldo);

    power_output_set(&board.pmic->vout, 4000);
    g_assert_cmpuint(pin_supply_get(board.chip->vdd.supply), ==, 0);
    qemu_set_irq(board.pmic->out, 1);
    g_assert_cmpuint(pin_supply_get(board.chip->vdd.supply), ==, 1800);
    qemu_set_irq(qdev_get_gpio_in_named(ldo, "VSEL", 0), 1);
    g_assert_cmpuint(pin_supply_get(board.chip->vdd.supply), ==, 2500);
    power_output_set(&board.pmic->vout, 1500);
    g_assert_cmpuint(pin_supply_get(board.chip->vdd.supply), ==, 1500);
    power_output_set(&board.pmic->vout, 4000);
    qemu_set_irq(board.pmic->out, 0);
    g_assert_cmpuint(pin_supply_get(board.chip->vdd.supply), ==, 0);
    test_board_cleanup(&board);
    object_unref(OBJECT(ldo));
}

static void test_active_low_switch(void) {
    TestBoard board;
    test_board_init(&board);
    DeviceState *power_switch = qdev_new("power-switch");
    qdev_prop_set_bit(power_switch, "active-low", true);
    test_regulator_attach(&board, power_switch);

    power_output_set(&board.pmic->vout, 1800);
    qemu_set_irq(board.pmic->out, 1);
    g_assert_cmpuint(pin_supply_get(board.chip->vdd.supply), ==, 0);
    qemu_set_irq(board.pmic->out, 0);
    g_assert_cmpuint(pin_supply_get(board.chip->vdd.supply), ==, 1800);
    test_board_cleanup(&board);
    object_unref(OBJECT(power_switch));
}

int main(int argc, char **argv) {
    g_test_init(&argc, &argv, NULL);
    module_call_init(MODULE_INIT_QOM);
    type_register_static(&test_chip_info);
    object_property_add_new_container(object_property_add_new_container(object_get_root(), "machine"), "unattached");
    g_test_add_func("/power-pin/limits", test_limits);
    g_test_add_func("/power-pin/voltage-before-realize", test_voltage_before_realize);
    g_test_add_func("/power-pin/logic-level", test_logic_level);
    g_test_add_func("/power-pin/net-errors", test_net_errors);
    g_test_add_func("/power-pin/analog-voltage", test_analog_voltage);
    g_test_add_func("/power-pin/ldo", test_ldo);
    g_test_add_func("/power-pin/active-low-switch", test_active_low_switch);
    return g_test_run();
}
