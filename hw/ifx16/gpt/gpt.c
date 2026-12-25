/* SPDX-License-Identifier: GPL-2.0-or-later */
#include "qemu/osdep.h"
#include "hw/core/irq.h"
#include "hw/core/qdev-clock.h"
#include "hw/ifx16/mod.h"
#include "migration/vmstate.h"
#include "regs.h"

#define TYPE_C166_GPT "c166-gpt"
OBJECT_DECLARE_SIMPLE_TYPE(C166Gpt, C166_GPT)

#define T3CON_WRITE_MASK 0x7FFF

enum GptIrq {
    GPT_IRQ_T3,
    GPT_IRQ_T2,
    GPT_IRQ_T4,
    GPT_IRQ_T5,
    GPT_IRQ_T6,
    GPT_IRQ_CAPREL,
    GPT_IRQ_COUNT
};

struct C166Gpt {
    Ifx16Module parent_obj;

    Clock *clock;
    qemu_irq irqs[GPT_IRQ_COUNT];
    Ifx16Counter t3;
    uint16_t t3con;
    uint16_t t2;
    uint16_t t4;
    uint16_t t5;
    uint16_t t6;
    uint16_t caprel;
    uint16_t pisel;
    uint16_t t2con;
    uint16_t t4con;
    uint16_t t5con;
    uint16_t t6con;
    bool is_stopped;
};

static uint32_t t3_divider(uint32_t t3con) {
    static const uint32_t block_dividers[] = { 8, 4, 32, 16 };

    return block_dividers[(t3con & GPT_T3CON_BPS1) >> GPT_T3CON_BPS1_SHIFT] << (t3con & GPT_T3CON_T3I);
}

static void gpt_update_t3(C166Gpt *p) {
    bool is_timer = (p->t3con & GPT_T3CON_T3M) == GPT_T3CON_T3M_TIMER;
    bool is_running = is_timer && (p->t3con & GPT_T3CON_T3R) && !p->is_stopped;

    ifx16_counter_configure(&p->t3, t3_divider(p->t3con), is_running, p->t3con & GPT_T3CON_T3UD);
}

static void gpt_t3_overflow(void *opaque) {
    C166Gpt *p = opaque;

    p->t3con ^= GPT_T3CON_T3OTL;
    qemu_irq_pulse(p->irqs[GPT_IRQ_T3]);
}

static uint16_t *gpt_get_unmodelled(C166Gpt *p, uint32_t offset) {
    switch (offset) {
        case GPT_T2:
            return &p->t2;
        case GPT_T4:
            return &p->t4;
        case GPT_T5:
            return &p->t5;
        case GPT_T6:
            return &p->t6;
        case GPT_CAPREL:
            return &p->caprel;
        case GPT_PISEL:
            return &p->pisel;
        case GPT_T2CON:
            return &p->t2con;
        case GPT_T4CON:
            return &p->t4con;
        case GPT_T5CON:
            return &p->t5con;
        case GPT_T6CON:
            return &p->t6con;
    }
    return NULL;
}

static uint32_t gpt_read(Ifx16Module *module, uint32_t offset) {
    C166Gpt *p = C166_GPT(module);

    switch (offset) {
        case GPT_T3:
            return ifx16_counter_get(&p->t3);
        case GPT_T3CON:
            return p->t3con;
    }

    const uint16_t *unmodelled = gpt_get_unmodelled(p, offset);
    return unmodelled ? *unmodelled : 0;
}

static void gpt_write(Ifx16Module *module, uint32_t offset, uint32_t value) {
    C166Gpt *p = C166_GPT(module);

    switch (offset) {
        case GPT_T3:
            ifx16_counter_set(&p->t3, value);
            return;
        case GPT_T3CON:
            p->t3con = value & T3CON_WRITE_MASK;
            gpt_update_t3(p);
            return;
    }

    uint16_t *unmodelled = gpt_get_unmodelled(p, offset);
    if (unmodelled)
        *unmodelled = value;
}

static void gpt_stop(void *opaque, int _n, int level) {
    C166Gpt *p = opaque;

    p->is_stopped = level;
    gpt_update_t3(p);
}

static void gpt_reset_hold(Object *obj, ResetType _type) {
    C166Gpt *p = C166_GPT(obj);

    p->t3con = 0;
    p->is_stopped = false;
    gpt_update_t3(p);
    ifx16_counter_set(&p->t3, 0);
    p->t2 = 0;
    p->t4 = 0;
    p->t5 = 0;
    p->t6 = 0;
    p->caprel = 0;
    p->pisel = 0;
    p->t2con = 0;
    p->t4con = 0;
    p->t5con = 0;
    p->t6con = 0;
}

static void gpt_init(Object *obj) {
    C166Gpt *p = C166_GPT(obj);
    DeviceState *dev = DEVICE(obj);

    p->clock = qdev_init_clock_in(dev, "clk", NULL, NULL, 0);
    ifx16_counter_init(&p->t3, p->clock, gpt_t3_overflow, p);
    qdev_init_gpio_in_named(dev, gpt_stop, "STOP", 1);
    qdev_init_gpio_out_named(dev, p->irqs, "irq", GPT_IRQ_COUNT);
}

static const VMStateDescription vmstate_gpt = {
    .name = TYPE_C166_GPT,
    .version_id = 2,
    .minimum_version_id = 2,
    .fields = (const VMStateField[]) {
        VMSTATE_STRUCT(t3, C166Gpt, 1, vmstate_ifx16_counter, Ifx16Counter),
        VMSTATE_UINT16(t3con, C166Gpt),
        VMSTATE_UINT16(t2, C166Gpt),
        VMSTATE_UINT16(t4, C166Gpt),
        VMSTATE_UINT16(t5, C166Gpt),
        VMSTATE_UINT16(t6, C166Gpt),
        VMSTATE_UINT16(caprel, C166Gpt),
        VMSTATE_UINT16(pisel, C166Gpt),
        VMSTATE_UINT16(t2con, C166Gpt),
        VMSTATE_UINT16(t4con, C166Gpt),
        VMSTATE_UINT16(t5con, C166Gpt),
        VMSTATE_UINT16(t6con, C166Gpt),
        VMSTATE_BOOL(is_stopped, C166Gpt),
        VMSTATE_END_OF_LIST()
    }
};

static void gpt_class_init(ObjectClass *oc, const void *_data) {
    Ifx16ModuleClass *mc = IFX16_MODULE_CLASS(oc);

    mc->regs = &c166_gpt_debug_regs;
    mc->read = gpt_read;
    mc->write = gpt_write;
    RESETTABLE_CLASS(oc)->phases.hold = gpt_reset_hold;
    DEVICE_CLASS(oc)->vmsd = &vmstate_gpt;
}

static const TypeInfo gpt_type = {
    .name = TYPE_C166_GPT,
    .parent = TYPE_IFX16_MODULE,
    .instance_size = sizeof(C166Gpt),
    .instance_init = gpt_init,
    .class_init = gpt_class_init,
};

static void gpt_register_types(void) {
    type_register_static(&gpt_type);
}

type_init(gpt_register_types)
