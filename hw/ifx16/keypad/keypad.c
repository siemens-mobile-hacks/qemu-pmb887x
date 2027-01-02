/* SPDX-License-Identifier: GPL-2.0-or-later */
#include "qemu/osdep.h"
#include "hw/core/irq.h"
#include "hw/ifx16/mod.h"
#include "migration/vmstate.h"
#include "regs.h"

#define TYPE_PMB7850_KEYPAD "pmb7850-keypad"
OBJECT_DECLARE_SIMPLE_TYPE(Pmb7850Keypad, PMB7850_KEYPAD)

#define KEYPAD_INPUTS 4
#define KEYPAD_OUTPUTS 6
#define KEYPAD_RELEASED MAKE_64BIT_MASK(0, KEYPAD_INPUTS)

typedef struct KeypadInput {
    Pmb7850Keypad *keypad;
    int index;
} KeypadInput;

struct Pmb7850Keypad {
    Ifx16Module parent_obj;

    KeypadInput inputs[KEYPAD_INPUTS];
    qemu_irq outputs[KEYPAD_OUTPUTS];
    qemu_irq irq;
    uint8_t levels;
};

/* Measured: only the first pressed and the last released line request, a further pressed line does not. */
static void keypad_handle_input(void *opaque, int _n, int level) {
    KeypadInput *input = opaque;
    Pmb7850Keypad *p = input->keypad;
    bool was_released = p->levels == KEYPAD_RELEASED;

    p->levels = deposit32(p->levels, input->index, 1, level != 0);
    if (was_released != (p->levels == KEYPAD_RELEASED))
        qemu_irq_pulse(p->irq);
}

static void keypad_set_outputs(Pmb7850Keypad *p, uint32_t value) {
    for (int i = 0; i < KEYPAD_OUTPUTS; i++)
        qemu_set_irq(p->outputs[i], extract32(value, KEYPAD_KBDOUT_KYOUT_SHIFT + i, 1));
}

static uint32_t keypad_read(Ifx16Module *module, uint32_t offset) {
    Pmb7850Keypad *p = PMB7850_KEYPAD(module);

    switch (offset) {
        case KEYPAD_KBDINP:
            return p->levels << KEYPAD_KBDINP_KYIN_SHIFT;
    }
    return 0;
}

static void keypad_write(Ifx16Module *module, uint32_t offset, uint32_t value) {
    switch (offset) {
        case KEYPAD_KBDOUT:
            keypad_set_outputs(PMB7850_KEYPAD(module), value);
            break;
    }
}

static void keypad_reset_hold(Object *obj, ResetType _type) {
    keypad_set_outputs(PMB7850_KEYPAD(obj), 0);
}

static void keypad_init(Object *obj) {
    Pmb7850Keypad *p = PMB7850_KEYPAD(obj);
    DeviceState *dev = DEVICE(obj);

    p->levels = KEYPAD_RELEASED;
    qdev_init_gpio_out_named(dev, &p->irq, "irq", 1);
    for (int i = 0; i < KEYPAD_INPUTS; i++) {
        g_autofree char *name = g_strdup_printf("IN%d", i);

        p->inputs[i] = (KeypadInput) { p, i };
        qdev_init_gpio_in_named_with_opaque(dev, keypad_handle_input, &p->inputs[i], name, 1);
    }
    for (int i = 0; i < KEYPAD_OUTPUTS; i++) {
        g_autofree char *name = g_strdup_printf("OUT%d", i);

        qdev_init_gpio_out_named(dev, &p->outputs[i], name, 1);
    }
}

static const VMStateDescription vmstate_keypad = {
    .name = TYPE_PMB7850_KEYPAD,
    .version_id = 1,
    .minimum_version_id = 1,
    .fields = (const VMStateField[]) {
        VMSTATE_UINT8(levels, Pmb7850Keypad),
        VMSTATE_END_OF_LIST()
    }
};

static void keypad_class_init(ObjectClass *oc, const void *_data) {
    Ifx16ModuleClass *mc = IFX16_MODULE_CLASS(oc);

    mc->regs = &c166_keypad_debug_regs;
    mc->read = keypad_read;
    mc->write = keypad_write;
    RESETTABLE_CLASS(oc)->phases.hold = keypad_reset_hold;
    DEVICE_CLASS(oc)->vmsd = &vmstate_keypad;
}

static const TypeInfo keypad_type = {
    .name = TYPE_PMB7850_KEYPAD,
    .parent = TYPE_IFX16_MODULE,
    .instance_size = sizeof(Pmb7850Keypad),
    .instance_init = keypad_init,
    .class_init = keypad_class_init,
};

static void keypad_register_types(void) {
    type_register_static(&keypad_type);
}

type_init(keypad_register_types)
