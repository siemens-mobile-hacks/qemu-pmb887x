/* SPDX-License-Identifier: GPL-2.0-or-later */
#include "qemu/osdep.h"
#include "cpu.h"
#include "hw/core/irq.h"
#include "hw/core/qdev-properties.h"
#include "hw/ifx16/mod.h"
#include "hw/ifx16/pec.h"
#include "migration/vmstate.h"
#include "regs-v1.h"
#include "transfer.h"

#define TYPE_C166_PEC "c166-pec"
OBJECT_DECLARE_SIMPLE_TYPE(C166Pec, C166_PEC)

#define PEC_CHANNEL_COUNT 8
#define PEC_FIRST_LEVEL 14
#define PEC_POINTER_BASE 0xFCE0
#define PEC_COUNT_CONTINUOUS 0xFF
#define PECC_WRITE_MASK 0x07FF

struct C166Pec {
    Ifx16Module parent_obj;

    C166CPU *cpu;
    qemu_irq update;
    uint16_t pecc[PEC_CHANNEL_COUNT];
};

static int pec_find_channel(Ifx16PecUnit *unit, uint32_t level, uint32_t group) {
    C166Pec *p = C166_PEC(unit);

    if (level < PEC_FIRST_LEVEL || group > 3)
        return PEC_CHANNEL_NONE;

    int channel = ((level & 1) << 2) | group;
    return p->pecc[channel] & PECv1_PECC_COUNT ? channel : PEC_CHANNEL_NONE;
}

static enum PecTransferResult pec_transfer(Ifx16PecUnit *unit, int channel, bool *is_misaligned) {
    uint16_t *pecc = &C166_PEC(unit)->pecc[channel];
    uint32_t count = *pecc & PECv1_PECC_COUNT;
    PecMove move = {
        .pointers = PEC_POINTER_BASE + channel * 4,
        .is_byte = *pecc & PECv1_PECC_BWT,
        .increments_source = *pecc & PECv1_PECC_INC_SRC,
        .increments_target = *pecc & PECv1_PECC_INC_DST,
    };

    if (!count || !pec_execute_move(C166_PEC(unit)->cpu, &move, is_misaligned))
        return PEC_TRANSFER_FINISHED;
    if (count == PEC_COUNT_CONTINUOUS)
        return PEC_TRANSFER_SERVED;
    (*pecc)--;
    return count == 1 ? PEC_TRANSFER_FINISHED : PEC_TRANSFER_SERVED;
}

static uint32_t pec_read(Ifx16Module *module, uint32_t offset) {
    return C166_PEC(module)->pecc[(offset - PECv1_PECC0) / 2];
}

static void pec_write(Ifx16Module *module, uint32_t offset, uint32_t value) {
    C166Pec *p = C166_PEC(module);

    value &= PECC_WRITE_MASK;
    if ((value & PECv1_PECC_INC) == PECv1_PECC_INC)
        value &= ~PECv1_PECC_INC_DST;
    p->pecc[(offset - PECv1_PECC0) / 2] = value;
    qemu_irq_pulse(p->update);
}

static void pec_reset_hold(Object *obj, ResetType _type) {
    C166Pec *p = C166_PEC(obj);

    memset(p->pecc, 0, sizeof(p->pecc));
}

static void pec_init(Object *obj) {
    qdev_init_gpio_out_named(DEVICE(obj), &C166_PEC(obj)->update, "UPDATE", 1);
}

static const VMStateDescription vmstate_pec = {
    .name = TYPE_C166_PEC,
    .version_id = 1,
    .minimum_version_id = 1,
    .fields = (const VMStateField[]) {
        VMSTATE_UINT16_ARRAY(pecc, C166Pec, PEC_CHANNEL_COUNT),
        VMSTATE_END_OF_LIST()
    }
};

static const Property pec_properties[] = {
    DEFINE_PROP_LINK("cpu", C166Pec, cpu, TYPE_C166_CPU, C166CPU *),
};

static void pec_class_init(ObjectClass *oc, const void *_data) {
    Ifx16ModuleClass *mc = IFX16_MODULE_CLASS(oc);
    Ifx16PecUnitClass *uc = IFX16_PEC_UNIT_CLASS(oc);

    mc->regs = &c166_pecv1_debug_regs;
    mc->read = pec_read;
    mc->write = pec_write;
    uc->find_channel = pec_find_channel;
    uc->transfer = pec_transfer;
    RESETTABLE_CLASS(oc)->phases.hold = pec_reset_hold;
    DEVICE_CLASS(oc)->vmsd = &vmstate_pec;
    device_class_set_props(DEVICE_CLASS(oc), pec_properties);
}

static const TypeInfo pec_type = {
    .name = TYPE_C166_PEC,
    .parent = TYPE_IFX16_MODULE,
    .instance_size = sizeof(C166Pec),
    .instance_init = pec_init,
    .class_init = pec_class_init,
    .interfaces = (const InterfaceInfo[]) {
        { TYPE_IFX16_PEC_UNIT },
        { }
    },
};

static void pec_register_types(void) {
    type_register_static(&pec_type);
}

type_init(pec_register_types)
