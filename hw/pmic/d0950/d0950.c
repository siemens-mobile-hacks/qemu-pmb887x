/* SPDX-License-Identifier: GPL-2.0-or-later */
#include "qemu/osdep.h"
#include "hw/core/irq.h"
#include "hw/core/sysbus.h"
#include "migration/vmstate.h"
#include "qemu/module.h"
#include "qemu/timer.h"
#include "system/debug-channel.h"

#define TYPE_D0950 "d0950"
OBJECT_DECLARE_SIMPLE_TYPE(D0950State, D0950)

#define D0950_WDOG_MIN_NS (360LL * SCALE_MS)
#define D0950_WDOG_PERIOD_NS (2860LL * SCALE_MS)

/* Only the watchdog and the reset output are modelled. */
struct D0950State {
    SysBusDevice parent_obj;

    DebugChannel dbg;
    QEMUTimer watchdog;
    int64_t watchdog_edge_ns;
    bool watchdog_level;
    qemu_irq reset2_n;
};

static void d0950_power_off(D0950State *s, const char *reason) {
    timer_del(&s->watchdog);
    DEBUG_LOG(&s->dbg, "power-off, watchdog edge is %s\n", reason);
    qemu_irq_lower(s->reset2_n);
}

static void d0950_watchdog_expire(void *opaque) {
    d0950_power_off(opaque, "late");
}

/* The first rising edge starts the watchdog. */
static void d0950_watchdog_input(void *opaque, int _n, int level) {
    D0950State *s = opaque;
    int64_t now = qemu_clock_get_ns(QEMU_CLOCK_VIRTUAL);
    bool is_running = timer_pending(&s->watchdog);

    if (s->watchdog_level == (level != 0))
        return;
    s->watchdog_level = level != 0;
    if (!is_running && !s->watchdog_level)
        return;
    if (is_running && now >= timer_expire_time_ns(&s->watchdog)) {
        d0950_power_off(s, "late");
        return;
    }
    if (is_running && now - s->watchdog_edge_ns < D0950_WDOG_MIN_NS) {
        d0950_power_off(s, "early");
        return;
    }

    s->watchdog_edge_ns = now;
    timer_mod_ns(&s->watchdog, now + D0950_WDOG_PERIOD_NS);
}

static void d0950_reset_hold(Object *obj, ResetType _type) {
    D0950State *s = D0950(obj);

    timer_del(&s->watchdog);
    s->watchdog_level = false;
    qemu_irq_raise(s->reset2_n);
}

static void d0950_realize(DeviceState *dev, Error **_errp) {
    debug_channel_init_device(&D0950(dev)->dbg, dev);
}

static void d0950_init(Object *obj) {
    D0950State *s = D0950(obj);

    timer_init_ns(&s->watchdog, QEMU_CLOCK_VIRTUAL, d0950_watchdog_expire, s);
    qdev_init_gpio_in_named(DEVICE(obj), d0950_watchdog_input, "WDOG", 1);
    qdev_init_gpio_out_named(DEVICE(obj), &s->reset2_n, "RESET2_N", 1);
}

static void d0950_finalize(Object *obj) {
    timer_deinit(&D0950(obj)->watchdog);
}

static const VMStateDescription vmstate_d0950 = {
    .name = TYPE_D0950,
    .version_id = 1,
    .minimum_version_id = 1,
    .fields = (const VMStateField[]) {
        VMSTATE_TIMER(watchdog, D0950State),
        VMSTATE_INT64(watchdog_edge_ns, D0950State),
        VMSTATE_BOOL(watchdog_level, D0950State),
        VMSTATE_END_OF_LIST()
    }
};

static void d0950_class_init(ObjectClass *klass, const void *_data) {
    DeviceClass *dc = DEVICE_CLASS(klass);

    dc->realize = d0950_realize;
    dc->vmsd = &vmstate_d0950;
    RESETTABLE_CLASS(klass)->phases.hold = d0950_reset_hold;
}

static const TypeInfo d0950_info = {
    .name = TYPE_D0950,
    .parent = TYPE_SYS_BUS_DEVICE,
    .instance_size = sizeof(D0950State),
    .instance_init = d0950_init,
    .instance_finalize = d0950_finalize,
    .class_init = d0950_class_init,
};

static void d0950_register_types(void) {
    type_register_static(&d0950_info);
}

type_init(d0950_register_types)
