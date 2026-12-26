/* SPDX-License-Identifier: GPL-2.0-or-later */
#include "qemu/osdep.h"
#include "hw/core/irq.h"
#include "hw/ifx16/mod.h"
#include "qemu/module.h"
#include "regs.h"

#define TYPE_C166_SCU "c166-scu"
OBJECT_DECLARE_SIMPLE_TYPE(C166Scu, C166_SCU)

#define SCU_IRQ_COUNT 8

/* Only the reset pin is modelled, the registers read as zero. */
struct C166Scu {
    Ifx16Module parent_obj;

    qemu_irq irqs[SCU_IRQ_COUNT];
    qemu_irq reset_request;
};

static uint32_t scu_read(Ifx16Module *_module, uint32_t _offset) {
    return 0;
}

static void scu_write(Ifx16Module *_module, uint32_t _offset, uint32_t _value) {
}

static void scu_handle_reset_pin(void *opaque, int _n, int level) {
    C166Scu *p = opaque;

    qemu_set_irq(p->reset_request, level);
}

static void scu_init(Object *obj) {
    C166Scu *p = C166_SCU(obj);
    DeviceState *dev = DEVICE(obj);

    qdev_init_gpio_out_named(dev, p->irqs, "irq", SCU_IRQ_COUNT);
    qdev_init_gpio_in_named(dev, scu_handle_reset_pin, "RESET", 1);
    qdev_init_gpio_out_named(dev, &p->reset_request, "RESET_REQUEST", 1);
}

static void scu_class_init(ObjectClass *oc, const void *_data) {
    Ifx16ModuleClass *mc = IFX16_MODULE_CLASS(oc);

    mc->regs = &c166_scu_debug_regs;
    mc->read = scu_read;
    mc->write = scu_write;
}

static const TypeInfo scu_type = {
    .name = TYPE_C166_SCU,
    .parent = TYPE_IFX16_MODULE,
    .instance_size = sizeof(C166Scu),
    .instance_init = scu_init,
    .class_init = scu_class_init,
};

static void scu_register_types(void) {
    type_register_static(&scu_type);
}

type_init(scu_register_types)
