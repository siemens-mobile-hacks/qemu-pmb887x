/* SPDX-License-Identifier: GPL-2.0-or-later */
#include "qemu/osdep.h"
#include "hw/core/qdev-clock.h"
#include "hw/core/qdev-properties.h"
#include "hw/ifx16/mod.h"
#include "migration/vmstate.h"
#include "qapi/error.h"
#include "qemu/log.h"
#include "regs.h"

#define TYPE_PMB7850_CGU "pmb7850-cgu"
OBJECT_DECLARE_SIMPLE_TYPE(Pmb7850Cgu, PMB7850_CGU)

struct Pmb7850Cgu {
    Ifx16Module parent_obj;

    uint32_t xtal;
    Clock *osc;
    Clock *core;
    Clock *asc0;
    Clock *capcom;
    Clock *gpt;
    uint16_t core_clk;
    uint16_t mod_clk;
};

static const uint8_t capcom_dividers[] = { 4, 2, 1 };

/* The PLL is not modelled: the oscillator is the source of all clocks. */
static void cgu_update(Pmb7850Cgu *p) {
    uint64_t period = CLOCK_PERIOD_FROM_HZ(p->xtal);
    uint32_t core_divider = (p->core_clk & CGU_CORE_CLK_DIV) >> CGU_CORE_CLK_DIV_SHIFT;
    uint32_t capcom_selection = (p->mod_clk & CGU_MOD_CLK_CAPCOM) >> CGU_MOD_CLK_CAPCOM_SHIFT;

    if (core_divider > 1)
        qemu_log_mask(LOG_UNIMP, "%s: unknown core divider %u\n", TYPE_PMB7850_CGU, core_divider);
    if (capcom_selection >= ARRAY_SIZE(capcom_dividers)) {
        qemu_log_mask(LOG_UNIMP, "%s: unknown CAPCOM clock %u\n", TYPE_PMB7850_CGU, capcom_selection);
    } else {
        clock_update(p->capcom, period * capcom_dividers[capcom_selection]);
    }
    clock_update(p->osc, period);
    clock_update(p->core, core_divider ? period * 2 : period);
    clock_update(p->asc0, p->mod_clk & CGU_MOD_CLK_ASC0 ? period : period * 2);
    clock_update(p->gpt, p->mod_clk & CGU_MOD_CLK_GPT ? period : period * 4);
}

static uint32_t cgu_read(Ifx16Module *module, uint32_t offset) {
    Pmb7850Cgu *p = PMB7850_CGU(module);

    switch (offset) {
        case CGU_CORE_CLK:
            return p->core_clk;
        case CGU_MOD_CLK:
            return p->mod_clk;
    }
    return 0;
}

static void cgu_write(Ifx16Module *module, uint32_t offset, uint32_t value) {
    Pmb7850Cgu *p = PMB7850_CGU(module);

    switch (offset) {
        case CGU_CORE_CLK:
            p->core_clk = value;
            break;
        case CGU_MOD_CLK:
            p->mod_clk = value;
            break;
        default:
            return;
    }
    cgu_update(p);
}

static void cgu_reset_hold(Object *obj, ResetType _type) {
    Pmb7850Cgu *p = PMB7850_CGU(obj);

    p->core_clk = 0;
    p->mod_clk = 0;
    cgu_update(p);
}

static void cgu_init(Object *obj) {
    Pmb7850Cgu *p = PMB7850_CGU(obj);
    DeviceState *dev = DEVICE(obj);

    p->osc = qdev_init_clock_out(dev, "OSC");
    p->core = qdev_init_clock_out(dev, "FCPU");
    p->asc0 = qdev_init_clock_out(dev, "FASC0");
    p->capcom = qdev_init_clock_out(dev, "FCAPCOM");
    p->gpt = qdev_init_clock_out(dev, "FGPT");
}

static const VMStateDescription vmstate_cgu = {
    .name = TYPE_PMB7850_CGU,
    .version_id = 2,
    .minimum_version_id = 2,
    .fields = (const VMStateField[]) {
        VMSTATE_CLOCK(core, Pmb7850Cgu),
        VMSTATE_CLOCK(asc0, Pmb7850Cgu),
        VMSTATE_CLOCK(capcom, Pmb7850Cgu),
        VMSTATE_CLOCK(gpt, Pmb7850Cgu),
        VMSTATE_UINT16(core_clk, Pmb7850Cgu),
        VMSTATE_UINT16(mod_clk, Pmb7850Cgu),
        VMSTATE_END_OF_LIST()
    }
};

static void cgu_realize(DeviceState *dev, Error **errp) {
    Pmb7850Cgu *p = PMB7850_CGU(dev);

    if (!p->xtal) {
        error_setg(errp, "property 'xtal' must not be zero");
        return;
    }
    cgu_update(p);
}

static const Property cgu_properties[] = {
    DEFINE_PROP_UINT32("xtal", Pmb7850Cgu, xtal, 26000000),
};

static void cgu_class_init(ObjectClass *oc, const void *_data) {
    Ifx16ModuleClass *mc = IFX16_MODULE_CLASS(oc);

    mc->regs = &c166_cgu_debug_regs;
    mc->read = cgu_read;
    mc->write = cgu_write;
    RESETTABLE_CLASS(oc)->phases.hold = cgu_reset_hold;
    DEVICE_CLASS(oc)->realize = cgu_realize;
    DEVICE_CLASS(oc)->vmsd = &vmstate_cgu;
    device_class_set_props(DEVICE_CLASS(oc), cgu_properties);
}

static const TypeInfo cgu_type = {
    .name = TYPE_PMB7850_CGU,
    .parent = TYPE_IFX16_MODULE,
    .instance_size = sizeof(Pmb7850Cgu),
    .instance_init = cgu_init,
    .class_init = cgu_class_init,
};

static void cgu_register_types(void) {
    type_register_static(&cgu_type);
}

type_init(cgu_register_types)
