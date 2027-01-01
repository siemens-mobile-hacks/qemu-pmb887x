/* SPDX-License-Identifier: GPL-2.0-or-later */
#include "qemu/osdep.h"

#include "hw/core/qdev-properties.h"
#include "hw/ifx/dsp/peripheral/internal.h"
#include "hw/ifx/dsp/peripheral/regs.h"

#define TIMER1_DIVIDER          384
#define TIMER1_RESTART_CYCLES   3
#define TIMER1_COMPARE_COUNT    2

typedef struct IfxDspTimer1 IfxDspTimer1;

struct IfxDspTimer1 {
    DspPeripheral peripheral;
    bool restart_with_enable;
    qemu_irq compare_irqs[TIMER1_COMPARE_COUNT];
    uint16_t compare[TIMER1_COMPARE_COUNT];
    bool enabled;
    bool running;
    /* Since the counter left zero, negative while a restart synchronizes. */
    int64_t cycles;
    uint16_t counter_before_restart;
};

#define TYPE_IFX_DSP_TIMER1 "ifx-dsp-timer1"
OBJECT_DECLARE_SIMPLE_TYPE(IfxDspTimer1, IFX_DSP_TIMER1)

static uint16_t timer1_get_count(const IfxDspTimer1 *p) {
    return MAX(p->cycles, 0) / TIMER1_DIVIDER;
}

static uint16_t timer1_get_counter(const IfxDspTimer1 *p) {
    return p->cycles < 0 ? p->counter_before_restart : timer1_get_count(p);
}

static void timer1_arm(IfxDspTimer1 *p) {
    uint16_t counter = timer1_get_count(p);
    uint16_t event_counter = TEAK_TMR1_CNT_T1CNT;

    if (!p->running) {
        dsp_peripheral_arm_event(&p->peripheral, SIZE_MAX);
        return;
    }
    for (size_t i = 0; i < ARRAY_SIZE(p->compare); i++)
        if (p->compare[i] > counter)
            event_counter = MIN(event_counter, p->compare[i]);
    dsp_peripheral_arm_event(&p->peripheral, (int64_t) event_counter * TIMER1_DIVIDER - p->cycles);
}

static void timer1_update(DspPeripheral *peripheral) {
    IfxDspTimer1 *p = container_of(peripheral, IfxDspTimer1, peripheral);
    uint64_t elapsed_cycles = dsp_peripheral_take_cycles(peripheral);
    uint16_t old_counter = timer1_get_count(p);

    if (!p->running)
        return;

    p->cycles += elapsed_cycles;
    if (p->cycles >= TEAK_TMR1_CNT_T1CNT * TIMER1_DIVIDER) {
        p->cycles = TEAK_TMR1_CNT_T1CNT * TIMER1_DIVIDER;
        p->running = false;
    }

    uint16_t counter = timer1_get_count(p);

    for (size_t i = 0; i < ARRAY_SIZE(p->compare); i++)
        if (p->compare[i] > old_counter && p->compare[i] <= counter)
            qemu_irq_pulse(p->compare_irqs[i]);
    timer1_arm(p);
}

static uint64_t timer1_read(void *opaque, hwaddr address, unsigned _size) {
    IfxDspTimer1 *p = opaque;
    uint16_t offset = address / sizeof(uint16_t);
    uint16_t value = 0;

    timer1_update(&p->peripheral);
    switch (offset) {
        case TEAK_TMR1_CTRL:
            if (p->enabled)
                value |= TEAK_TMR1_CTRL_DT1ENA;
            if (p->running && p->cycles >= 0)
                value |= TEAK_TMR1_CTRL_DT1ACT;
            break;

        case TEAK_TMR1_CNT:
            value = timer1_get_counter(p);
            break;

        case TEAK_TMR1_INT0:
            value = p->compare[0];
            break;

        case TEAK_TMR1_INT1:
            value = p->compare[1];
            break;
    }

    dsp_peripheral_debug_io(&p->peripheral, offset, value, false);
    return value;
}

static void timer1_write(void *opaque, hwaddr address, uint64_t value, unsigned _size) {
    IfxDspTimer1 *p = opaque;
    uint16_t offset = address / sizeof(uint16_t);

    dsp_peripheral_debug_io(&p->peripheral, offset, value, true);
    timer1_update(&p->peripheral);
    switch (offset) {
        case TEAK_TMR1_CTRL: {
            bool can_restart = p->enabled || p->restart_with_enable;
            bool restart = can_restart && (value & TEAK_TMR1_CTRL_RESTART) != 0;

            p->enabled = (value & TEAK_TMR1_CTRL_DT1ENA) != 0;
            if (!p->enabled) {
                p->running = false;
            } else if (restart) {
                p->running = true;
                p->counter_before_restart = timer1_get_counter(p);
                p->cycles = -TIMER1_RESTART_CYCLES;
            }
            break;
        }

        case TEAK_TMR1_INT0:
            p->compare[0] = value & TEAK_TMR1_INT0_T1INT0;
            break;

        case TEAK_TMR1_INT1:
            p->compare[1] = value & TEAK_TMR1_INT1_T1INT1;
            break;
    }
    timer1_arm(p);
}

static const MemoryRegionOps timer1_mmio_ops = {
    .read = timer1_read,
    .write = timer1_write,
    .endianness = DEVICE_LITTLE_ENDIAN,
    .valid = {
        .min_access_size = 2,
        .max_access_size = 2,
    },
};

static void timer1_reset(DeviceState *dev) {
    IfxDspTimer1 *p = IFX_DSP_TIMER1(dev);

    p->enabled = false;
    p->running = false;
    p->cycles = 0;
    p->compare[0] = TEAK_TMR1_INT0_T1INT0;
    p->compare[1] = TEAK_TMR1_INT1_T1INT1;
}

static const Property timer1_properties[] = {
    DEFINE_PROP_BOOL("restart-with-enable", IfxDspTimer1, restart_with_enable, true),
};

static void timer1_init(Object *obj) {
    IfxDspTimer1 *p = IFX_DSP_TIMER1(obj);

    qdev_init_gpio_out_named(DEVICE(obj), p->compare_irqs, "IRQ", ARRAY_SIZE(p->compare_irqs));
}

static void timer1_class_init(ObjectClass *klass, const void *_data) {
    DspPeripheralClass *class = IFX_DSP_PERIPHERAL_CLASS(klass);

    class->mmio_ops = &timer1_mmio_ops;
    class->update = timer1_update;
    device_class_set_legacy_reset(DEVICE_CLASS(klass), timer1_reset);
    device_class_set_props(DEVICE_CLASS(klass), timer1_properties);
}

static const TypeInfo timer1_info = {
    .name = TYPE_IFX_DSP_TIMER1,
    .parent = TYPE_IFX_DSP_PERIPHERAL,
    .instance_size = sizeof(IfxDspTimer1),
    .instance_init = timer1_init,
    .class_init = timer1_class_init,
};

static void timer1_register_types(void) {
    type_register_static(&timer1_info);
}
type_init(timer1_register_types)
