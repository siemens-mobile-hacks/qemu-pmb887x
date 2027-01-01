/* SPDX-License-Identifier: GPL-2.0-or-later */
#include "qemu/osdep.h"
#include "hw/core/irq.h"
#include "hw/core/sysbus.h"
#include "hw/ti/tipb.h"
#include "system/debug-channel.h"

#include "regs.h"

#define TYPE_TI_IH "ti-ih"
OBJECT_DECLARE_SIMPLE_TYPE(TiIh, TI_IH)

#define IH_LINES 32
#define IH_ILR(n) (IH_ILR0 + ((n) * 4))

enum IhOutput {
    IH_OUTPUT_IRQ,
    IH_OUTPUT_FIQ,
    IH_OUTPUTS,
};

struct TiIh {
    SysBusDevice parent_obj;
    MemoryRegion mmio;
    DebugChannel dbg;
    TiTipbPort tipb;
    qemu_irq output[IH_OUTPUTS];

    uint32_t levels;
    uint32_t itr;
    uint32_t mir;
    uint32_t ilr[IH_LINES];
    /* SPRU671 Table 75: after an output is raised, the next one needs the NEW_IRQ_AGR or NEW_FIQ_AGR write. */
    bool is_raised[IH_OUTPUTS];
    uint32_t sir[IH_OUTPUTS];
};

static bool ih_is_edge_triggered(TiIh *p, int line) {
    return !(p->ilr[line] & IH_ILR_SENS_EDGE);
}

static uint32_t ih_get_level_lines(TiIh *p) {
    uint32_t lines = 0;

    for (int line = 0; line < IH_LINES; line++) {
        if (!ih_is_edge_triggered(p, line))
            lines |= BIT(line);
    }
    return lines;
}

static enum IhOutput ih_get_output(TiIh *p, int line) {
    return (p->ilr[line] & IH_ILR_FIQ) ? IH_OUTPUT_FIQ : IH_OUTPUT_IRQ;
}

/* The pending unmasked line with the lowest PRIORITY value wins; a lower line number breaks ties. */
static int ih_find_winner(TiIh *p, enum IhOutput output) {
    uint32_t pending = p->itr & ~p->mir;
    int winner = -1;

    for (int line = 0; line < IH_LINES; line++) {
        if (!(pending & BIT(line)) || ih_get_output(p, line) != output)
            continue;
        if (winner < 0 || (p->ilr[line] & IH_ILR_PRIORITY) < (p->ilr[winner] & IH_ILR_PRIORITY))
            winner = line;
    }
    return winner;
}

static void ih_update(TiIh *p) {
    for (int output = 0; output < IH_OUTPUTS; output++) {
        if (p->is_raised[output])
            continue;

        int winner = ih_find_winner(p, output);
        if (winner < 0)
            continue;
        p->sir[output] = winner;
        p->is_raised[output] = true;
        qemu_irq_raise(p->output[output]);
    }
}

static void ih_write_control(TiIh *p, uint32_t value) {
    static const uint32_t agreements[IH_OUTPUTS] = { IH_CONTROL_REG_NEW_IRQ_AGR, IH_CONTROL_REG_NEW_FIQ_AGR };

    for (int output = 0; output < IH_OUTPUTS; output++) {
        if (!(value & agreements[output]))
            continue;
        p->is_raised[output] = false;
        p->sir[output] = 0;
        qemu_irq_lower(p->output[output]);
    }
    ih_update(p);
}

/* SPRU671 Tables 73 and 74: reading the source register acknowledges an edge-triggered interrupt. */
static uint32_t ih_read_sir(TiIh *p, enum IhOutput output) {
    uint32_t line = p->sir[output];

    if (p->is_raised[output] && ih_is_edge_triggered(p, line))
        p->itr &= ~BIT(line);
    return line;
}

static void ih_handle_input(void *opaque, int line, int level) {
    TiIh *p = opaque;
    bool was_asserted = p->levels & BIT(line);

    p->levels = deposit32(p->levels, line, 1, level);
    if (ih_is_edge_triggered(p, line)) {
        if (level && !was_asserted)
            p->itr |= BIT(line);
    } else {
        p->itr = deposit32(p->itr, line, 1, level);
    }
    ih_update(p);
}

static uint64_t ih_io_read(void *opaque, hwaddr addr, unsigned _size) {
    TiIh *p = opaque;

    switch (addr) {
        case IH_ITR:
            return p->itr;
        case IH_MIR:
            return p->mir;
        case IH_SIR_IRQ_CODE:
            return ih_read_sir(p, IH_OUTPUT_IRQ);
        case IH_SIR_FIQ_CODE:
            return ih_read_sir(p, IH_OUTPUT_FIQ);
        case IH_ILR0 ... IH_ILR(IH_LINES - 1):
            return p->ilr[(addr - IH_ILR0) / 4];
        default:
            return 0;
    }
}

static void ih_io_write(void *opaque, hwaddr addr, uint64_t value, unsigned _size) {
    TiIh *p = opaque;

    switch (addr) {
        case IH_ITR:
            /* SPRU671 Table 71: writing 0 clears a request; a still active level-sensitive line requests again. */
            p->itr = (p->itr & value) | (p->levels & ih_get_level_lines(p));
            ih_update(p);
            break;
        case IH_MIR:
            p->mir = value;
            ih_update(p);
            break;
        case IH_CONTROL_REG:
            ih_write_control(p, value);
            break;
        case IH_ILR0 ... IH_ILR(IH_LINES - 1):
            p->ilr[(addr - IH_ILR0) / 4] = value;
            p->itr |= p->levels & ih_get_level_lines(p);
            ih_update(p);
            break;
        case IH_ISR:
            for (int line = 0; line < IH_LINES; line++) {
                if ((value & BIT(line)) && ih_is_edge_triggered(p, line))
                    p->itr |= BIT(line);
            }
            ih_update(p);
            break;
        default:
            break;
    }
}

static const MemoryRegionOps ih_io_ops = {
    .read = ih_io_read,
    .write = ih_io_write,
    .endianness = DEVICE_NATIVE_ENDIAN,
    .valid = {
        .min_access_size = 1,
        .max_access_size = 4,
    },
};

static void ih_init(Object *obj) {
    TiIh *p = TI_IH(obj);

    memory_region_init_io(&p->mmio, obj, &ih_io_ops, p, TYPE_TI_IH, IH_IO_SIZE);
    ti_tipb_port_init(&p->tipb, &p->mmio, &p->dbg);
    ti_tipb_port_add_clock(&p->tipb, DEVICE(obj), "TIPB_CK");
    sysbus_init_mmio(SYS_BUS_DEVICE(obj), &p->mmio);
    for (int output = 0; output < IH_OUTPUTS; output++)
        sysbus_init_irq(SYS_BUS_DEVICE(obj), &p->output[output]);
    qdev_init_gpio_in(DEVICE(obj), ih_handle_input, IH_LINES);
}

static void ih_realize(DeviceState *dev, Error **_errp) {
    TiIh *p = TI_IH(dev);

    debug_channel_init_device_regs(&p->dbg, dev, &ti_ih_debug_regs);
    debug_channel_attach_mr(&p->dbg, &p->mmio, 0);
    ti_tipb_port_realize(&p->tipb);
}

/* SPRU671 Table 70 */
static void ih_reset_hold(Object *obj, ResetType _type) {
    TiIh *p = TI_IH(obj);

    p->itr = 0;
    p->mir = 0xFFFFFFFF;
    memset(p->ilr, 0, sizeof(p->ilr));
    for (int output = 0; output < IH_OUTPUTS; output++) {
        p->is_raised[output] = false;
        p->sir[output] = 0;
        qemu_irq_lower(p->output[output]);
    }
}

static void ih_class_init(ObjectClass *klass, const void *_data) {
    DeviceClass *dc = DEVICE_CLASS(klass);

    dc->realize = ih_realize;
    RESETTABLE_CLASS(klass)->phases.hold = ih_reset_hold;
}

static const TypeInfo ih_types[] = {
    {
        .name = TYPE_TI_IH,
        .parent = TYPE_SYS_BUS_DEVICE,
        .instance_size = sizeof(TiIh),
        .instance_init = ih_init,
        .class_init = ih_class_init,
    },
};

DEFINE_TYPES(ih_types)
