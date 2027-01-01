/* SPDX-License-Identifier: GPL-2.0-or-later */
#include "qemu/osdep.h"
#include "hw/core/pin-net.h"
#include "hw/core/qdev-properties.h"
#include "qapi/error.h"
#include "qemu/module.h"
#include "qom/object.h"
#include "ui/input.h"

#define TYPE_KEY_MATRIX "key-matrix"
#define KEY_MATRIX_LINES 32

OBJECT_DECLARE_SIMPLE_TYPE(KeyMatrixState, KEY_MATRIX)

struct KeyMatrixState {
    DeviceState parent_obj;

    uint32_t *key_codes;
    uint32_t key_codes_count;
    uint32_t *key_rows;
    uint32_t key_rows_count;
    uint32_t *key_columns;
    uint32_t key_columns_count;

    PinSwitch **keys;
    QemuInputHandlerState *input;
};

static void key_matrix_handle_event(DeviceState *dev, QemuConsole *_src, QemuInputEvent *evt) {
    KeyMatrixState *s = KEY_MATRIX(dev);
    int qcode = qemu_input_linux_to_qcode(evt->key.key);

    for (uint32_t i = 0; i < s->key_codes_count; i++) {
        if (s->key_codes[i] == qcode)
            pin_switch_set_closed(s->keys[i], evt->key.down);
    }
}

static const QemuInputHandler key_matrix_input_handler = {
    .name = "Key matrix",
    .mask = INPUT_EVENT_MASK_KEY,
    .event = key_matrix_handle_event,
    .shared = true,
};

static bool key_matrix_validate(KeyMatrixState *s, Error **errp) {
    if (s->key_rows_count != s->key_codes_count || s->key_columns_count != s->key_codes_count) {
        error_setg(errp, "key-matrix: key-codes, key-rows and key-columns differ in length");
        return false;
    }
    for (uint32_t i = 0; i < s->key_codes_count; i++) {
        if (s->key_rows[i] >= KEY_MATRIX_LINES || s->key_columns[i] >= KEY_MATRIX_LINES) {
            error_setg(errp, "key-matrix: key %u is outside the matrix", i);
            return false;
        }
    }
    return true;
}

static void key_matrix_realize(DeviceState *dev, Error **errp) {
    KeyMatrixState *s = KEY_MATRIX(dev);

    if (!key_matrix_validate(s, errp))
        return;
    s->keys = g_new(PinSwitch *, s->key_codes_count);
    for (uint32_t i = 0; i < s->key_codes_count; i++) {
        g_autofree char *column = g_strdup_printf("IN%u", s->key_columns[i]);
        g_autofree char *row = g_strdup_printf("OUT%u", s->key_rows[i]);

        s->keys[i] = pin_switch_new(dev, column, row);
    }
    s->input = qemu_input_handler_register(dev, &key_matrix_input_handler);
}

static void key_matrix_unrealize(DeviceState *dev) {
    KeyMatrixState *s = KEY_MATRIX(dev);

    qemu_input_handler_unregister(s->input);
    g_free(s->keys);
}

static void key_matrix_init(Object *obj) {
    pin_switch_init_lines(DEVICE(obj), "IN", KEY_MATRIX_LINES);
    pin_switch_init_lines(DEVICE(obj), "OUT", KEY_MATRIX_LINES);
}

static const Property key_matrix_properties[] = {
    DEFINE_PROP_ARRAY("key-codes", KeyMatrixState, key_codes_count, key_codes, qdev_prop_uint32, uint32_t),
    DEFINE_PROP_ARRAY("key-rows", KeyMatrixState, key_rows_count, key_rows, qdev_prop_uint32, uint32_t),
    DEFINE_PROP_ARRAY("key-columns", KeyMatrixState, key_columns_count, key_columns, qdev_prop_uint32, uint32_t),
};

static void key_matrix_class_init(ObjectClass *klass, const void *_data) {
    DeviceClass *dc = DEVICE_CLASS(klass);

    dc->realize = key_matrix_realize;
    dc->unrealize = key_matrix_unrealize;
    device_class_set_props(dc, key_matrix_properties);
}

static const TypeInfo key_matrix_info = {
    .name = TYPE_KEY_MATRIX,
    .parent = TYPE_DEVICE,
    .instance_size = sizeof(KeyMatrixState),
    .instance_init = key_matrix_init,
    .class_init = key_matrix_class_init,
};

static void key_matrix_register_types(void) {
    type_register_static(&key_matrix_info);
}

type_init(key_matrix_register_types)
