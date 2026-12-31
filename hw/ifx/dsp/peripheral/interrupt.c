/* SPDX-License-Identifier: GPL-2.0-or-later */
#include "qemu/osdep.h"
#include "qemu/atomic.h"
#include "qemu/bitops.h"

#include "hw/ifx/dsp.h"
#include "hw/ifx/dsp/peripheral/internal.h"
#include "hw/ifx/dsp/peripheral/regs.h"

#define INTERRUPT_GROUP_STRIDE      (TEAK_INT_FINTB0 - TEAK_INT_FINTA0)
#define INTERRUPT_MAX_GROUP_COUNT   4
#define INTERRUPT_FLAG_REGISTER     TEAK_INT_FINTA0
#define INTERRUPT_ENABLE_REGISTER   TEAK_INT_EINTA0
#define INTERRUPT_RESET_REGISTER        TEAK_INT_RINTA0
#define INTERRUPT_SET_REGISTER      TEAK_INT_SINTA0
#define E001_FINTB0_VALID_MASK  0x07FF
#define E101_FINTB0_VALID_MASK  0x0FEF
#define INTERRUPT_ALL_FLAGS     0xFFFF

#define INTERRUPT_SOURCE_BITS   16

typedef struct DspIntLayout DspIntLayout;
typedef struct IfxDspInt IfxDspInt;

/* The registers of the groups come first, TOMCU follows them. */
struct DspIntLayout {
    size_t group_count;
    uint8_t group_lines[INTERRUPT_MAX_GROUP_COUNT];
    uint16_t mcu_interrupts;
};

struct IfxDspInt {
    DspPeripheral peripheral;
    const DspIntLayout *layout;
    uint16_t flags[INTERRUPT_MAX_GROUP_COUNT];
    uint16_t enable[INTERRUPT_MAX_GROUP_COUNT];
    uint8_t lines;
    qemu_irq core_irqs[DSP_CORE_IRQ_COUNT];
    qemu_irq mcu_irqs[IFX_DSP_MCU_INT_COUNT];
};

OBJECT_DECLARE_SIMPLE_TYPE(IfxDspInt, IFX_DSP_INT)

static const DspIntLayout INTERRUPT_V1_LAYOUT = {
    .group_count = TEAK_INT_TOMCU / INTERRUPT_GROUP_STRIDE,
    .group_lines = { 0, 0, 1, 2 },
    .mcu_interrupts = TEAK_INT_TOMCU_TOMCU0 | TEAK_INT_TOMCU_TOMCU1 | TEAK_INT_TOMCU_TOMCU2 | TEAK_INT_TOMCU_TOMCU3,
};
static const DspIntLayout INTERRUPT_V2_LAYOUT = {
    .group_count = TEAK_INTERRUPTv2_TOMCU / INTERRUPT_GROUP_STRIDE,
    .group_lines = { 0, 1, 2 },
    .mcu_interrupts = TEAK_INTERRUPTv2_TOMCU_TOMCU0 | TEAK_INTERRUPTv2_TOMCU_TOMCU1 | TEAK_INTERRUPTv2_TOMCU_TOMCU2,
};

static uint16_t dsp_int_valid_mask(const IfxDspInt *p, size_t group) {
    if (group != 1)
        return INTERRUPT_ALL_FLAGS;
    switch (p->peripheral.hardware_version) {
        case IFX_DSP_HW_VERSION_E001:
            return E001_FINTB0_VALID_MASK;
        case IFX_DSP_HW_VERSION_E101:
            return E101_FINTB0_VALID_MASK;
        default:
            return INTERRUPT_ALL_FLAGS;
    }
}

static uint8_t dsp_int_compute_lines(const IfxDspInt *p) {
    uint8_t lines = 0;

    for (size_t group = 0; group < p->layout->group_count; group++)
        if ((qatomic_read(&p->flags[group]) & qatomic_read(&p->enable[group])) != 0)
            lines |= BIT(p->layout->group_lines[group]);
    return lines;
}

static void dsp_int_update_lines(IfxDspInt *p) {
    uint8_t lines = dsp_int_compute_lines(p);
    uint8_t lines_to_drive = lines | p->lines;

    p->lines = lines;
    for (size_t i = 0; i < ARRAY_SIZE(p->core_irqs); i++)
        if ((lines_to_drive & BIT(i)) != 0)
            qemu_set_irq(p->core_irqs[i], (lines & BIT(i)) != 0);
}

static uint64_t dsp_int_read(void *opaque, hwaddr address, unsigned _size) {
    IfxDspInt *p = opaque;
    uint16_t offset = address / sizeof(uint16_t);
    uint16_t value = 0;

    if (offset < p->layout->group_count * INTERRUPT_GROUP_STRIDE) {
        size_t group = offset / INTERRUPT_GROUP_STRIDE;

        switch (offset % INTERRUPT_GROUP_STRIDE) {
            case INTERRUPT_FLAG_REGISTER:
                value = qatomic_read(&p->flags[group]);
                break;

            case INTERRUPT_ENABLE_REGISTER:
                value = qatomic_read(&p->enable[group]);
                break;
        }
    }

    dsp_peripheral_debug_io(&p->peripheral, offset, value, false);
    return value;
}

static void dsp_int_write(void *opaque, hwaddr address, uint64_t value, unsigned _size) {
    IfxDspInt *p = opaque;
    uint16_t offset = address / sizeof(uint16_t);

    dsp_peripheral_debug_io(&p->peripheral, offset, value, true);
    if (offset == p->layout->group_count * INTERRUPT_GROUP_STRIDE) {
        for (size_t i = 0; i < ARRAY_SIZE(p->mcu_irqs); i++)
            if ((value & p->layout->mcu_interrupts & BIT(i)) != 0)
                qemu_irq_pulse(p->mcu_irqs[i]);
        return;
    }
    if (offset >= p->layout->group_count * INTERRUPT_GROUP_STRIDE)
        return;

    size_t group = offset / INTERRUPT_GROUP_STRIDE;
    uint16_t bits = value & dsp_int_valid_mask(p, group);

    switch (offset % INTERRUPT_GROUP_STRIDE) {
        case INTERRUPT_ENABLE_REGISTER:
            qatomic_set(&p->enable[group], bits);
            break;

        case INTERRUPT_RESET_REGISTER:
            qatomic_and(&p->flags[group], (uint16_t) ~bits);
            break;

        case INTERRUPT_SET_REGISTER:
            qatomic_or(&p->flags[group], bits);
            break;
    }
    dsp_int_update_lines(p);
}

static const MemoryRegionOps dsp_int_mmio_ops = {
    .read = dsp_int_read,
    .write = dsp_int_write,
    .endianness = DEVICE_LITTLE_ENDIAN,
    .valid = {
        .min_access_size = 2,
        .max_access_size = 2,
    },
};

uint8_t dsp_int_get_lines(DeviceState *dev) {
    return dsp_int_compute_lines(IFX_DSP_INT(dev));
}

uint16_t dsp_int_get_flags(DeviceState *dev, size_t group) {
    IfxDspInt *p = IFX_DSP_INT(dev);

    g_assert(group < p->layout->group_count);
    return qatomic_read(&p->flags[group]);
}

uint16_t dsp_int_get_pending_flags(DeviceState *dev, size_t group) {
    IfxDspInt *p = IFX_DSP_INT(dev);

    g_assert(group < p->layout->group_count);
    return qatomic_read(&p->flags[group]) & qatomic_read(&p->enable[group]);
}

void dsp_int_set_flags(DeviceState *dev, size_t group, uint16_t flags) {
    IfxDspInt *p = IFX_DSP_INT(dev);

    g_assert(group < p->layout->group_count);
    qatomic_or(&p->flags[group], flags & dsp_int_valid_mask(p, group));
    dsp_int_update_lines(p);
}

static void dsp_int_source_input(void *opaque, int source, int level) {
    if (level)
        dsp_int_set_flags(opaque, source / INTERRUPT_SOURCE_BITS, BIT(source % INTERRUPT_SOURCE_BITS));
}

static void dsp_int_reset(DeviceState *dev) {
    IfxDspInt *p = IFX_DSP_INT(dev);

    memset(p->flags, 0, sizeof(p->flags));
    memset(p->enable, 0, sizeof(p->enable));
    dsp_int_update_lines(p);
}

static void dsp_int_init(Object *obj) {
    IfxDspInt *p = IFX_DSP_INT(obj);

    p->layout = &INTERRUPT_V1_LAYOUT;
    qdev_init_gpio_in_named(DEVICE(obj), dsp_int_source_input, "SOURCE",
        INTERRUPT_MAX_GROUP_COUNT * INTERRUPT_SOURCE_BITS);
    qdev_init_gpio_out_named(DEVICE(obj), p->core_irqs, "CORE", ARRAY_SIZE(p->core_irqs));
    qdev_init_gpio_out_named(DEVICE(obj), p->mcu_irqs, "TOMCU", ARRAY_SIZE(p->mcu_irqs));
}

static void dsp_int_v2_init(Object *obj) {
    IFX_DSP_INT(obj)->layout = &INTERRUPT_V2_LAYOUT;
}

static void dsp_int_class_init(ObjectClass *klass, const void *_data) {
    DspPeripheralClass *class = IFX_DSP_PERIPHERAL_CLASS(klass);

    class->mmio_ops = &dsp_int_mmio_ops;
    device_class_set_legacy_reset(DEVICE_CLASS(klass), dsp_int_reset);
}

static const TypeInfo dsp_int_info = {
    .name = TYPE_IFX_DSP_INT,
    .parent = TYPE_IFX_DSP_PERIPHERAL,
    .instance_size = sizeof(IfxDspInt),
    .instance_init = dsp_int_init,
    .class_init = dsp_int_class_init,
};

static const TypeInfo dsp_int_v2_info = {
    .name = TYPE_IFX_DSP_INT_V2,
    .parent = TYPE_IFX_DSP_INT,
    .instance_init = dsp_int_v2_init,
};

static void dsp_int_register_types(void) {
    type_register_static(&dsp_int_info);
    type_register_static(&dsp_int_v2_info);
}
type_init(dsp_int_register_types)
