/* SPDX-License-Identifier: GPL-2.0-or-later */
#include "qemu/osdep.h"

#include "hw/core/irq.h"
#include "hw/core/pin-net.h"
#include "hw/core/qdev.h"
#include "qemu/module.h"

#define TYPE_AND_GATE "and-gate"
OBJECT_DECLARE_SIMPLE_TYPE(AndGate, AND_GATE)

struct AndGate {
    DeviceState parent_obj;
    bool a;
    bool b;
    qemu_irq y;
};

static void and_gate_set_a(void *opaque, int _n, int level) {
    AndGate *s = opaque;

    s->a = level;
    qemu_set_irq(s->y, s->a && s->b);
}

static void and_gate_set_b(void *opaque, int _n, int level) {
    AndGate *s = opaque;

    s->b = level;
    qemu_set_irq(s->y, s->a && s->b);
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
