/* SPDX-License-Identifier: GPL-2.0-or-later */
#include "qemu/osdep.h"

#include "hw/core/irq.h"
#include "hw/core/pin-net.h"
#include "hw/core/qdev.h"
#include "qemu/module.h"

#define TYPE_TRISTATE_BUFFER "tristate-buffer"
OBJECT_DECLARE_SIMPLE_TYPE(TristateBuffer, TRISTATE_BUFFER)

struct TristateBuffer {
    DeviceState parent_obj;
    bool is_powered;
    bool is_output_enabled;
    bool a;
    qemu_irq y;
};

static void tristate_buffer_update(TristateBuffer *s) {
    if (s->is_powered && s->is_output_enabled) {
        qemu_set_irq(s->y, s->a);
    } else {
        qemu_set_irq(s->y, PIN_NET_RELEASED);
    }
}

static void tristate_buffer_set_vcc(void *opaque, int _n, int level) {
    TristateBuffer *s = opaque;

    s->is_powered = level;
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

    s->is_powered = true;
    qdev_init_gpio_in_named(DEVICE(obj), tristate_buffer_set_vcc, "VCC", 1);
    qdev_init_gpio_in_named(DEVICE(obj), tristate_buffer_set_noe, "NOE", 1);
    qdev_init_gpio_in_named(DEVICE(obj), tristate_buffer_set_a, "A", 1);
    qdev_init_gpio_out_named(DEVICE(obj), &s->y, "Y", 1);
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
