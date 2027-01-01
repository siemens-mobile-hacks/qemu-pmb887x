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

/* The input selection of a counter or a reload: the edges of the toggle latch of the core timer. */
#define INPUT_TOGGLE_LATCH (1 << 2)
#define INPUT_RISING_EDGE (1 << 0)
#define INPUT_FALLING_EDGE (1 << 1)

enum GptIrq {
    GPT_IRQ_T3,
    GPT_IRQ_T2,
    GPT_IRQ_T4,
    GPT_IRQ_T5,
    GPT_IRQ_T6,
    GPT_IRQ_CAPREL,
    GPT_IRQ_COUNT
};

enum GptTimerIndex {
    GPT_TIMER_T2,
    GPT_TIMER_T3,
    GPT_TIMER_T4,
    GPT_TIMER_T5,
    GPT_TIMER_T6,
    GPT_TIMER_COUNT
};

/* The control registers of all timers have the fields of T2CON, the core timers have a toggle latch in addition. */
typedef struct GptTimer {
    C166Gpt *gpt;
    Ifx16Counter counter;
    uint16_t con;
} GptTimer;

typedef struct GptTimerInfo {
    enum GptIrq irq;
    enum GptTimerIndex core;
    const uint8_t *block_dividers;
} GptTimerInfo;

struct C166Gpt {
    Ifx16Module parent_obj;

    Clock *clock;
    Ifx16Prescaler prescaler;
    qemu_irq irqs[GPT_IRQ_COUNT];
    qemu_irq t6_overflow;
    GptTimer timers[GPT_TIMER_COUNT];
    uint16_t caprel;
    uint16_t pisel;
    bool is_stopped;
};

static const uint8_t gpt1_dividers[] = { 8, 4, 32, 16 };
static const uint8_t gpt2_dividers[] = { 4, 2, 16, 8 };

static const GptTimerInfo gpt_timers[] = {
    [GPT_TIMER_T2] = { GPT_IRQ_T2, GPT_TIMER_T3, gpt1_dividers },
    [GPT_TIMER_T3] = { GPT_IRQ_T3, GPT_TIMER_T3, gpt1_dividers },
    [GPT_TIMER_T4] = { GPT_IRQ_T4, GPT_TIMER_T3, gpt1_dividers },
    [GPT_TIMER_T5] = { GPT_IRQ_T5, GPT_TIMER_T6, gpt2_dividers },
    [GPT_TIMER_T6] = { GPT_IRQ_T6, GPT_TIMER_T6, gpt2_dividers },
};

static bool is_timer_enabled(const C166Gpt *p, enum GptTimerIndex index) {
    enum GptTimerIndex core = gpt_timers[index].core;
    bool is_remote = index != core && (p->timers[index].con & GPT_T2CON_T2RC);

    return !p->is_stopped && (p->timers[is_remote ? core : index].con & GPT_T2CON_T2R);
}

static uint32_t timer_mode(const GptTimer *timer) {
    return timer->con & GPT_T2CON_T2M;
}

static void gpt_update_timers(C166Gpt *p) {
    for (int i = 0; i < GPT_TIMER_COUNT; i++) {
        GptTimer *timer = &p->timers[i];
        const GptTimerInfo *info = &gpt_timers[i];
        uint32_t block = (p->timers[info->core].con & GPT_T3CON_BPS1) >> GPT_T3CON_BPS1_SHIFT;
        uint32_t divider = info->block_dividers[block] << (timer->con & GPT_T2CON_T2I);
        bool is_running = timer_mode(timer) == GPT_T2CON_T2M_TIMER && is_timer_enabled(p, i);

        ifx16_counter_configure(&timer->counter, divider, is_running, timer->con & GPT_T2CON_T2UD);
    }
}

static void timer_count_edge(C166Gpt *p, enum GptTimerIndex index) {
    GptTimer *timer = &p->timers[index];
    bool is_down = timer->con & GPT_T2CON_T2UD;
    uint16_t count = ifx16_counter_get(&timer->counter) + (is_down ? -1 : 1);

    ifx16_counter_set(&timer->counter, count);
    if (count == (is_down ? 0xFFFF : 0))
        qemu_irq_pulse(p->irqs[gpt_timers[index].irq]);
}

static bool selects_toggle_edge(const GptTimer *timer, bool is_rising) {
    return (timer->con & INPUT_TOGGLE_LATCH) && (timer->con & (is_rising ? INPUT_RISING_EDGE : INPUT_FALLING_EDGE));
}

/* An auxiliary timer counts the edges of the toggle latch or reloads the core timer on them. */
static void gpt_handle_toggle(C166Gpt *p, enum GptTimerIndex core) {
    bool is_rising = p->timers[core].con & GPT_T3CON_T3OTL;

    for (int i = 0; i < GPT_TIMER_COUNT; i++) {
        GptTimer *timer = &p->timers[i];

        if (i == core || gpt_timers[i].core != core || !selects_toggle_edge(timer, is_rising))
            continue;
        if (timer_mode(timer) == GPT_T2CON_T2M_COUNTER && is_timer_enabled(p, i)) {
            timer_count_edge(p, i);
        } else if (timer_mode(timer) == GPT_T2CON_T2M_RELOAD) {
            ifx16_counter_reload(&p->timers[core].counter, ifx16_counter_get(&timer->counter));
            qemu_irq_pulse(p->irqs[gpt_timers[i].irq]);
        }
    }
}

static void gpt_timer_overflow(void *opaque) {
    GptTimer *timer = opaque;
    C166Gpt *p = timer->gpt;
    enum GptTimerIndex index = timer - p->timers;

    if (gpt_timers[index].core == index) {
        timer->con ^= GPT_T3CON_T3OTL;
        gpt_handle_toggle(p, index);
    }
    if (index == GPT_TIMER_T6 && (timer->con & GPT_T6CON_T6SR))
        ifx16_counter_reload(&timer->counter, p->caprel);
    if (index == GPT_TIMER_T6)
        qemu_irq_pulse(p->t6_overflow);
    qemu_irq_pulse(p->irqs[gpt_timers[index].irq]);
}

static int find_counter(uint32_t offset) {
    switch (offset) {
        case GPT_T2:
            return GPT_TIMER_T2;
        case GPT_T3:
            return GPT_TIMER_T3;
        case GPT_T4:
            return GPT_TIMER_T4;
        case GPT_T5:
            return GPT_TIMER_T5;
        case GPT_T6:
            return GPT_TIMER_T6;
    }
    return -1;
}

static int find_control(uint32_t offset) {
    switch (offset) {
        case GPT_T2CON:
            return GPT_TIMER_T2;
        case GPT_T3CON:
            return GPT_TIMER_T3;
        case GPT_T4CON:
            return GPT_TIMER_T4;
        case GPT_T5CON:
            return GPT_TIMER_T5;
        case GPT_T6CON:
            return GPT_TIMER_T6;
    }
    return -1;
}

static uint32_t gpt_read(Ifx16Module *module, uint32_t offset) {
    C166Gpt *p = C166_GPT(module);
    int counter = find_counter(offset);
    int control = find_control(offset);

    if (counter >= 0)
        return ifx16_counter_get(&p->timers[counter].counter);
    if (control >= 0)
        return p->timers[control].con;

    switch (offset) {
        case GPT_CAPREL:
            return p->caprel;
        case GPT_PISEL:
            return p->pisel;
    }
    return 0;
}

static void gpt_write(Ifx16Module *module, uint32_t offset, uint32_t value) {
    C166Gpt *p = C166_GPT(module);
    int counter = find_counter(offset);
    int control = find_control(offset);

    if (counter >= 0) {
        ifx16_counter_set(&p->timers[counter].counter, value);
        return;
    }
    if (control >= 0) {
        p->timers[control].con = control == GPT_TIMER_T3 ? value & T3CON_WRITE_MASK : value;
        gpt_update_timers(p);
        return;
    }

    switch (offset) {
        case GPT_CAPREL:
            p->caprel = value;
            break;
        case GPT_PISEL:
            p->pisel = value;
            break;
    }
}

static void gpt_stop(void *opaque, int _n, int level) {
    C166Gpt *p = opaque;

    p->is_stopped = level;
    gpt_update_timers(p);
}

static void gpt_clock_update(void *opaque, ClockEvent event) {
    C166Gpt *p = opaque;

    if (event == ClockPreUpdate) {
        ifx16_prescaler_rebase(&p->prescaler);
        return;
    }
    for (int i = 0; i < GPT_TIMER_COUNT; i++)
        ifx16_counter_schedule(&p->timers[i].counter);
}

static void gpt_reset_hold(Object *obj, ResetType _type) {
    C166Gpt *p = C166_GPT(obj);

    p->is_stopped = false;
    p->caprel = 0;
    p->pisel = 0;
    ifx16_prescaler_reset(&p->prescaler);
    for (int i = 0; i < GPT_TIMER_COUNT; i++)
        p->timers[i].con = 0;
    gpt_update_timers(p);
    for (int i = 0; i < GPT_TIMER_COUNT; i++)
        ifx16_counter_set(&p->timers[i].counter, 0);
}

static void gpt_init(Object *obj) {
    C166Gpt *p = C166_GPT(obj);
    DeviceState *dev = DEVICE(obj);

    p->clock = qdev_init_clock_in(dev, "clk", gpt_clock_update, p, ClockPreUpdate | ClockUpdate);
    p->prescaler.clock = p->clock;
    for (int i = 0; i < GPT_TIMER_COUNT; i++) {
        p->timers[i].gpt = p;
        ifx16_counter_init(&p->timers[i].counter, &p->prescaler, gpt_timer_overflow, &p->timers[i]);
    }
    qdev_init_gpio_in_named(dev, gpt_stop, "STOP", 1);
    qdev_init_gpio_out_named(dev, p->irqs, "irq", GPT_IRQ_COUNT);
    qdev_init_gpio_out_named(dev, &p->t6_overflow, "T6OFL", 1);
}

static const VMStateDescription vmstate_gpt_timer = {
    .name = "c166-gpt/timer",
    .version_id = 2,
    .minimum_version_id = 2,
    .fields = (const VMStateField[]) {
        VMSTATE_STRUCT(counter, GptTimer, 2, vmstate_ifx16_counter, Ifx16Counter),
        VMSTATE_UINT16(con, GptTimer),
        VMSTATE_END_OF_LIST()
    }
};

static const VMStateDescription vmstate_gpt = {
    .name = TYPE_C166_GPT,
    .version_id = 4,
    .minimum_version_id = 4,
    .fields = (const VMStateField[]) {
        VMSTATE_STRUCT(prescaler, C166Gpt, 1, vmstate_ifx16_prescaler, Ifx16Prescaler),
        VMSTATE_STRUCT_ARRAY(timers, C166Gpt, GPT_TIMER_COUNT, 2, vmstate_gpt_timer, GptTimer),
        VMSTATE_UINT16(caprel, C166Gpt),
        VMSTATE_UINT16(pisel, C166Gpt),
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
