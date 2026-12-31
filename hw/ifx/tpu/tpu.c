/* SPDX-License-Identifier: GPL-2.0-or-later */
#include "qemu/osdep.h"
#include "tpu-kernel.h"
#include "hw/ifx/mod.h"
#include "hw/ifx/tpu.h"
#include "qapi/error.h"
#include "regs.h"

#define TYPE_IFX_TPU "ifx-tpu"
OBJECT_DECLARE_SIMPLE_TYPE(IfxTpu, IFX_TPU)

struct IfxTpu {
    IfxTpuKernel kernel;
    MemoryRegion mmio;
    IfxClc clc;
    IfxSrc src[TPU_REQUEST_COUNT];
    qemu_irq irqs[TPU_REQUEST_COUNT];
    bool access_blocked;
};

static uint32_t tpu_get_clock_hz(IfxTpuKernel *p) {
    return ifx_clc_get_hz(&container_of(p, IfxTpu, kernel)->clc);
}

static bool tpu_is_enabled(IfxTpuKernel *p) {
    return ifx_clc_is_enabled(&container_of(p, IfxTpu, kernel)->clc);
}

static void tpu_raise_request(IfxTpuKernel *p, enum TpuRequest request) {
    ifx_src_update(&container_of(p, IfxTpu, kernel)->src[request], 0, MOD_SRC_SETR);
}

static void tpu_update_clock(void *opaque) {
    ifx_tpu_kernel_update(opaque);
}

static uint64_t tpu_read(void *opaque, hwaddr offset, unsigned size) {
    IfxTpu *s = opaque;
    IfxTpuKernel *p = &s->kernel;

    switch (offset) {
        case TPU_CLC:
            return ifx_clc_get(&s->clc);

        case TPU_RFSSC_SRC:
            ifx_tpu_kernel_advance_rfssc(p, qemu_clock_get_ns(QEMU_CLOCK_VIRTUAL));
            return ifx_src_get(&s->src[TPU_REQUEST_RFSSC]);

        case TPU_GP_SRC0:
        case TPU_GP_SRC1:
        case TPU_GP_SRC2:
        case TPU_GP_SRC3:
        case TPU_GP_SRC4:
            return ifx_src_get(&s->src[TPU_REQUEST_GP0 + (offset - TPU_GP_SRC0) / 4]);

        case TPU_SRC0:
            return ifx_src_get(&s->src[TPU_REQUEST_INT0]);

        case TPU_SRC1:
            return ifx_src_get(&s->src[TPU_REQUEST_INT1]);

        default:
            return ifx_tpu_kernel_read(p, offset, size);
    }
}

static void tpu_write(void *opaque, hwaddr offset, uint64_t value, unsigned size) {
    IfxTpu *s = opaque;
    IfxTpuKernel *p = &s->kernel;

    switch (offset) {
        case TPU_CLC:
            ifx_clc_set(&s->clc, value);
            ifx_tpu_kernel_update(p);
            break;

        case TPU_RFSSC_SRC:
            ifx_src_set(&s->src[TPU_REQUEST_RFSSC], value);
            break;

        case TPU_GP_SRC0:
        case TPU_GP_SRC1:
        case TPU_GP_SRC2:
        case TPU_GP_SRC3:
        case TPU_GP_SRC4:
            ifx_src_set(&s->src[TPU_REQUEST_GP0 + (offset - TPU_GP_SRC0) / 4], value);
            break;

        case TPU_SRC0:
            ifx_src_set(&s->src[TPU_REQUEST_INT0], value);
            break;

        case TPU_SRC1:
            ifx_src_set(&s->src[TPU_REQUEST_INT1], value);
            break;

        default:
            ifx_tpu_kernel_write(p, offset, value, size);
            break;
    }
}

static const MemoryRegionOps io_ops = {
    .read = tpu_read,
    .write = tpu_write,
    .endianness = DEVICE_NATIVE_ENDIAN,
    .valid = {
        .min_access_size = 1,
        .max_access_size = 4,
    },
};

static MemTxResult tpu_stopped_read(void *opaque, hwaddr offset, uint64_t *value, unsigned size, MemTxAttrs _attrs) {
    IfxTpu *s = opaque;

    if (s->access_blocked || offset >= TPU_RAM0) {
        DEBUG_GUEST_ERROR(&s->kernel.dbg, "read of %03"PRIX64" without the GSM clock\n", offset);
        *value = 0;
        return MEMTX_DECODE_ERROR;
    }
    *value = tpu_read(s, offset, size);
    return MEMTX_OK;
}

static MemTxResult tpu_stopped_write(void *opaque, hwaddr offset, uint64_t value, unsigned size, MemTxAttrs _attrs) {
    IfxTpu *s = opaque;

    if (s->access_blocked) {
        DEBUG_GUEST_ERROR(&s->kernel.dbg, "write of %03"PRIX64" without the GSM clock\n", offset);
        return MEMTX_DECODE_ERROR;
    }
    s->access_blocked = offset != TPU_CLC;
    tpu_write(s, offset, value, size);
    return MEMTX_OK;
}

static const MemoryRegionOps stopped_io_ops = {
    .read_with_attrs = tpu_stopped_read,
    .write_with_attrs = tpu_stopped_write,
    .endianness = DEVICE_NATIVE_ENDIAN,
    .valid = {
        .min_access_size = 1,
        .max_access_size = 4,
    },
};

int64_t ifx_tpu_stop_clock(DeviceState *dev) {
    IfxTpu *s = IFX_TPU(dev);
    int64_t stop_ns = ifx_tpu_kernel_stop_clock(&s->kernel);

    if (s->mmio.ops == &io_ops)
        memory_region_set_ops(&s->mmio, &stopped_io_ops, s);
    return stop_ns;
}

static void tpu_unblock_access(IfxTpu *s) {
    s->access_blocked = false;
    if (s->mmio.ops == &stopped_io_ops)
        memory_region_set_ops(&s->mmio, &io_ops, s);
}

void ifx_tpu_resume_clock(DeviceState *dev, int64_t resume_ns) {
    IfxTpu *s = IFX_TPU(dev);

    if (!s->kernel.clock_stopped)
        return;

    tpu_unblock_access(s);
    ifx_tpu_kernel_resume_clock(&s->kernel, resume_ns);
}

static void tpu_reset(DeviceState *dev) {
    IfxTpu *s = IFX_TPU(dev);

    tpu_unblock_access(s);
    ifx_clc_set(&s->clc, MOD_CLC_DISR);
    for (size_t i = 0; i < ARRAY_SIZE(s->src); i++)
        ifx_src_reset(&s->src[i]);
    ifx_tpu_kernel_reset(&s->kernel);
}

static void tpu_realize(DeviceState *dev, Error **errp) {
    IfxTpu *s = IFX_TPU(dev);

    ifx_tpu_kernel_realize(&s->kernel);

    for (size_t i = 0; i < TPU_REQUEST_RFSSC; i++) {
        if (!s->irqs[i]) {
            error_setg(errp, "%s: IRQ %zu is not connected", object_get_typename(OBJECT(dev)), i);
            return;
        }
    }

    ifx_mod_debug_init(&s->kernel.dbg, dev, &s->mmio, &ifx_tpu_debug_regs);
    ifx_clc_guard_mmio(&s->clc, &s->kernel.dbg, &s->mmio, 0);
    ifx_clc_set(&s->clc, MOD_CLC_DISR);
    for (size_t i = 0; i < ARRAY_SIZE(s->src); i++)
        ifx_src_init(&s->src[i], s->irqs[i]);
}

static void tpu_init(Object *obj) {
    IfxTpu *s = IFX_TPU(obj);
    SysBusDevice *sbd = SYS_BUS_DEVICE(obj);

    ifx_clc_init(&s->clc, DEVICE(obj));
    ifx_clc_set_callback(&s->clc, tpu_update_clock, s);
    memory_region_init_io(&s->mmio, obj, &io_ops, s, "ifx-tpu", TPU_IO_SIZE);
    sysbus_init_mmio(sbd, &s->mmio);

    sysbus_init_irq(sbd, &s->irqs[TPU_REQUEST_RFSSC]);
    for (size_t i = 0; i < TPU_GP_COUNT; i++)
        sysbus_init_irq(sbd, &s->irqs[TPU_REQUEST_GP0 + i]);
    sysbus_init_irq(sbd, &s->irqs[TPU_REQUEST_INT0]);
    sysbus_init_irq(sbd, &s->irqs[TPU_REQUEST_INT1]);
}

static void tpu_class_init(ObjectClass *klass, const void *_data) {
    IfxTpuKernelClass *kc = IFX_TPU_KERNEL_CLASS(klass);
    DeviceClass *dc = DEVICE_CLASS(klass);

    kc->get_clock_hz = tpu_get_clock_hz;
    kc->is_enabled = tpu_is_enabled;
    kc->raise_request = tpu_raise_request;
    device_class_set_legacy_reset(dc, tpu_reset);
    dc->realize = tpu_realize;
}

static const TypeInfo tpu_types[] = {
    {
        .name = TYPE_IFX_TPU,
        .parent = TYPE_IFX_TPU_KERNEL,
        .instance_size = sizeof(IfxTpu),
        .instance_init = tpu_init,
        .class_init = tpu_class_init,
    },
};

DEFINE_TYPES(tpu_types)
