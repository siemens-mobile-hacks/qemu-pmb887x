/* SPDX-License-Identifier: GPL-2.0-or-later */
#include "qemu/osdep.h"
#include "hw/core/irq.h"
#include "hw/ifx16/mod.h"
#include "migration/vmstate.h"
#include "qemu/bitops.h"
#include "regs.h"

#define TYPE_C166_INTR_EXT "c166-intr-ext"
OBJECT_DECLARE_SIMPLE_TYPE(C166IntrExt, C166_INTR_EXT)

#define INTR_EXT_LINE_COUNT 4

struct C166IntrExt {
    Ifx16Module parent_obj;

    qemu_irq dsp_requests[INTR_EXT_LINE_COUNT];
    qemu_irq irqs[INTR_EXT_LINE_COUNT];
    uint16_t int_ack;
};

static uint32_t intr_ext_read(Ifx16Module *module, uint32_t offset) {
    C166IntrExt *p = C166_INTR_EXT(module);

    switch (offset) {
        case INTR_EXT_MCU_DSP_INT_ACK:
            return p->int_ack;
    }
    return 0;
}

static void intr_ext_write_int_ack(C166IntrExt *p, uint16_t value) {
    p->int_ack = value;
    for (int i = 0; i < INTR_EXT_LINE_COUNT; i++)
        qemu_set_irq(p->dsp_requests[i], extract32(value, INTR_EXT_MCU_DSP_INT_ACK_MCU_TO_DSP_IRQ_SHIFT + i, 1));
}

static void intr_ext_write(Ifx16Module *module, uint32_t offset, uint32_t value) {
    switch (offset) {
        case INTR_EXT_MCU_DSP_INT_ACK:
            intr_ext_write_int_ack(C166_INTR_EXT(module), value);
            break;
    }
}

static void intr_ext_forward_request(void *opaque, int index, int level) {
    C166IntrExt *p = opaque;

    qemu_set_irq(p->irqs[index], level);
}

static void intr_ext_reset_hold(Object *obj, ResetType _type) {
    C166_INTR_EXT(obj)->int_ack = 0;
}

static void intr_ext_init(Object *obj) {
    C166IntrExt *p = C166_INTR_EXT(obj);
    DeviceState *dev = DEVICE(obj);

    qdev_init_gpio_in_named(dev, intr_ext_forward_request, "FROM_DSP", INTR_EXT_LINE_COUNT);
    qdev_init_gpio_out_named(dev, p->dsp_requests, "TO_DSP", INTR_EXT_LINE_COUNT);
    qdev_init_gpio_out_named(dev, p->irqs, "irq", INTR_EXT_LINE_COUNT);
}

static const VMStateDescription vmstate_intr_ext = {
    .name = TYPE_C166_INTR_EXT,
    .version_id = 1,
    .minimum_version_id = 1,
    .fields = (const VMStateField[]) {
        VMSTATE_UINT16(int_ack, C166IntrExt),
        VMSTATE_END_OF_LIST()
    }
};

static void intr_ext_class_init(ObjectClass *oc, const void *_data) {
    Ifx16ModuleClass *mc = IFX16_MODULE_CLASS(oc);

    mc->regs = &c166_intr_ext_debug_regs;
    mc->read = intr_ext_read;
    mc->write = intr_ext_write;
    RESETTABLE_CLASS(oc)->phases.hold = intr_ext_reset_hold;
    DEVICE_CLASS(oc)->vmsd = &vmstate_intr_ext;
}

static const TypeInfo intr_ext_type = {
    .name = TYPE_C166_INTR_EXT,
    .parent = TYPE_IFX16_MODULE,
    .instance_size = sizeof(C166IntrExt),
    .instance_init = intr_ext_init,
    .class_init = intr_ext_class_init,
};

static void intr_ext_register_types(void) {
    type_register_static(&intr_ext_type);
}

type_init(intr_ext_register_types)
