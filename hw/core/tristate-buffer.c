/* SPDX-License-Identifier: GPL-2.0-or-later */
#include "qemu/osdep.h"

#include "hw/core/irq.h"
#include "hw/core/pin-group.h"
#include "hw/core/qdev.h"
#include "hw/power/power-pin.h"
#include "qemu/module.h"

#define TYPE_TRISTATE_BUFFER "tristate-buffer"
OBJECT_DECLARE_SIMPLE_TYPE(TristateBuffer, TRISTATE_BUFFER)

struct TristateBuffer {
    DeviceState parent_obj;
    PowerInput vcc;
    bool is_output_enabled;
    bool a;
    qemu_irq y;
    PinBuffer *buffer;
};

static void tristate_buffer_update(TristateBuffer *s) {
    bool is_open = power_input_is_on(&s->vcc) && s->is_output_enabled;

    pin_buffer_set_open(s->buffer, is_open);
    if (is_open) {
        qemu_set_irq(s->y, s->a);
    } else {
        qemu_set_irq(s->y, PIN_NET_RELEASED);
    }
}

static const PowerInputSpec tristate_buffer_vcc = {
    .name = "VCC",
};

static void tristate_buffer_handle_vcc(PowerInput *input) {
    tristate_buffer_update(container_of(input, TristateBuffer, vcc));
}

static void tristate_buffer_set_oe(void *opaque, int _n, int level) {
    TristateBuffer *s = opaque;

    s->is_output_enabled = level;
    tristate_buffer_update(s);
}

static void tristate_buffer_set_noe(void *opaque, int _n, int level) {
    TristateBuffer *s = opaque;

    s->is_output_enabled = !level;
    tristate_buffer_update(s);
}

static void tristate_buffer_set_a(void *opaque, int _n, int level) {
    TristateBuffer *s = opaque;

    s->a = level;
    tristate_buffer_update(s);
}

static void tristate_buffer_init(Object *obj) {
    TristateBuffer *s = TRISTATE_BUFFER(obj);

    power_input_init(&s->vcc, DEVICE(obj), &tristate_buffer_vcc, tristate_buffer_handle_vcc);
    qdev_init_gpio_in_named(DEVICE(obj), tristate_buffer_set_noe, "NOE", 1);
    qdev_init_gpio_in_named(DEVICE(obj), tristate_buffer_set_oe, "OE", 1);
    qdev_init_gpio_in_named(DEVICE(obj), tristate_buffer_set_a, "A", 1);
    qdev_init_gpio_out_named(DEVICE(obj), &s->y, "Y", 1);
    s->buffer = pin_buffer_new(DEVICE(obj), "A", "Y");
}

static const TypeInfo tristate_buffer_info = {
    .name = TYPE_TRISTATE_BUFFER,
    .parent = TYPE_DEVICE,
    .instance_size = sizeof(TristateBuffer),
    .instance_init = tristate_buffer_init,
};

static void tristate_buffer_register_types(void) {
    type_register_static(&tristate_buffer_info);
}

type_init(tristate_buffer_register_types)
