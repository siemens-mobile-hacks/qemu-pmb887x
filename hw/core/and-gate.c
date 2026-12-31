/* SPDX-License-Identifier: GPL-2.0-or-later */
#include "qemu/osdep.h"

#include "hw/core/irq.h"
#include "hw/core/pin-net.h"
#include "hw/core/qdev.h"
#include "hw/power/power-pin.h"
#include "qemu/module.h"

#define TYPE_AND_GATE "and-gate"
OBJECT_DECLARE_SIMPLE_TYPE(AndGate, AND_GATE)

struct AndGate {
    DeviceState parent_obj;
    PowerInput vcc;
    bool a;
    bool b;
    qemu_irq y;
};

static const PowerInputSpec and_gate_vcc = {
    .name = "VCC",
};

static void and_gate_update(AndGate *s) {
    qemu_set_irq(s->y, power_input_is_on(&s->vcc) ? s->a && s->b : PIN_NET_RELEASED);
}

static void and_gate_handle_vcc(PowerInput *input) {
    and_gate_update(AND_GATE(input->dev));
}

static void and_gate_set_a(void *opaque, int _n, int level) {
    AndGate *s = opaque;

    s->a = level;
    and_gate_update(s);
}

static void and_gate_set_b(void *opaque, int _n, int level) {
    AndGate *s = opaque;

    s->b = level;
    and_gate_update(s);
}

static bool and_gate_get_output(PinLogic *logic, const char *_line, PinLogicGetInput *get_input, void *opaque) {
    bool a = get_input(DEVICE(logic), "A", opaque);
    bool b = get_input(DEVICE(logic), "B", opaque);

    return a && b;
}

static void and_gate_init(Object *obj) {
    AndGate *s = AND_GATE(obj);

    s->a = true;
    s->b = true;
    power_input_init(&s->vcc, DEVICE(obj), &and_gate_vcc, and_gate_handle_vcc);
    qdev_init_gpio_in_named(DEVICE(obj), and_gate_set_a, "A", 1);
    qdev_init_gpio_in_named(DEVICE(obj), and_gate_set_b, "B", 1);
    qdev_init_gpio_out_named(DEVICE(obj), &s->y, "Y", 1);
}

static void and_gate_class_init(ObjectClass *klass, const void *_data) {
    PIN_LOGIC_CLASS(klass)->get_output = and_gate_get_output;
}

static const TypeInfo and_gate_info = {
    .name = TYPE_AND_GATE,
    .parent = TYPE_DEVICE,
    .instance_size = sizeof(AndGate),
    .instance_init = and_gate_init,
    .class_init = and_gate_class_init,
    .interfaces = (const InterfaceInfo[]) {
        { TYPE_PIN_LOGIC },
        { }
    },
};

static void and_gate_register_types(void) {
    type_register_static(&and_gate_info);
}

type_init(and_gate_register_types)
