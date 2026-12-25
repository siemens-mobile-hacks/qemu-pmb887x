/* SPDX-License-Identifier: GPL-2.0-or-later */
#include "qemu/osdep.h"
#include "chardev/char-fe.h"
#include "hw/core/irq.h"
#include "hw/core/qdev-properties-system.h"
#include "hw/ifx16/mod.h"
#include "migration/vmstate.h"
#include "regs.h"

#define TYPE_C166_ASC0 "c166-asc0"
OBJECT_DECLARE_SIMPLE_TYPE(C166Asc0, C166_ASC0)

struct C166Asc0 {
    Ifx16Module parent_obj;

    CharFrontend chr;
    qemu_irq irq;
    uint16_t tbuf;
};

static uint32_t asc0_read(Ifx16Module *module, uint32_t offset) {
    return offset == ASC0_TBUF ? C166_ASC0(module)->tbuf : 0;
}

static void asc0_write(Ifx16Module *module, uint32_t offset, uint32_t value) {
    C166Asc0 *p = C166_ASC0(module);
    uint8_t character = value;

    if (offset != ASC0_TBUF)
        return;
    p->tbuf = value & ASC0_TBUF_TD_VALUE;
    qemu_chr_fe_write_all(&p->chr, &character, 1);
    qemu_irq_pulse(p->irq);
}

static Ifx16Window asc0_get_window(uint32_t _offset) {
    return (Ifx16Window) { g_strdup("c166-asc0.tbuf"), 2 };
}

static void asc0_reset_hold(Object *obj, ResetType _type) {
    C166_ASC0(obj)->tbuf = 0;
}

static void asc0_init(Object *obj) {
    qdev_init_gpio_out_named(DEVICE(obj), &C166_ASC0(obj)->irq, "irq", 1);
}

static const VMStateDescription vmstate_asc0 = {
    .name = TYPE_C166_ASC0,
    .version_id = 1,
    .minimum_version_id = 1,
    .fields = (const VMStateField[]) {
        VMSTATE_UINT16(tbuf, C166Asc0),
        VMSTATE_END_OF_LIST()
    }
};

static const Property asc0_properties[] = {
    DEFINE_PROP_CHR("chardev", C166Asc0, chr),
};

static void asc0_class_init(ObjectClass *oc, const void *_data) {
    Ifx16ModuleClass *mc = IFX16_MODULE_CLASS(oc);

    mc->regs = &c166_asc0_debug_regs;
    mc->read = asc0_read;
    mc->write = asc0_write;
    mc->get_window = asc0_get_window;
    RESETTABLE_CLASS(oc)->phases.hold = asc0_reset_hold;
    DEVICE_CLASS(oc)->vmsd = &vmstate_asc0;
    device_class_set_props(DEVICE_CLASS(oc), asc0_properties);
}

static const TypeInfo asc0_type = {
    .name = TYPE_C166_ASC0,
    .parent = TYPE_IFX16_MODULE,
    .instance_size = sizeof(C166Asc0),
    .instance_init = asc0_init,
    .class_init = asc0_class_init,
};

static void asc0_register_types(void) {
    type_register_static(&asc0_type);
}

type_init(asc0_register_types)
