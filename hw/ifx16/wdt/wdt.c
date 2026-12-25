/* SPDX-License-Identifier: GPL-2.0-or-later */
#include "qemu/osdep.h"
#include "hw/core/qdev-clock.h"
#include "hw/ifx16/mod.h"
#include "migration/vmstate.h"
#include "system/runstate.h"
#include "regs.h"

#define TYPE_C166_WDT "c166-wdt"
OBJECT_DECLARE_SIMPLE_TYPE(C166Wdt, C166_WDT)

#define WDTCON_WRITE_MASK (WDT_WDTCON_WDTREL | WDT_WDTCON_WDTPRE)
#define WDTCON_RESET_FLAGS \
    (WDT_WDTCON_WDTR | WDT_WDTCON_SWR | WDT_WDTCON_SHWR | WDT_WDTCON_LHWR | WDT_WDTCON_PONR)

struct C166Wdt {
    Ifx16Module parent_obj;

    Clock *clock;
    Ifx16Counter timer;
    uint16_t wdtcon;
    bool is_disabled;
    bool is_disable_locked;
    bool is_stopped;

    /* WDTCON after the next reset, zero for a power-on reset. */
    uint16_t next_wdtcon;
};

static uint32_t wdt_divider(uint32_t wdtcon) {
    uint32_t divider = wdtcon & WDT_WDTCON_WDTIN ? 128 : 2;

    return wdtcon & WDT_WDTCON_WDTPRE ? divider * 2 : divider;
}

static void wdt_update(C166Wdt *p) {
    ifx16_counter_configure(&p->timer, wdt_divider(p->wdtcon), !p->is_disabled && !p->is_stopped, false);
}

static void wdt_request_reset(C166Wdt *p, uint16_t next_wdtcon) {
    p->next_wdtcon = next_wdtcon;
    qemu_system_reset_request(SHUTDOWN_CAUSE_GUEST_RESET);
}

static void wdt_overflow(void *opaque) {
    C166Wdt *p = opaque;
    uint16_t kept = p->wdtcon & (WDT_WDTCON_WDTPRE | WDT_WDTCON_WDTIN);

    wdt_request_reset(p, kept | WDT_WDTCON_SWR | WDT_WDTCON_WDTR);
}

static void wdt_software_reset(void *opaque, int _n, int level) {
    if (level)
        wdt_request_reset(opaque, WDT_WDTCON_SWR);
}

static void wdt_service(void *opaque, int _n, int level) {
    C166Wdt *p = opaque;

    if (level) {
        p->is_disable_locked = true;
        p->wdtcon &= ~WDT_WDTCON_WDTR;
        ifx16_counter_set(&p->timer, p->wdtcon & WDT_WDTCON_WDTREL);
    }
}

static void wdt_disable(void *opaque, int _n, int level) {
    C166Wdt *p = opaque;

    if (level && !p->is_disable_locked) {
        p->is_disabled = true;
        wdt_update(p);
    }
}

static void wdt_end_of_init(void *opaque, int _n, int level) {
    C166Wdt *p = opaque;

    if (level) {
        p->is_disable_locked = true;
        p->wdtcon &= ~WDTCON_RESET_FLAGS;
    }
}

static void wdt_stop(void *opaque, int _n, int level) {
    C166Wdt *p = opaque;

    p->is_stopped = level;
    wdt_update(p);
}

static uint32_t wdt_read(Ifx16Module *module, uint32_t offset) {
    C166Wdt *p = C166_WDT(module);

    switch (offset) {
        case WDT_WDT:
            return ifx16_counter_get(&p->timer);
        case WDT_WDTCON:
            return p->wdtcon;
    }
    return 0;
}

static void wdt_write(Ifx16Module *module, uint32_t offset, uint32_t value) {
    C166Wdt *p = C166_WDT(module);

    if (offset == WDT_WDTCON) {
        p->wdtcon = (p->wdtcon & ~WDTCON_WRITE_MASK) | (value & WDTCON_WRITE_MASK);
        wdt_update(p);
    }
}

static Ifx16Window wdt_get_window(uint32_t offset) {
    return (Ifx16Window) { g_strdup(offset == WDT_WDT ? "c166-wdt.wdt" : "c166-wdt.wdtcon"), 2 };
}

static void wdt_reset_hold(Object *obj, ResetType _type) {
    C166Wdt *p = C166_WDT(obj);

    p->wdtcon = p->next_wdtcon ? p->next_wdtcon : WDT_WDTCON_PONR;
    p->next_wdtcon = 0;
    p->is_disabled = false;
    p->is_disable_locked = false;
    p->is_stopped = false;
    wdt_update(p);
    ifx16_counter_set(&p->timer, 0);
}

static void wdt_init(Object *obj) {
    C166Wdt *p = C166_WDT(obj);
    DeviceState *dev = DEVICE(obj);

    p->clock = qdev_init_clock_in(dev, "clk", NULL, NULL, 0);
    ifx16_counter_init(&p->timer, p->clock, wdt_overflow, p);
    qdev_init_gpio_in_named(dev, wdt_software_reset, "SRST", 1);
    qdev_init_gpio_in_named(dev, wdt_service, "SRVWDT", 1);
    qdev_init_gpio_in_named(dev, wdt_disable, "DISWDT", 1);
    qdev_init_gpio_in_named(dev, wdt_end_of_init, "EINIT", 1);
    qdev_init_gpio_in_named(dev, wdt_stop, "STOP", 1);
}

static const VMStateDescription vmstate_wdt = {
    .name = TYPE_C166_WDT,
    .version_id = 1,
    .minimum_version_id = 1,
    .fields = (const VMStateField[]) {
        VMSTATE_STRUCT(timer, C166Wdt, 1, vmstate_ifx16_counter, Ifx16Counter),
        VMSTATE_UINT16(wdtcon, C166Wdt),
        VMSTATE_BOOL(is_disabled, C166Wdt),
        VMSTATE_BOOL(is_disable_locked, C166Wdt),
        VMSTATE_BOOL(is_stopped, C166Wdt),
        VMSTATE_UINT16(next_wdtcon, C166Wdt),
        VMSTATE_END_OF_LIST()
    }
};

static void wdt_class_init(ObjectClass *oc, const void *_data) {
    Ifx16ModuleClass *mc = IFX16_MODULE_CLASS(oc);

    mc->regs = &c166_wdt_debug_regs;
    mc->read = wdt_read;
    mc->write = wdt_write;
    mc->get_window = wdt_get_window;
    RESETTABLE_CLASS(oc)->phases.hold = wdt_reset_hold;
    DEVICE_CLASS(oc)->vmsd = &vmstate_wdt;
}

static const TypeInfo wdt_type = {
    .name = TYPE_C166_WDT,
    .parent = TYPE_IFX16_MODULE,
    .instance_size = sizeof(C166Wdt),
    .instance_init = wdt_init,
    .class_init = wdt_class_init,
};

static void wdt_register_types(void) {
    type_register_static(&wdt_type);
}

type_init(wdt_register_types)
