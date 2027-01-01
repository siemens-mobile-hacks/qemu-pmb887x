/* SPDX-License-Identifier: GPL-2.0-or-later */
#include "qemu/osdep.h"

#include "hw/ifx/dsp/peripheral/internal.h"
#include "hw/ifx/dsp/peripheral/regs.h"

#define TIMER2_DIVIDER  96U

typedef struct IfxDspTimer2 IfxDspTimer2;

struct IfxDspTimer2 {
    DspPeripheral peripheral;
    qemu_irq irq;
    bool running;
    uint16_t counter;
    uint16_t maximum;
    size_t prescaler;
};

#define TYPE_IFX_DSP_TIMER2 "ifx-dsp-timer2"
OBJECT_DECLARE_SIMPLE_TYPE(IfxDspTimer2, IFX_DSP_TIMER2)

static uint32_t timer2_get_ticks_until_maximum(const IfxDspTimer2 *p) {
    uint16_t ticks = p->maximum - p->counter;
    return ticks != 0 ? ticks : p->maximum + 1U;
}

static void timer2_arm(IfxDspTimer2 *p) {
    bool stays_at_maximum = p->maximum == 0 && p->counter == 0;

    if (!p->running || stays_at_maximum) {
        dsp_peripheral_arm_event(&p->peripheral, SIZE_MAX);
        return;
    }
    dsp_peripheral_arm_event(&p->peripheral, timer2_get_ticks_until_maximum(p) * TIMER2_DIVIDER - p->prescaler);
}

static void timer2_update(DspPeripheral *peripheral) {
    IfxDspTimer2 *p = container_of(peripheral, IfxDspTimer2, peripheral);
    size_t cycles = dsp_peripheral_take_cycles(peripheral);

    if (!p->running)
        return;

    cycles += p->prescaler;
    p->prescaler = cycles % TIMER2_DIVIDER;

    size_t ticks = cycles / TIMER2_DIVIDER;
    uint32_t ticks_until_maximum = timer2_get_ticks_until_maximum(p);

    if (ticks < ticks_until_maximum) {
        if (ticks != 0)
            p->counter = p->counter == p->maximum ? ticks - 1 : p->counter + ticks;
    } else {
        bool stays_at_maximum = p->maximum == 0 && p->counter == 0;
        size_t ticks_after_maximum = (ticks - ticks_until_maximum) % (p->maximum + 1U);

        p->counter = ticks_after_maximum != 0 ? ticks_after_maximum - 1 : p->maximum;
        if (!stays_at_maximum)
            qemu_irq_pulse(p->irq);
    }
    timer2_arm(p);
}

static uint64_t timer2_read(void *opaque, hwaddr address, unsigned _size) {
    IfxDspTimer2 *p = opaque;
    uint16_t offset = address / sizeof(uint16_t);
    uint16_t value = 0;

    timer2_update(&p->peripheral);
    switch (offset) {
        case TEAK_TMR2_CTRL:
            value = p->running ? TEAK_TMR2_CTRL_DT2ACT : 0;
            break;

        case TEAK_TMR2_CNT:
            value = p->counter;
            break;

        case TEAK_TMR2_MAX:
            value = p->maximum;
            break;
    }

    dsp_peripheral_debug_io(&p->peripheral, offset, value, false);
    return value;
}

static void timer2_write(void *opaque, hwaddr address, uint64_t value, unsigned _size) {
    IfxDspTimer2 *p = opaque;
    uint16_t offset = address / sizeof(uint16_t);

    dsp_peripheral_debug_io(&p->peripheral, offset, value, true);
    timer2_update(&p->peripheral);
    switch (offset) {
        case TEAK_TMR2_CTRL:
            p->running = (value & TEAK_TMR2_CTRL_DT2ACT) != 0;
            if (p->running)
                p->prescaler = 0;
            break;

        case TEAK_TMR2_CNT:
            if (!p->running)
                p->counter = value;
            break;

        case TEAK_TMR2_MAX:
            p->maximum = value;
            break;
    }
    timer2_arm(p);
}

static const MemoryRegionOps timer2_mmio_ops = {
    .read = timer2_read,
    .write = timer2_write,
    .endianness = DEVICE_LITTLE_ENDIAN,
    .valid = {
        .min_access_size = 2,
        .max_access_size = 2,
    },
};

static void timer2_reset(DeviceState *dev) {
    IfxDspTimer2 *p = IFX_DSP_TIMER2(dev);

    p->running = false;
    p->counter = 0;
    p->maximum = TEAK_TMR2_MAX_T2MAX;
    p->prescaler = 0;
}

static void timer2_init(Object *obj) {
    qdev_init_gpio_out_named(DEVICE(obj), &IFX_DSP_TIMER2(obj)->irq, "IRQ", 1);
}

static void timer2_class_init(ObjectClass *klass, const void *_data) {
    DspPeripheralClass *class = IFX_DSP_PERIPHERAL_CLASS(klass);

    class->mmio_ops = &timer2_mmio_ops;
    class->update = timer2_update;
    device_class_set_legacy_reset(DEVICE_CLASS(klass), timer2_reset);
}

static const TypeInfo timer2_info = {
    .name = TYPE_IFX_DSP_TIMER2,
    .parent = TYPE_IFX_DSP_PERIPHERAL,
    .instance_size = sizeof(IfxDspTimer2),
    .instance_init = timer2_init,
    .class_init = timer2_class_init,
};

static void timer2_register_types(void) {
    type_register_static(&timer2_info);
}
type_init(timer2_register_types)
