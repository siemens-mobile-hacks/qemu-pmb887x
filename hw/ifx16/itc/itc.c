/* SPDX-License-Identifier: GPL-2.0-or-later */
#include "qemu/osdep.h"
#include "cpu.h"
#include "hw/core/qdev-properties.h"
#include "hw/ifx16/mod.h"
#include "hw/ifx16/pec.h"
#include "migration/vmstate.h"
#include "qapi/error.h"
#include "regs.h"

#define TYPE_C166_ITC "c166-itc"
OBJECT_DECLARE_SIMPLE_TYPE(C166Itc, C166_ITC)

#define ITC_NODE_COUNT 128
#define ITC_BNKSEL_COUNT 4
#define ITC_IC_MASK (ITC_IC_GLVL | ITC_IC_ILVL | ITC_IC_IE | ITC_IC_IR | ITC_IC_GPX)
#define ITC_BNKSEL_SIZE (ITC_BNKSEL_COUNT * 2)
#define ITC_BNKSEL_FIRST_LEVEL 12

struct C166Itc {
    Ifx16Module parent_obj;

    C166CPU *cpu;
    Ifx16PecUnit *pec;

    uint16_t ic[ITC_NODE_COUNT];
    uint16_t bnksel[ITC_BNKSEL_COUNT];

    /* The node with the highest priority, valid while a request is enabled. */
    uint32_t winner;
    int winner_channel;
};

static uint32_t node_level(uint32_t ic) {
    return (ic & ITC_IC_ILVL) >> ITC_IC_ILVL_SHIFT;
}

static uint32_t node_group(uint32_t ic) {
    return (ic & ITC_IC_GLVL) | (ic & ITC_IC_GPX ? 4 : 0);
}

static bool is_node_requesting(uint32_t ic) {
    return (ic & ITC_IC_IE) && (ic & ITC_IC_IR);
}

/* The levels 12-15 choose one of the register banks for every group. */
static uint32_t select_bank(const C166Itc *p, uint32_t level, uint32_t group) {
    if (level < ITC_BNKSEL_FIRST_LEVEL)
        return 0;

    uint32_t index = ((level - ITC_BNKSEL_FIRST_LEVEL) >> 1) + ((group >> 2) << 1);
    uint32_t field = ((level & 1) << 2) + (group & 3);
    return extract32(p->bnksel[index], field * 2, 2);
}

static C166IrqRequest itc_select_request(C166Itc *p) {
    C166IrqRequest request = { .is_pending = false };
    uint32_t winner_priority = 0;

    for (uint32_t i = 0; i < ITC_NODE_COUNT; i++) {
        uint32_t ic = p->ic[i];
        uint32_t priority = (node_level(ic) << 3) | node_group(ic);

        if (is_node_requesting(ic) && (!request.is_pending || priority > winner_priority)) {
            request.is_pending = true;
            winner_priority = priority;
            p->winner = i;
        }
    }

    if (request.is_pending) {
        uint32_t level = node_level(p->ic[p->winner]);
        uint32_t group = node_group(p->ic[p->winner]);

        p->winner_channel = IFX16_PEC_UNIT_GET_CLASS(p->pec)->find_channel(p->pec, level, group);
        request.is_pec = p->winner_channel != PEC_CHANNEL_NONE;
        request.level = level;
        request.vector = p->winner;
        request.bank = select_bank(p, level, group);
    }
    return request;
}

static void itc_update(C166Itc *p) {
    C166IrqRequest request = itc_select_request(p);

    c166_cpu_set_irq_request(p->cpu, &request);
}

static void itc_acknowledge(C166IrqController *controller) {
    C166Itc *p = C166_ITC(controller);

    p->ic[p->winner] &= ~ITC_IC_IR;
    itc_update(p);
}

/*
 * The request is cleared before the transfer, because the transfer itself can
 * raise a new one, for example by a write to a transmit buffer.
 */
static bool itc_transfer(C166IrqController *controller) {
    C166Itc *p = C166_ITC(controller);
    uint32_t node = p->winner;
    bool is_misaligned = false;

    p->ic[node] &= ~ITC_IC_IR;
    enum PecTransferResult result =
        IFX16_PEC_UNIT_GET_CLASS(p->pec)->transfer(p->pec, p->winner_channel, &is_misaligned);
    if (result == PEC_TRANSFER_FINISHED)
        p->ic[node] |= ITC_IC_IR;
    itc_update(p);
    return !is_misaligned;
}

static void itc_set_request(void *opaque, int n, int level) {
    C166Itc *p = opaque;

    if (level && !(p->ic[n] & ITC_IC_IR)) {
        p->ic[n] |= ITC_IC_IR;
        itc_update(p);
    }
}

static void itc_pec_changed(void *opaque, int _n, int level) {
    if (level)
        itc_update(opaque);
}

static uint32_t itc_read(Ifx16Module *module, uint32_t offset) {
    C166Itc *p = C166_ITC(module);

    if (offset >= ITC_BNKSEL_BASE)
        return p->bnksel[(offset - ITC_BNKSEL_BASE) / 2];
    return p->ic[offset / 2];
}

static void itc_write(Ifx16Module *module, uint32_t offset, uint32_t value) {
    C166Itc *p = C166_ITC(module);

    if (offset >= ITC_BNKSEL_BASE) {
        p->bnksel[(offset - ITC_BNKSEL_BASE) / 2] = value;
    } else {
        p->ic[offset / 2] = value & ITC_IC_MASK;
    }

    C166IrqRequest request = itc_select_request(p);
    c166_cpu_write_irq_request(p->cpu, &request);
}

static Ifx16Window itc_get_window(uint32_t offset) {
    if (offset == ITC_BNKSEL_BASE)
        return (Ifx16Window) { g_strdup("c166-itc.bank-select"), ITC_BNKSEL_SIZE };
    return (Ifx16Window) { g_strdup_printf("c166-itc.ic%u", offset / 2), 2 };
}

static void itc_reset_hold(Object *obj, ResetType _type) {
    C166Itc *p = C166_ITC(obj);

    memset(p->ic, 0, sizeof(p->ic));
    memset(p->bnksel, 0, sizeof(p->bnksel));
}

static void itc_reset_exit(Object *obj, ResetType _type) {
    itc_update(C166_ITC(obj));
}

static void itc_realize(DeviceState *dev, Error **errp) {
    C166Itc *p = C166_ITC(dev);

    if (!p->cpu || !p->pec)
        error_setg(errp, "properties 'cpu' and 'pec' must be set");
}

static void itc_init(Object *obj) {
    qdev_init_gpio_in_named(DEVICE(obj), itc_set_request, "irq", ITC_NODE_COUNT);
    qdev_init_gpio_in_named(DEVICE(obj), itc_pec_changed, "PEC", 1);
}

static const VMStateDescription vmstate_itc = {
    .name = TYPE_C166_ITC,
    .version_id = 1,
    .minimum_version_id = 1,
    .fields = (const VMStateField[]) {
        VMSTATE_UINT16_ARRAY(ic, C166Itc, ITC_NODE_COUNT),
        VMSTATE_UINT16_ARRAY(bnksel, C166Itc, ITC_BNKSEL_COUNT),
        VMSTATE_UINT32(winner, C166Itc),
        VMSTATE_INT32(winner_channel, C166Itc),
        VMSTATE_END_OF_LIST()
    }
};

static const Property itc_properties[] = {
    DEFINE_PROP_LINK("cpu", C166Itc, cpu, TYPE_C166_CPU, C166CPU *),
    DEFINE_PROP_LINK("pec", C166Itc, pec, TYPE_IFX16_PEC_UNIT, Ifx16PecUnit *),
};

static void itc_class_init(ObjectClass *oc, const void *_data) {
    Ifx16ModuleClass *mc = IFX16_MODULE_CLASS(oc);
    C166IrqControllerClass *ic = C166_IRQ_CONTROLLER_CLASS(oc);
    DeviceClass *dc = DEVICE_CLASS(oc);

    mc->regs = &c166_itc_debug_regs;
    mc->read = itc_read;
    mc->write = itc_write;
    mc->get_window = itc_get_window;
    ic->acknowledge = itc_acknowledge;
    ic->transfer = itc_transfer;
    RESETTABLE_CLASS(oc)->phases.hold = itc_reset_hold;
    RESETTABLE_CLASS(oc)->phases.exit = itc_reset_exit;
    dc->realize = itc_realize;
    dc->vmsd = &vmstate_itc;
    device_class_set_props(dc, itc_properties);
}

static const TypeInfo itc_type = {
    .name = TYPE_C166_ITC,
    .parent = TYPE_IFX16_MODULE,
    .instance_size = sizeof(C166Itc),
    .instance_init = itc_init,
    .class_init = itc_class_init,
    .interfaces = (const InterfaceInfo[]) {
        { TYPE_C166_IRQ_CONTROLLER },
        { }
    },
};

static void itc_register_types(void) {
    type_register_static(&itc_type);
}

type_init(itc_register_types)
