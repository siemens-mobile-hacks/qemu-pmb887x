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

#define INTERRUPT_GROUP_FLAG_COUNT  16
#define INTERRUPT_CORE_LINE_COUNT   3

typedef struct DspIntLayout DspIntLayout;
typedef struct DspIntInputs DspIntInputs;
typedef struct IfxDspInt IfxDspInt;
typedef struct IfxDspIntClass IfxDspIntClass;

/* The registers of the groups come first, TOMCU follows them. */
struct DspIntLayout {
    size_t group_count;
    const char *group_names[INTERRUPT_MAX_GROUP_COUNT];
    uint8_t group_lines[INTERRUPT_MAX_GROUP_COUNT];
    uint16_t mcu_interrupts;
};

/* The signals that set the flags of a group at their edges. */
struct DspIntInputs {
    IfxDspInt *unit;
    size_t group;
};

struct IfxDspInt {
    DspPeripheral peripheral;
    const DspIntLayout *layout;
    DspIntInputs inputs[INTERRUPT_MAX_GROUP_COUNT];
    uint16_t flags[INTERRUPT_MAX_GROUP_COUNT];
    uint16_t enable[INTERRUPT_MAX_GROUP_COUNT];
    uint8_t lines;
    qemu_irq core_irqs[INTERRUPT_CORE_LINE_COUNT];
    qemu_irq mcu_irqs[IFX_DSP_MCU_INT_COUNT];
};

struct IfxDspIntClass {
    DspPeripheralClass parent_class;
    const DspIntLayout *layout;
};

#define TYPE_IFX_DSP_INT    "ifx-dsp-int"
#define TYPE_IFX_DSP_INT_V2 "ifx-dsp-int-v2"
OBJECT_DECLARE_TYPE(IfxDspInt, IfxDspIntClass, IFX_DSP_INT)

static const DspIntLayout INTERRUPT_V1_LAYOUT = {
    .group_count = TEAK_INT_TOMCU / INTERRUPT_GROUP_STRIDE,
    .group_names = { "FINTA0", "FINTB0", "FINT1", "FINT2" },
    .group_lines = { 0, 0, 1, 2 },
    .mcu_interrupts = TEAK_INT_TOMCU_TOMCU0 | TEAK_INT_TOMCU_TOMCU1 | TEAK_INT_TOMCU_TOMCU2 | TEAK_INT_TOMCU_TOMCU3,
};
static const DspIntLayout INTERRUPT_V2_LAYOUT = {
    .group_count = TEAK_INTERRUPTv2_TOMCU / INTERRUPT_GROUP_STRIDE,
    .group_names = { "FINT0", "FINT1", "FINT2" },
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

static void dsp_int_set_flag(const DspIntInputs *inputs, int flag) {
    IfxDspInt *p = inputs->unit;

    qatomic_or(&p->flags[inputs->group], BIT(flag) & dsp_int_valid_mask(p, inputs->group));
    dsp_int_update_lines(p);
}

/* A driver reports only changes of its line, so a level means an edge. */
static void dsp_int_handle_rise(void *opaque, int flag, int level) {
    if (level)
        dsp_int_set_flag(opaque, flag);
}

static void dsp_int_handle_fall(void *opaque, int flag, int level) {
    if (!level)
        dsp_int_set_flag(opaque, flag);
}

static void dsp_int_reset(DeviceState *dev) {
    IfxDspInt *p = IFX_DSP_INT(dev);

    memset(p->flags, 0, sizeof(p->flags));
    memset(p->enable, 0, sizeof(p->enable));
    dsp_int_update_lines(p);
}

static void dsp_int_init(Object *obj) {
    IfxDspInt *p = IFX_DSP_INT(obj);

    p->layout = IFX_DSP_INT_GET_CLASS(obj)->layout;
    for (size_t group = 0; group < p->layout->group_count; group++) {
        g_autofree char *rise_name = g_strdup_printf("%s_RISE", p->layout->group_names[group]);
        g_autofree char *fall_name = g_strdup_printf("%s_FALL", p->layout->group_names[group]);

        p->inputs[group] = (DspIntInputs) { p, group };
        qdev_init_gpio_in_named_with_opaque(DEVICE(obj), dsp_int_handle_rise, &p->inputs[group], rise_name,
            INTERRUPT_GROUP_FLAG_COUNT);
        qdev_init_gpio_in_named_with_opaque(DEVICE(obj), dsp_int_handle_fall, &p->inputs[group], fall_name,
            INTERRUPT_GROUP_FLAG_COUNT);
    }
    qdev_init_gpio_out_named(DEVICE(obj), p->core_irqs, "CORE", ARRAY_SIZE(p->core_irqs));
    qdev_init_gpio_out_named(DEVICE(obj), p->mcu_irqs, "TOMCU", ARRAY_SIZE(p->mcu_irqs));
}

static void dsp_int_class_init(ObjectClass *klass, const void *data) {
    DspPeripheralClass *class = IFX_DSP_PERIPHERAL_CLASS(klass);

    class->mmio_ops = &dsp_int_mmio_ops;
    IFX_DSP_INT_CLASS(klass)->layout = data;
    device_class_set_legacy_reset(DEVICE_CLASS(klass), dsp_int_reset);
}

static const TypeInfo dsp_int_info = {
    .name = TYPE_IFX_DSP_INT,
    .parent = TYPE_IFX_DSP_PERIPHERAL,
    .instance_size = sizeof(IfxDspInt),
    .instance_init = dsp_int_init,
    .class_size = sizeof(IfxDspIntClass),
    .class_init = dsp_int_class_init,
    .class_data = &INTERRUPT_V1_LAYOUT,
};

static const TypeInfo dsp_int_v2_info = {
    .name = TYPE_IFX_DSP_INT_V2,
    .parent = TYPE_IFX_DSP_INT,
    .class_init = dsp_int_class_init,
    .class_data = &INTERRUPT_V2_LAYOUT,
};

static void dsp_int_register_types(void) {
    type_register_static(&dsp_int_info);
    type_register_static(&dsp_int_v2_info);
}
type_init(dsp_int_register_types)
