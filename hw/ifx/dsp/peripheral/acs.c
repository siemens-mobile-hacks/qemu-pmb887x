/* SPDX-License-Identifier: GPL-2.0-or-later */
#include "qemu/osdep.h"

#include "hw/ifx/dsp/peripheral/internal.h"
#include "hw/ifx/dsp/peripheral/regs.h"

#define ACS_INPUT_COUNT 4
#define ACS_OUTPUT_COUNT 2

typedef struct AcsSums AcsSums;
typedef struct IfxDspAcs IfxDspAcs;

/* The candidates of the paths A and B for the metric of a new state. */
struct AcsSums {
    int16_t a;
    int16_t b;
};

/*
 * One step of a Viterbi decoder. The program writes the next metrics of the paths A and B, the branch metric and the
 * common metric to ext0-ext3, then reads the metrics of two new states from ext0 and ext1. Without ENABLE the unit keeps
 * its state: it ignores writes and steps, measured on hardware.
 */
struct IfxDspAcs {
    DspPeripheral peripheral;
    uint16_t control;
    uint16_t inputs[ACS_INPUT_COUNT];
    uint16_t path_a;
    uint16_t path_b;
    uint16_t metric_b;
    /* ext2 is the decision history or the best sum of the path A, ext3 is the best sum of the path B. */
    uint16_t ext2;
    uint16_t ext3;
};

#define TYPE_IFX_DSP_ACS    "ifx-dsp-acs"
OBJECT_DECLARE_SIMPLE_TYPE(IfxDspAcs, IFX_DSP_ACS)

static AcsSums acs_get_sums(const IfxDspAcs *p, size_t output) {
    uint16_t metric_a = p->inputs[2];
    uint16_t common = p->inputs[3];

    if (output == 0) {
        return (AcsSums) {
            .a = p->path_a + metric_a + common,
            .b = p->path_b - p->metric_b + common,
        };
    }
    return (AcsSums) {
        .a = p->path_a - metric_a - common,
        .b = p->path_b + p->metric_b - common,
    };
}

static uint16_t acs_get_maximum(const IfxDspAcs *p, size_t output) {
    AcsSums sums = acs_get_sums(p, output);

    return MAX(sums.a, sums.b);
}

static void acs_finish_step(IfxDspAcs *p) {
    for (size_t output = 0; output < ACS_OUTPUT_COUNT; output++) {
        AcsSums sums = acs_get_sums(p, output);

        if (p->control & TEAK_ACS_CTRL_DECISIONS) {
            p->ext2 = (p->ext2 << 1) | (sums.b > sums.a);
        } else {
            p->ext2 = MAX((int16_t) p->ext2, sums.a);
            p->ext3 = MAX((int16_t) p->ext3, sums.b);
        }
    }
    p->path_a = p->inputs[0];
    p->path_b = p->inputs[1];
}

static void acs_write_input(IfxDspAcs *p, size_t index, uint16_t value) {
    p->inputs[index] = value;
    if (index == 2 && (p->control & TEAK_ACS_CTRL_DECISIONS))
        p->metric_b = value;
}

static uint64_t acs_external_read(void *opaque, hwaddr address, unsigned _size) {
    IfxDspAcs *p = opaque;
    uint16_t value;

    switch (address / sizeof(uint16_t)) {
        case 0:
            return acs_get_maximum(p, 0);
        case 1:
            value = acs_get_maximum(p, 1);
            if (p->control & TEAK_ACS_CTRL_ENABLE)
                acs_finish_step(p);
            return value;
        case 2:
            return p->ext2;
        case 3:
            return p->ext3;
    }
    g_assert_not_reached();
}

static void acs_external_write(void *opaque, hwaddr address, uint64_t value, unsigned _size) {
    IfxDspAcs *p = opaque;

    if (p->control & TEAK_ACS_CTRL_ENABLE)
        acs_write_input(p, address / sizeof(uint16_t), value);
}

static const MemoryRegionOps acs_external_ops = {
    .read = acs_external_read,
    .write = acs_external_write,
    .endianness = DEVICE_LITTLE_ENDIAN,
    .valid = {
        .min_access_size = 2,
        .max_access_size = 2,
    },
};

static uint64_t acs_read(void *opaque, hwaddr address, unsigned _size) {
    IfxDspAcs *p = opaque;
    uint16_t offset = address / sizeof(uint16_t);
    uint16_t value = 0;

    switch (offset) {
        case TEAK_ACS_CTRL:
            value = p->control;
            break;

        case TEAK_ACS_METRIC_B:
            value = p->metric_b;
            break;

        case TEAK_ACS_PATH_A:
            value = p->path_a;
            break;

        case TEAK_ACS_PATH_B:
            value = p->path_b;
            break;
    }

    dsp_peripheral_debug_io(&p->peripheral, offset, value, false);
    return value;
}

static void acs_write(void *opaque, hwaddr address, uint64_t value, unsigned _size) {
    IfxDspAcs *p = opaque;
    uint16_t offset = address / sizeof(uint16_t);

    dsp_peripheral_debug_io(&p->peripheral, offset, value, true);
    if (offset != TEAK_ACS_CTRL && !(p->control & TEAK_ACS_CTRL_ENABLE))
        return;
    switch (offset) {
        case TEAK_ACS_CTRL:
            p->control = value;
            break;

        case TEAK_ACS_IN0:
        case TEAK_ACS_IN1:
        case TEAK_ACS_IN2:
        case TEAK_ACS_IN3:
            acs_write_input(p, offset - TEAK_ACS_IN0, value);
            break;

        case TEAK_ACS_OUT2_INIT:
            p->ext2 = value;
            break;

        case TEAK_ACS_OUT3_INIT:
            p->ext3 = value;
            break;

        case TEAK_ACS_METRIC_B:
            p->metric_b = value;
            break;

        case TEAK_ACS_PATH_A:
            p->path_a = value;
            break;

        case TEAK_ACS_PATH_B:
            p->path_b = value;
            break;
    }
}

static const MemoryRegionOps acs_mmio_ops = {
    .read = acs_read,
    .write = acs_write,
    .endianness = DEVICE_LITTLE_ENDIAN,
    .valid = {
        .min_access_size = 2,
        .max_access_size = 2,
    },
};

static void acs_reset(DeviceState *dev) {
    IfxDspAcs *p = IFX_DSP_ACS(dev);

    p->control = 0;
    memset(p->inputs, 0, sizeof(p->inputs));
    p->path_a = 0;
    p->path_b = 0;
    p->metric_b = 0;
    p->ext2 = 0;
    p->ext3 = 0;
}

static void acs_class_init(ObjectClass *klass, const void *_data) {
    DspPeripheralClass *class = IFX_DSP_PERIPHERAL_CLASS(klass);

    class->mmio_ops = &acs_mmio_ops;
    class->external_ops = &acs_external_ops;
    class->external_count = ACS_INPUT_COUNT;
    device_class_set_legacy_reset(DEVICE_CLASS(klass), acs_reset);
}

static const TypeInfo acs_info = {
    .name = TYPE_IFX_DSP_ACS,
    .parent = TYPE_IFX_DSP_PERIPHERAL,
    .instance_size = sizeof(IfxDspAcs),
    .class_init = acs_class_init,
};

static void acs_register_types(void) {
    type_register_static(&acs_info);
}
type_init(acs_register_types)
