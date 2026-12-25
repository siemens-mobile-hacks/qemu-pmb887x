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

enum Asc0Irq {
    ASC0_IRQ_TX,
    ASC0_IRQ_RX,
    ASC0_IRQ_ERR,
    ASC0_IRQ_TB,
    ASC0_IRQ_ABSTART,
    ASC0_IRQ_ABDET,
    ASC0_IRQ_CTS,
    ASC0_IRQ_TMO,
    ASC0_IRQ_AS,
    ASC0_IRQ_COUNT
};

struct C166Asc0 {
    Ifx16Module parent_obj;

    CharFrontend chr;
    qemu_irq irqs[ASC0_IRQ_COUNT];
    uint16_t tbuf;
    uint16_t bg;
    uint16_t fdv;
    uint16_t pwm;
    uint16_t rxfcon;
    uint16_t txfcon;
    uint16_t tmo;
    uint16_t pisel;
    uint16_t con;
    uint16_t abcon;
    uint16_t fccon;
};

static uint16_t *asc0_get_unmodelled(C166Asc0 *p, uint32_t offset) {
    switch (offset) {
        case ASC0_BG:
            return &p->bg;
        case ASC0_FDV:
            return &p->fdv;
        case ASC0_PWM:
            return &p->pwm;
        case ASC0_RXFCON:
            return &p->rxfcon;
        case ASC0_TXFCON:
            return &p->txfcon;
        case ASC0_TMO:
            return &p->tmo;
        case ASC0_PISEL:
            return &p->pisel;
        case ASC0_CON:
            return &p->con;
        case ASC0_ABCON:
            return &p->abcon;
        case ASC0_FCCON:
            return &p->fccon;
    }
    return NULL;
}

static uint32_t asc0_read(Ifx16Module *module, uint32_t offset) {
    C166Asc0 *p = C166_ASC0(module);

    if (offset == ASC0_TBUF)
        return p->tbuf;

    const uint16_t *unmodelled = asc0_get_unmodelled(p, offset);
    return unmodelled ? *unmodelled : 0;
}

static void asc0_transmit(C166Asc0 *p, uint32_t value) {
    uint8_t character = value;

    p->tbuf = value & ASC0_TBUF_TD_VALUE;
    qemu_chr_fe_write_all(&p->chr, &character, 1);
    qemu_irq_pulse(p->irqs[ASC0_IRQ_TX]);
}

static void asc0_write(Ifx16Module *module, uint32_t offset, uint32_t value) {
    C166Asc0 *p = C166_ASC0(module);

    if (offset == ASC0_TBUF) {
        asc0_transmit(p, value);
        return;
    }

    uint16_t *unmodelled = asc0_get_unmodelled(p, offset);
    if (unmodelled)
        *unmodelled = value;
}

static void asc0_reset_hold(Object *obj, ResetType _type) {
    C166Asc0 *p = C166_ASC0(obj);

    p->tbuf = 0;
    p->bg = 0;
    p->fdv = 0;
    p->pwm = 0;
    p->rxfcon = 0;
    p->txfcon = 0;
    p->tmo = 0;
    p->pisel = 0;
    p->con = 0;
    p->abcon = 0;
    p->fccon = 0;
}

static void asc0_init(Object *obj) {
    qdev_init_gpio_out_named(DEVICE(obj), C166_ASC0(obj)->irqs, "irq", ASC0_IRQ_COUNT);
}

static const VMStateDescription vmstate_asc0 = {
    .name = TYPE_C166_ASC0,
    .version_id = 2,
    .minimum_version_id = 2,
    .fields = (const VMStateField[]) {
        VMSTATE_UINT16(tbuf, C166Asc0),
        VMSTATE_UINT16(bg, C166Asc0),
        VMSTATE_UINT16(fdv, C166Asc0),
        VMSTATE_UINT16(pwm, C166Asc0),
        VMSTATE_UINT16(rxfcon, C166Asc0),
        VMSTATE_UINT16(txfcon, C166Asc0),
        VMSTATE_UINT16(tmo, C166Asc0),
        VMSTATE_UINT16(pisel, C166Asc0),
        VMSTATE_UINT16(con, C166Asc0),
        VMSTATE_UINT16(abcon, C166Asc0),
        VMSTATE_UINT16(fccon, C166Asc0),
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
