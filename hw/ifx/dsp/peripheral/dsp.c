/* SPDX-License-Identifier: GPL-2.0-or-later */
#include "qemu/osdep.h"
#include "qemu/bitops.h"

#include "hw/ifx/dsp/peripheral/internal.h"
#include "hw/ifx/dsp/peripheral/regs.h"

#define DSP_OUTPUT_MASK     (TEAK_DSP_DSPOUT_DSPOUT0 | TEAK_DSP_DSPOUT_DSPOUT1 | TEAK_DSP_DSPOUT_DSPOUT2)
#define DSP_INPUT_COUNT     2
#define DSP_OUTPUT_COUNT    3

typedef struct IfxDspControl IfxDspControl;

struct IfxDspControl {
    DspPeripheral peripheral;
    uint16_t debug;
    uint16_t page;
    uint16_t inputs;
    uint16_t outputs;
    qemu_irq output_irqs[DSP_OUTPUT_COUNT];
};

#define TYPE_IFX_DSP_CONTROL    "ifx-dsp-control"
#define TYPE_IFX_DSP_CONTROL_V3 "ifx-dsp-control-v3"
OBJECT_DECLARE_SIMPLE_TYPE(IfxDspControl, IFX_DSP_CONTROL)

static void control_handle_input(void *opaque, int n, int level) {
    IfxDspControl *p = opaque;
    p->inputs = deposit32(p->inputs, n, 1, level != 0);
}

static void control_set_outputs(IfxDspControl *p, uint16_t outputs) {
    uint16_t changed = outputs ^ p->outputs;

    p->outputs = outputs;
    for (size_t i = 0; i < ARRAY_SIZE(p->output_irqs); i++)
        if ((changed & BIT(i)) != 0)
            qemu_set_irq(p->output_irqs[i], (outputs & BIT(i)) != 0);
}

static void control_reset(DeviceState *dev) {
    IfxDspControl *p = IFX_DSP_CONTROL(dev);

    p->debug = 0;
    p->page = 0;
    control_set_outputs(p, 0);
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
            value = p->outputs | (p->inputs << TEAK_DSP_DSPOUT_DSPIN0_SHIFT);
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

        case TEAK_DSP_DSPOUT:
            control_set_outputs(p, value & DSP_OUTPUT_MASK);
            break;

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

static void control_init(Object *obj) {
    IfxDspControl *p = IFX_DSP_CONTROL(obj);

    qdev_init_gpio_in_named(DEVICE(obj), control_handle_input, "DSPIN", DSP_INPUT_COUNT);
    qdev_init_gpio_out_named(DEVICE(obj), p->output_irqs, "DSPOUT", ARRAY_SIZE(p->output_irqs));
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
    .instance_init = control_init,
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
