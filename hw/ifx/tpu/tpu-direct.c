/* SPDX-License-Identifier: GPL-2.0-or-later */
#include "qemu/osdep.h"
#include "tpu-kernel.h"
#include "hw/core/irq.h"
#include "hw/core/qdev-clock.h"
#include "hw/core/qdev-properties.h"
#include "hw/ifx/mod.h"

#define TYPE_IFX_TPU_DIRECT "ifx-tpu-direct"
OBJECT_DECLARE_SIMPLE_TYPE(IfxTpuDirect, IFX_TPU_DIRECT)

struct IfxTpuDirect {
    IfxTpuKernel kernel;
    MemoryRegion mmio;
    Clock *clock;
    qemu_irq irqs[TPU_REQUEST_COUNT];
    uint32_t module_width;
    const TpuRegisterMap *map;
};

static uint32_t tpu_get_clock_hz(IfxTpuKernel *p) {
    return clock_get_hz(container_of(p, IfxTpuDirect, kernel)->clock);
}

static bool tpu_is_enabled(IfxTpuKernel *_p) {
    return true;
}

static void tpu_raise_request(IfxTpuKernel *p, enum TpuRequest request) {
    qemu_irq_pulse(container_of(p, IfxTpuDirect, kernel)->irqs[request]);
}

static uint64_t tpu_read(void *opaque, hwaddr offset, unsigned size) {
    IfxTpuDirect *s = opaque;

    return s->map->read(&s->kernel, offset, size);
}

static void tpu_write(void *opaque, hwaddr offset, uint64_t value, unsigned size) {
    IfxTpuDirect *s = opaque;

    s->map->write(&s->kernel, offset, value, size);
}

static const MemoryRegionOps io_ops = {
    .read = tpu_read,
    .write = tpu_write,
    .endianness = DEVICE_LITTLE_ENDIAN,
    .valid = {
        .min_access_size = 1,
        .max_access_size = 4,
    },
};

static void tpu_update_clock(void *opaque, ClockEvent _event) {
    ifx_tpu_kernel_update(opaque);
}

static void tpu_reset_hold(Object *obj, ResetType _type) {
    ifx_tpu_kernel_reset(IFX_TPU_KERNEL(obj));
}

static void tpu_realize(DeviceState *dev, Error **_errp) {
    IfxTpuDirect *s = IFX_TPU_DIRECT(dev);

    ifx_tpu_kernel_realize(&s->kernel);

    g_assert(s->module_width == 16 || s->module_width == 32);
    s->map = s->module_width == 16 ? &ifx_tpu_register_map_16 : &ifx_tpu_register_map_32;

    memory_region_init_io(&s->mmio, OBJECT(dev), &io_ops, s, "ifx-tpu", s->map->size);
    sysbus_init_mmio(SYS_BUS_DEVICE(dev), &s->mmio);
    ifx_mod_debug_init(&s->kernel.dbg, dev, &s->mmio, s->map->debug_regs);
    clock_set_callback(s->clock, tpu_update_clock, s, ClockUpdate);
}

static void tpu_init(Object *obj) {
    IfxTpuDirect *s = IFX_TPU_DIRECT(obj);

    s->clock = qdev_init_clock_in(DEVICE(obj), "clk", NULL, NULL, 0);
    for (size_t i = 0; i < ARRAY_SIZE(s->irqs); i++)
        sysbus_init_irq(SYS_BUS_DEVICE(obj), &s->irqs[i]);
}

static const Property tpu_properties[] = {
    DEFINE_PROP_UINT32("module-width", IfxTpuDirect, module_width, 32),
};

static void tpu_class_init(ObjectClass *klass, const void *_data) {
    IfxTpuKernelClass *kc = IFX_TPU_KERNEL_CLASS(klass);
    DeviceClass *dc = DEVICE_CLASS(klass);

    kc->get_clock_hz = tpu_get_clock_hz;
    kc->is_enabled = tpu_is_enabled;
    kc->raise_request = tpu_raise_request;
    RESETTABLE_CLASS(klass)->phases.hold = tpu_reset_hold;
    device_class_set_props(dc, tpu_properties);
    dc->realize = tpu_realize;
}

static const TypeInfo tpu_types[] = {
    {
        .name = TYPE_IFX_TPU_DIRECT,
        .parent = TYPE_IFX_TPU_KERNEL,
        .instance_size = sizeof(IfxTpuDirect),
        .instance_init = tpu_init,
        .class_init = tpu_class_init,
    },
};

DEFINE_TYPES(tpu_types)
