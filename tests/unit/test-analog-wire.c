/* SPDX-License-Identifier: GPL-2.0-or-later */
#include "qemu/osdep.h"

#include "migration/vmstate.h"
#include "hw/analog/analog-wire.h"
#include "hw/core/pin-group.h"
#include "qapi/error.h"
#include "qemu/module.h"

#define TYPE_TEST_OWNER "analog-test-owner"
#define TYPE_TEST_RESISTOR "analog-test-resistor"
OBJECT_DECLARE_SIMPLE_TYPE(TestOwner, TEST_OWNER)
OBJECT_DECLARE_SIMPLE_TYPE(TestResistor, TEST_RESISTOR)

const VMStateInfo vmstate_info_uint8;

struct TestOwner {
    DeviceState parent_obj;
    AnalogWire *supply;
    AnalogWire *middle;
    AnalogWire *input;
};

struct TestResistor {
    DeviceState parent_obj;
    AnalogPort a;
    AnalogPort b;
    double ohms;
};

static void test_owner_init(Object *obj) {
    TestOwner *owner = TEST_OWNER(obj);
    owner->supply = analog_wire_init(DEVICE(obj), "supply");
    owner->middle = analog_wire_init(DEVICE(obj), "middle");
    owner->input = analog_wire_init(DEVICE(obj), "input");
}

static AnalogLoad test_resistor_get_load_a(AnalogPort *port) {
    TestResistor *resistor = container_of(port, TestResistor, a);
    return analog_port_get_load_through(&resistor->b, resistor->ohms);
}

static AnalogLoad test_resistor_get_load_b(AnalogPort *port) {
    TestResistor *resistor = container_of(port, TestResistor, b);
    return analog_port_get_load_through(&resistor->a, resistor->ohms);
}

static void test_resistor_init(Object *obj) {
    TestResistor *resistor = TEST_RESISTOR(obj);
    analog_port_init(&resistor->a, DEVICE(obj), "A", test_resistor_get_load_a);
    analog_port_init(&resistor->b, DEVICE(obj), "B", test_resistor_get_load_b);
}

static const TypeInfo test_types[] = {
    {
        .name = TYPE_TEST_OWNER,
        .parent = TYPE_DEVICE,
        .instance_size = sizeof(TestOwner),
        .instance_init = test_owner_init,
    },
    {
        .name = TYPE_TEST_RESISTOR,
        .parent = TYPE_DEVICE,
        .instance_size = sizeof(TestResistor),
        .instance_init = test_resistor_init,
    },
};

static TestOwner *create_owner(void) {
    DeviceState *dev = qdev_new(TYPE_TEST_OWNER);
    qdev_realize(dev, NULL, &error_abort);
    return TEST_OWNER(dev);
}

static bool create_resistor(double ohms, AnalogWire *a, AnalogWire *b, DeviceState **dev, Error **errp) {
    *dev = qdev_new(TYPE_TEST_RESISTOR);
    TEST_RESISTOR(*dev)->ohms = ohms;
    if (a)
        qdev_bus_port_bind(*dev, "A", BUS(a), &error_abort);
    if (b)
        qdev_bus_port_bind(*dev, "B", BUS(b), &error_abort);
    return qdev_realize(*dev, NULL, errp);
}

static DeviceState *attach_resistor(double ohms, AnalogWire *a, AnalogWire *b) {
    DeviceState *dev;
    create_resistor(ohms, a, b, &dev, &error_abort);
    return dev;
}

static void destroy_device(DeviceState *dev) {
    if (dev->realized)
        qdev_unrealize(dev);
    object_unref(OBJECT(dev));
}

static void assert_wire(AnalogWire *wire, double ohms, double volts) {
    AnalogLoad load = analog_wire_get_load(wire, NULL);
    g_assert_cmpfloat_with_epsilon(1.0 / load.conductance, ohms, ohms * 1e-6);
    g_assert_cmpfloat_with_epsilon(load.current / load.conductance, volts, 1e-6);
}

static void test_floating_wire(void) {
    TestOwner *owner = create_owner();
    DeviceState *dangling = attach_resistor(1000, owner->input, owner->middle);
    AnalogLoad load = analog_wire_get_load(owner->input, NULL);
    g_assert_cmpfloat(load.conductance, ==, 0);
    g_assert_cmpfloat(load.current, ==, 0);

    destroy_device(dangling);
    destroy_device(DEVICE(owner));
}

static void test_parallel_to_ground(void) {
    TestOwner *owner = create_owner();
    DeviceState *first = attach_resistor(15000, owner->input, NULL);
    DeviceState *second = attach_resistor(30000, owner->input, NULL);
    assert_wire(owner->input, 10000, 0);

    destroy_device(second);
    assert_wire(owner->input, 15000, 0);
    destroy_device(first);
    destroy_device(DEVICE(owner));
}

static void test_divider_chain(void) {
    TestOwner *owner = create_owner();
    analog_wire_set_source(owner->supply, 4.0, 1000);
    DeviceState *top = attach_resistor(2000, owner->supply, owner->middle);
    DeviceState *bottom = attach_resistor(3000, owner->middle, NULL);
    DeviceState *series = attach_resistor(500, owner->input, owner->middle);
    assert_wire(owner->middle, 1500, 2.0);
    assert_wire(owner->input, 2000, 2.0);

    qdev_bus_port_bind(top, "A", NULL, &error_abort);
    assert_wire(owner->middle, 1200, 0);
    destroy_device(series);
    destroy_device(bottom);
    destroy_device(top);
    destroy_device(DEVICE(owner));
}

static void test_loop_is_rejected(void) {
    TestOwner *owner = create_owner();
    DeviceState *first = attach_resistor(1000, owner->input, owner->middle);
    DeviceState *second;
    Error *err = NULL;
    g_assert_false(create_resistor(1000, owner->middle, owner->input, &second, &err));
    g_assert_nonnull(err);
    error_free(err);

    destroy_device(second);
    destroy_device(first);
    destroy_device(DEVICE(owner));
}

static void attach_line(PinNetList *nets, const char *net, DeviceState *dev, const char *line) {
    pin_net_attach(pin_net_list_get(nets, net), dev, line, 0, &error_abort);
}

static bool resolve_nets(PinNetList *nets, Error **errp) {
    pin_net_list_realize(nets, &error_abort);
    return pin_groups_resolve(nets, errp);
}

static void test_pins(void) {
    TestOwner *owner = create_owner();
    PinNetList *nets = pin_net_list_new(OBJECT(owner), "nets");
    analog_wire_set_source(owner->supply, 4.0, 1000);
    DeviceState *top = attach_resistor(2000, NULL, NULL);
    DeviceState *bottom = attach_resistor(3000, NULL, NULL);
    attach_line(nets, "VSUPPLY", DEVICE(owner), "supply");
    attach_line(nets, "VSUPPLY", top, "A");
    attach_line(nets, "M_1", DEVICE(owner), "input");
    attach_line(nets, "M_1", top, "B");
    attach_line(nets, "M_1", bottom, "A");

    g_assert_true(resolve_nets(nets, &error_abort));
    assert_wire(owner->input, 1500, 2.0);
    destroy_device(bottom);
    destroy_device(top);
    destroy_device(DEVICE(owner));
}

static void test_net_without_wire(void) {
    TestOwner *owner = create_owner();
    PinNetList *nets = pin_net_list_new(OBJECT(owner), "nets");
    DeviceState *first = attach_resistor(1000, NULL, NULL);
    DeviceState *second = attach_resistor(1000, NULL, NULL);
    Error *err = NULL;
    attach_line(nets, "MIDDLE", first, "A");
    attach_line(nets, "MIDDLE", second, "A");

    g_assert_false(resolve_nets(nets, &err));
    g_assert_nonnull(strstr(error_get_pretty(err), "no single analog controller"));
    error_free(err);
    destroy_device(second);
    destroy_device(first);
    destroy_device(DEVICE(owner));
}

static void test_net_with_two_wires(void) {
    TestOwner *owner = create_owner();
    PinNetList *nets = pin_net_list_new(OBJECT(owner), "nets");
    DeviceState *resistor = attach_resistor(1000, NULL, NULL);
    Error *err = NULL;
    attach_line(nets, "M_0", DEVICE(owner), "supply");
    attach_line(nets, "M_0", DEVICE(owner), "input");
    attach_line(nets, "M_0", resistor, "A");

    g_assert_false(resolve_nets(nets, &err));
    g_assert_nonnull(strstr(error_get_pretty(err), "no single analog controller"));
    error_free(err);
    destroy_device(resistor);
    destroy_device(DEVICE(owner));
}

static void test_loop_through_pins(void) {
    TestOwner *owner = create_owner();
    PinNetList *nets = pin_net_list_new(OBJECT(owner), "nets");
    DeviceState *resistors[2];
    Error *err = NULL;
    attach_line(nets, "M_0", DEVICE(owner), "input");
    attach_line(nets, "M_1", DEVICE(owner), "middle");
    for (int i = 0; i < ARRAY_SIZE(resistors); i++) {
        resistors[i] = attach_resistor(1000, NULL, NULL);
        attach_line(nets, "M_0", resistors[i], "A");
        attach_line(nets, "M_1", resistors[i], "B");
    }

    g_assert_false(resolve_nets(nets, &err));
    g_assert_nonnull(strstr(error_get_pretty(err), "resistor loop"));
    error_free(err);
    for (int i = 0; i < ARRAY_SIZE(resistors); i++)
        destroy_device(resistors[i]);
    destroy_device(DEVICE(owner));
}

int main(int argc, char **argv) {
    g_test_init(&argc, &argv, NULL);
    module_call_init(MODULE_INIT_QOM);
    type_register_static_array(test_types, ARRAY_SIZE(test_types));
    object_property_add_new_container(object_property_add_new_container(object_get_root(), "machine"), "unattached");
    g_test_add_func("/analog-wire/floating", test_floating_wire);
    g_test_add_func("/analog-wire/parallel", test_parallel_to_ground);
    g_test_add_func("/analog-wire/divider-chain", test_divider_chain);
    g_test_add_func("/analog-wire/loop", test_loop_is_rejected);
    g_test_add_func("/analog-wire/pins", test_pins);
    g_test_add_func("/analog-wire/net-without-wire", test_net_without_wire);
    g_test_add_func("/analog-wire/net-with-two-wires", test_net_with_two_wires);
    g_test_add_func("/analog-wire/loop-through-pins", test_loop_through_pins);
    return g_test_run();
}
