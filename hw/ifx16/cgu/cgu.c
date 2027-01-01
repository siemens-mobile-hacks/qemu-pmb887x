/* SPDX-License-Identifier: GPL-2.0-or-later */
#include "qemu/osdep.h"
#include "hw/core/irq.h"
#include "hw/core/qdev-clock.h"
#include "hw/core/qdev-properties.h"
#include "hw/ifx16/mod.h"
#include "migration/vmstate.h"
#include "qapi/error.h"
#include "qemu/log.h"
#include "regs.h"

#define TYPE_PMB7850_CGU "pmb7850-cgu"
OBJECT_DECLARE_SIMPLE_TYPE(Pmb7850Cgu, PMB7850_CGU)

#define PLL_MULTIPLIER 12

struct Pmb7850Cgu {
    Ifx16Module parent_obj;

    uint32_t xtal;
    Clock *modules;
    Clock *core;
    Clock *asc0;
    Clock *capcom;
    Clock *gpt;
    Clock *dsp_core;
    Clock *dsp_peripherals;
    Clock *afe;
    Clock *baseband;
    qemu_irq dsp_reset;
    uint16_t core_clk;
    uint16_t mod_clk;
    uint16_t clk_req;
    uint16_t dsp_ctrl;
};

static const uint8_t capcom_dividers[] = { 4, 2, 1 };

static void cgu_update_dsp(Pmb7850Cgu *p, uint32_t module_hz) {
    bool is_from_pll = p->core_clk & CGU_CORE_CLK_DSP_PLL;
    bool is_core_divided = p->dsp_ctrl & CGU_DSP_CTRL_DIV2;
    bool is_running = (p->clk_req & CGU_CLK_REQ_DSP) && !(p->dsp_ctrl & CGU_DSP_CTRL_RESET);
    /* Measured on hardware: with the PLL or the divider of the core the peripherals get two thirds of the source. */
    uint64_t source = CLOCK_PERIOD_FROM_HZ(is_from_pll ? module_hz * PLL_MULTIPLIER : p->xtal);
    uint64_t peripherals = is_from_pll || is_core_divided ? source * 3 / 2 : source;
    uint64_t core = is_core_divided ? source * 2 : peripherals;

    clock_update(p->dsp_peripherals, peripherals);
    clock_update(p->afe, p->clk_req & CGU_CLK_REQ_AFE ? peripherals : 0);
    clock_update(p->baseband, p->clk_req & CGU_CLK_REQ_BASEBAND ? peripherals : 0);
    clock_update(p->dsp_core, is_running ? core : 0);
}

/* The PLL is modelled only for the DSP: the CPU and the other modules run from the oscillator. */
static void cgu_update(Pmb7850Cgu *p) {
    uint32_t module_hz = p->core_clk & CGU_CORE_CLK_MODULE_CLK ? p->xtal : p->xtal / 2;
    uint64_t core_period = CLOCK_PERIOD_FROM_HZ(p->xtal);
    uint64_t module_period = CLOCK_PERIOD_FROM_HZ(module_hz);
    uint32_t core_divider = (p->core_clk & CGU_CORE_CLK_DIV) >> CGU_CORE_CLK_DIV_SHIFT;
    uint32_t capcom_selection = (p->mod_clk & CGU_MOD_CLK_CAPCOM) >> CGU_MOD_CLK_CAPCOM_SHIFT;

    if (core_divider > 1)
        qemu_log_mask(LOG_UNIMP, "%s: unknown core divider %u\n", TYPE_PMB7850_CGU, core_divider);
    if (capcom_selection >= ARRAY_SIZE(capcom_dividers)) {
        qemu_log_mask(LOG_UNIMP, "%s: unknown CAPCOM clock %u\n", TYPE_PMB7850_CGU, capcom_selection);
    } else {
        clock_update(p->capcom, module_period * capcom_dividers[capcom_selection]);
    }
    clock_update(p->modules, module_period);
    clock_update(p->core, core_divider ? core_period * 2 : core_period);
    clock_update(p->asc0, p->mod_clk & CGU_MOD_CLK_ASC0 ? module_period : module_period * 2);
    clock_update(p->gpt, p->mod_clk & CGU_MOD_CLK_GPT ? module_period : module_period * 4);
    cgu_update_dsp(p, module_hz);
}

static uint32_t cgu_read(Ifx16Module *module, uint32_t offset) {
    Pmb7850Cgu *p = PMB7850_CGU(module);

    switch (offset) {
        case CGU_CORE_CLK:
            return p->core_clk;
        case CGU_MOD_CLK:
            return p->mod_clk;
        case CGU_CLK_REQ:
        case CGU_CLK_STAT:
            return p->clk_req;
        case CGU_DSP_CTRL:
            return p->dsp_ctrl;
    }
    return 0;
}

static void cgu_write_dsp_ctrl(Pmb7850Cgu *p, uint16_t value) {
    p->dsp_ctrl = value;
    cgu_update(p);
    qemu_set_irq(p->dsp_reset, (value & CGU_DSP_CTRL_RESET) != 0);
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
        case CGU_CLK_REQ:
            p->clk_req = value;
            break;
        case CGU_DSP_CTRL:
            cgu_write_dsp_ctrl(p, value);
            return;
        default:
            return;
    }
    cgu_update(p);
}

static void cgu_reset_hold(Object *obj, ResetType _type) {
    Pmb7850Cgu *p = PMB7850_CGU(obj);

    p->core_clk = 0;
    p->mod_clk = 0;
    p->clk_req = CGU_CLK_REQ_DSP;
    p->dsp_ctrl = 0;
    cgu_update(p);
}

static void cgu_init(Object *obj) {
    Pmb7850Cgu *p = PMB7850_CGU(obj);
    DeviceState *dev = DEVICE(obj);

    p->modules = qdev_init_clock_out(dev, "FMODULE");
    p->core = qdev_init_clock_out(dev, "FCPU");
    p->asc0 = qdev_init_clock_out(dev, "FASC0");
    p->capcom = qdev_init_clock_out(dev, "FCAPCOM");
    p->gpt = qdev_init_clock_out(dev, "FGPT");
    p->dsp_core = qdev_init_clock_out(dev, "FDSP");
    p->dsp_peripherals = qdev_init_clock_out(dev, "FDSP_PERIPHERALS");
    p->afe = qdev_init_clock_out(dev, "FAFE");
    p->baseband = qdev_init_clock_out(dev, "FBASEBAND");
    qdev_init_gpio_out_named(dev, &p->dsp_reset, "DSP_RESET", 1);
}

static const VMStateDescription vmstate_cgu = {
    .name = TYPE_PMB7850_CGU,
    .version_id = 3,
    .minimum_version_id = 3,
    .fields = (const VMStateField[]) {
        VMSTATE_CLOCK(core, Pmb7850Cgu),
        VMSTATE_CLOCK(asc0, Pmb7850Cgu),
        VMSTATE_CLOCK(capcom, Pmb7850Cgu),
        VMSTATE_CLOCK(gpt, Pmb7850Cgu),
        VMSTATE_CLOCK(dsp_core, Pmb7850Cgu),
        VMSTATE_CLOCK(dsp_peripherals, Pmb7850Cgu),
        VMSTATE_CLOCK(afe, Pmb7850Cgu),
        VMSTATE_CLOCK(baseband, Pmb7850Cgu),
        VMSTATE_UINT16(core_clk, Pmb7850Cgu),
        VMSTATE_UINT16(mod_clk, Pmb7850Cgu),
        VMSTATE_UINT16(clk_req, Pmb7850Cgu),
        VMSTATE_UINT16(dsp_ctrl, Pmb7850Cgu),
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
