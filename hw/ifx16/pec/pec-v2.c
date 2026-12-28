/* SPDX-License-Identifier: GPL-2.0-or-later */
#include "qemu/osdep.h"
#include "cpu.h"
#include "hw/core/irq.h"
#include "hw/core/qdev-properties.h"
#include "hw/ifx16/mod.h"
#include "hw/ifx16/pec.h"
#include "migration/vmstate.h"
#include "regs-v2.h"
#include "transfer.h"

#define TYPE_C166S_PEC "c166s-pec"
OBJECT_DECLARE_SIMPLE_TYPE(C166sPec, C166S_PEC)

#define PEC_CHANNEL_COUNT 16
#define PEC_PAIR_COUNT (PEC_CHANNEL_COUNT / 2)
#define PEC_LONG_CHANNEL_COUNT 8
#define PEC_SUBNODE_COUNT 2
#define PEC_SUBNODE_ENABLES 0x5555
#define PEC_FIRST_LEVEL 8
#define PEC_COUNT_CONTINUOUS 0xFF
#define PEC_LONG_COUNT_CONTINUOUS 0xFFFF

typedef struct PecChannel {
    uint16_t pecc;
    uint16_t pecsn;
    uint16_t pecxc;
} PecChannel;

struct C166sPec {
    Ifx16Module parent_obj;

    C166CPU *cpu;
    qemu_irq update;
    qemu_irq irq;
    PecChannel channels[PEC_CHANNEL_COUNT];
    /* The odd channel of a linked pair serves the requests of the even one. */
    bool is_odd_active[PEC_PAIR_COUNT];
    uint16_t subnodes[PEC_SUBNODE_COUNT];
};

static uint32_t pointer_address(int channel) {
    if (channel < 8)
        return 0xFCE0 + channel * 4;
    if (channel < 12)
        return 0xFCD0 + (channel - 8) * 4;
    return 0xFCC0 + (channel - 12) * 4;
}

static bool has_long_count(int channel) {
    return channel < PEC_LONG_CHANNEL_COUNT && !(channel & 1);
}

static uint32_t remaining_count(const PecChannel *channel) {
    return channel->pecc & PECv2_PECC0__PT ? channel->pecxc : channel->pecc & PECv2_PECC0__COUNT;
}

static int active_channel(const C166sPec *p, int channel) {
    return !(channel & 1) && p->is_odd_active[channel / 2] ? channel + 1 : channel;
}

/* The level of a request is 1:~PLEV:x.2 and its group is x.3:x.1:x.0 for the channel x. */
static int pec_find_channel(Ifx16PecUnit *unit, uint32_t level, uint32_t group) {
    C166sPec *p = C166S_PEC(unit);

    if (level < PEC_FIRST_LEVEL)
        return PEC_CHANNEL_NONE;

    int requested = ((group & 4) << 1) | ((level & 1) << 2) | (group & 3);
    int channel = active_channel(p, requested);
    uint32_t requested_plev = ~(level >> 1) & 3;
    uint32_t plev = (p->channels[requested].pecc & PECv2_PECC0__PLEV) >> PECv2_PECC0__PLEV_SHIFT;

    if (plev != requested_plev)
        return PEC_CHANNEL_NONE;
    return remaining_count(&p->channels[channel]) ? channel : PEC_CHANNEL_NONE;
}

static void consume_count(PecChannel *channel) {
    if (channel->pecc & PECv2_PECC0__PT) {
        if (channel->pecxc != PEC_LONG_COUNT_CONTINUOUS)
            channel->pecxc--;
    } else if ((channel->pecc & PECv2_PECC0__COUNT) != PEC_COUNT_CONTINUOUS) {
        channel->pecc--;
    }
}

static void write_subnode(C166sPec *p, int index, uint16_t value) {
    uint16_t new_flags = value & ~p->subnodes[index];

    /* Enabling a channel does not bring its old end back. */
    p->subnodes[index] = value;
    if ((new_flags >> 1) & value & PEC_SUBNODE_ENABLES)
        qemu_irq_pulse(p->irq);
}

static void indicate_end(C166sPec *p, int channel) {
    int index = channel / 8;

    write_subnode(p, index, p->subnodes[index] | (2 << ((channel % 8) * 2)));
}

static void switch_linked_channel(C166sPec *p, int channel) {
    bool is_partner_linked = p->channels[channel ^ 1].pecc & PECv2_PECC0__CL;

    p->channels[channel].pecc &= ~PECv2_PECC0__CL;
    p->is_odd_active[channel / 2] = !(channel & 1) && is_partner_linked;
}

static enum PecTransferResult pec_transfer(Ifx16PecUnit *unit, int index, bool *is_misaligned) {
    C166sPec *p = C166S_PEC(unit);
    PecChannel *channel = &p->channels[index];
    PecMove move = {
        .pointers = pointer_address(index),
        .source_segment = channel->pecsn & PECv2_PECSN0__SRC,
        .target_segment = (channel->pecsn & PECv2_PECSN0__DST) >> PECv2_PECSN0__DST_SHIFT,
        .is_byte = channel->pecc & PECv2_PECC0__BWT,
        .increments_source = channel->pecc & PECv2_PECC0__INC_SRC,
        .increments_target = channel->pecc & PECv2_PECC0__INC_DST,
    };

    if (!remaining_count(channel) || !pec_execute_move(p->cpu, &move, is_misaligned))
        return PEC_TRANSFER_FINISHED;

    consume_count(channel);
    if (remaining_count(channel))
        return PEC_TRANSFER_SERVED;

    if (channel->pecc & PECv2_PECC0__CL) {
        switch_linked_channel(p, index);
        indicate_end(p, index);
        return PEC_TRANSFER_SERVED;
    }
    if (channel->pecc & PECv2_PECC0__EOPINT) {
        indicate_end(p, index);
        return PEC_TRANSFER_SERVED;
    }
    return PEC_TRANSFER_FINISHED;
}

static int channel_at(uint32_t offset, uint32_t block, int first_channel) {
    return first_channel + (offset - block) / 2;
}

/* Finds the channel of a PECC register. */
static int find_control_channel(uint32_t offset) {
    switch (offset) {
        case PECv2_PECC0_0 ... PECv2_PECC0_7:
            return channel_at(offset, PECv2_PECC0_0, 0);
        case PECv2_PECC8_0 ... PECv2_PECC8_3:
            return channel_at(offset, PECv2_PECC8_0, 8);
        case PECv2_PECC12_0 ... PECv2_PECC12_3:
            return channel_at(offset, PECv2_PECC12_0, 12);
    }
    return PEC_CHANNEL_NONE;
}

/* Finds the register in the channel state, NULL for the subnode registers. */
static uint16_t *find_channel_register(C166sPec *p, uint32_t offset) {
    int control_channel = find_control_channel(offset);

    if (control_channel != PEC_CHANNEL_NONE)
        return &p->channels[control_channel].pecc;

    switch (offset) {
        case PECv2_PECXC8_0 ... PECv2_PECXC8_3:
            return &p->channels[8 + (offset - PECv2_PECXC8_0)].pecxc;
        case PECv2_PECSN12_0 ... PECv2_PECSN12_3:
            return &p->channels[channel_at(offset, PECv2_PECSN12_0, 12)].pecsn;
        case PECv2_PECSN0_0 ... PECv2_PECSN0_7:
            return &p->channels[channel_at(offset, PECv2_PECSN0_0, 0)].pecsn;
        case PECv2_PECSN8_0 ... PECv2_PECSN8_3:
            return &p->channels[channel_at(offset, PECv2_PECSN8_0, 8)].pecsn;
        case PECv2_PECXC0_0 ... PECv2_PECXC0_3:
            return &p->channels[offset - PECv2_PECXC0_0].pecxc;
    }
    return NULL;
}

static void write_control(C166sPec *p, int index, uint32_t value) {
    if ((value & PECv2_PECC0__INC) == PECv2_PECC0__INC)
        value &= ~PECv2_PECC0__INC_DST;
    p->channels[index].pecc = has_long_count(index) ? value : value & ~PECv2_PECC0__PT;
    if ((index & 1) && !(value & PECv2_PECC0__CL))
        p->is_odd_active[index / 2] = false;
}

static uint32_t pec_read(Ifx16Module *module, uint32_t offset) {
    C166sPec *p = C166S_PEC(module);
    const uint16_t *reg = find_channel_register(p, offset);

    if (reg)
        return *reg;
    return p->subnodes[offset == PECv2_PECXISNC];
}

static void pec_write(Ifx16Module *module, uint32_t offset, uint32_t value) {
    C166sPec *p = C166S_PEC(module);
    int control_channel = find_control_channel(offset);
    uint16_t *reg = find_channel_register(p, offset);

    if (!reg) {
        write_subnode(p, offset == PECv2_PECXISNC, value);
        return;
    }

    if (control_channel != PEC_CHANNEL_NONE) {
        write_control(p, control_channel, value);
    } else {
        *reg = value;
    }
    qemu_irq_pulse(p->update);
}

static void pec_reset_hold(Object *obj, ResetType _type) {
    C166sPec *p = C166S_PEC(obj);

    memset(p->channels, 0, sizeof(p->channels));
    memset(p->is_odd_active, 0, sizeof(p->is_odd_active));
    memset(p->subnodes, 0, sizeof(p->subnodes));
}

static void pec_init(Object *obj) {
    C166sPec *p = C166S_PEC(obj);

    qdev_init_gpio_out_named(DEVICE(obj), &p->update, "UPDATE", 1);
    qdev_init_gpio_out_named(DEVICE(obj), &p->irq, "irq", 1);
}

static const VMStateDescription vmstate_pec_channel = {
    .name = "c166s-pec/channel",
    .version_id = 1,
    .minimum_version_id = 1,
    .fields = (const VMStateField[]) {
        VMSTATE_UINT16(pecc, PecChannel),
        VMSTATE_UINT16(pecsn, PecChannel),
        VMSTATE_UINT16(pecxc, PecChannel),
        VMSTATE_END_OF_LIST()
    }
};

static const VMStateDescription vmstate_pec = {
    .name = TYPE_C166S_PEC,
    .version_id = 1,
    .minimum_version_id = 1,
    .fields = (const VMStateField[]) {
        VMSTATE_STRUCT_ARRAY(channels, C166sPec, PEC_CHANNEL_COUNT, 1, vmstate_pec_channel, PecChannel),
        VMSTATE_BOOL_ARRAY(is_odd_active, C166sPec, PEC_PAIR_COUNT),
        VMSTATE_UINT16_ARRAY(subnodes, C166sPec, PEC_SUBNODE_COUNT),
        VMSTATE_END_OF_LIST()
    }
};

static const Property pec_properties[] = {
    DEFINE_PROP_LINK("cpu", C166sPec, cpu, TYPE_C166_CPU, C166CPU *),
};

static void pec_class_init(ObjectClass *oc, const void *_data) {
    Ifx16ModuleClass *mc = IFX16_MODULE_CLASS(oc);
    Ifx16PecUnitClass *uc = IFX16_PEC_UNIT_CLASS(oc);

    mc->regs = &c166_pecv2_debug_regs;
    mc->read = pec_read;
    mc->write = pec_write;
    uc->find_channel = pec_find_channel;
    uc->transfer = pec_transfer;
    RESETTABLE_CLASS(oc)->phases.hold = pec_reset_hold;
    DEVICE_CLASS(oc)->vmsd = &vmstate_pec;
    device_class_set_props(DEVICE_CLASS(oc), pec_properties);
}

static const TypeInfo pec_type = {
    .name = TYPE_C166S_PEC,
    .parent = TYPE_IFX16_MODULE,
    .instance_size = sizeof(C166sPec),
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
