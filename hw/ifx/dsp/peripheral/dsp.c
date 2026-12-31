/* SPDX-License-Identifier: GPL-2.0-or-later */
#include "qemu/osdep.h"
#include "qemu/atomic.h"
#include "qemu/bitops.h"

#include "hw/ifx/dsp/peripheral/internal.h"
#include "hw/ifx/dsp/peripheral/regs.h"

#define DSP_OUTPUT_MASK (TEAK_DSP_DSPOUT_DSPOUT0 | TEAK_DSP_DSPOUT_DSPOUT1 | TEAK_DSP_DSPOUT_DSPOUT2)
#define DSP_INPUT_COUNT 2

typedef struct IfxDspControl IfxDspControl;

struct IfxDspControl {
    DspPeripheral peripheral;
    uint16_t debug;
    uint16_t page;
    uint16_t inputs;
    uint16_t outputs;
    uint16_t output_events;
};

OBJECT_DECLARE_SIMPLE_TYPE(IfxDspControl, IFX_DSP_CONTROL)

static void control_reset(DeviceState *dev) {
    IfxDspControl *p = IFX_DSP_CONTROL(dev);

    p->debug = 0;
    p->page = 0;
    qatomic_set(&p->outputs, 0);
    qatomic_set(&p->output_events, 0);
    dsp_runtime_set_page(p->peripheral.runtime, 0);
    dsp_runtime_set_core_disabled(p->peripheral.runtime, false);
}

static uint64_t control_read(void *opaque, hwaddr address, unsigned _size) {
    IfxDspControl *p = opaque;
    uint16_t offset = address / sizeof(uint16_t);
    uint16_t value = 0;

    switch (offset) {
        case TEAK_DSP_ID:
            value = p->peripheral.hardware_version;
            break;

        case TEAK_DSP_DEBUG:
            break;

        case TEAK_DSP_PAGE:
            value = p->page;
            break;

        case TEAK_DSP_DSPOUT:
            value = qatomic_read(&p->outputs) |
                qatomic_read(&p->inputs) << TEAK_DSP_DSPOUT_DSPIN0_SHIFT;
            break;
    }

    dsp_peripheral_debug_io(&p->peripheral, offset, value, false);
    return value;
}

static void control_write(void *opaque, hwaddr address, uint64_t value, unsigned _size) {
    IfxDspControl *p = opaque;
    uint16_t offset = address / sizeof(uint16_t);

    switch (offset) {
        case TEAK_DSP_CTRL:
            dsp_runtime_set_core_disabled(p->peripheral.runtime, true);
            break;

        case TEAK_DSP_DSPOUT: {
            uint16_t outputs = value & DSP_OUTPUT_MASK;
            uint16_t changed = outputs ^ qatomic_read(&p->outputs);

            qatomic_set(&p->outputs, outputs);
            qatomic_or(&p->output_events, changed);
            break;
        }

        case TEAK_DSP_PAGE:
            p->page = value;
            dsp_runtime_set_page(p->peripheral.runtime, value);
            break;
    }

    dsp_peripheral_debug_io(&p->peripheral, offset, value, true);
}

static const MemoryRegionOps control_mmio_ops = {
    .read = control_read,
    .write = control_write,
    .endianness = DEVICE_LITTLE_ENDIAN,
    .valid = {
        .min_access_size = 2,
        .max_access_size = 2,
    },
};

static uint64_t control_v3_read(void *opaque, hwaddr address, unsigned _size) {
    IfxDspControl *p = opaque;
    uint16_t offset = address / sizeof(uint16_t);
    uint16_t value = 0;

    switch (offset) {
        case TEAK_DSPv3_DEBUG:
            value = p->debug;
            break;

        case TEAK_DSPv3_ID:
            value = p->peripheral.hardware_version;
            break;
    }

    dsp_peripheral_debug_io(&p->peripheral, offset, value, false);
    return value;
}

static void control_v3_write(void *opaque, hwaddr address, uint64_t value, unsigned _size) {
    IfxDspControl *p = opaque;
    uint16_t offset = address / sizeof(uint16_t);

    switch (offset) {
        case TEAK_DSPv3_DEBUG:
            p->debug = value;
            break;

        case TEAK_DSPv3_CTRL:
            if ((value & TEAK_DSPv3_CTRL_DSPDIS) != 0)
                dsp_runtime_set_core_disabled(p->peripheral.runtime, true);
            break;
    }

    dsp_peripheral_debug_io(&p->peripheral, offset, value, true);
}

static const MemoryRegionOps control_v3_mmio_ops = {
    .read = control_v3_read,
    .write = control_v3_write,
    .endianness = DEVICE_LITTLE_ENDIAN,
    .valid = {
        .min_access_size = 2,
        .max_access_size = 2,
    },
};

int control_set_input(DeviceState *dev, size_t index, bool level) {
    IfxDspControl *p = IFX_DSP_CONTROL(dev);
    uint16_t mask;
    uint16_t old_inputs;

    g_assert(index < DSP_INPUT_COUNT);
    mask = (uint16_t) BIT(index);
    old_inputs = qatomic_read(&p->inputs);

    if (((old_inputs & mask) != 0) == level)
        return 0;

    if (level) {
        qatomic_or(&p->inputs, mask);
        return 1;
    }
    qatomic_and(&p->inputs, (uint16_t) ~mask);
    return -1;
}

uint16_t control_get_outputs(DeviceState *dev) {
    IfxDspControl *p = IFX_DSP_CONTROL(dev);
    return qatomic_read(&p->outputs);
}

uint16_t control_take_output_events(DeviceState *dev) {
    IfxDspControl *p = IFX_DSP_CONTROL(dev);
    return qatomic_xchg(&p->output_events, 0);
}

static void control_class_init(ObjectClass *klass, const void *_data) {
    DspPeripheralClass *class = IFX_DSP_PERIPHERAL_CLASS(klass);

    class->mmio_ops = &control_mmio_ops;
    device_class_set_legacy_reset(DEVICE_CLASS(klass), control_reset);
}

static void control_v3_class_init(ObjectClass *klass, const void *_data) {
    IFX_DSP_PERIPHERAL_CLASS(klass)->mmio_ops = &control_v3_mmio_ops;
}

static const TypeInfo control_info = {
    .name = TYPE_IFX_DSP_CONTROL,
    .parent = TYPE_IFX_DSP_PERIPHERAL,
    .instance_size = sizeof(IfxDspControl),
    .class_init = control_class_init,
};

static const TypeInfo control_v3_info = {
    .name = TYPE_IFX_DSP_CONTROL_V3,
    .parent = TYPE_IFX_DSP_CONTROL,
    .class_init = control_v3_class_init,
};

static void control_register_types(void) {
    type_register_static(&control_info);
    type_register_static(&control_v3_info);
}
type_init(control_register_types)
