/* SPDX-License-Identifier: GPL-2.0-or-later */
#include "qemu/osdep.h"
#include "hw/core/sysbus.h"
#include "system/memory.h"
#include "qapi/error.h"
#include "qemu/timer.h"
#include "qemu/main-loop.h"
#include "qemu/seqlock.h"
#include "hw/core/qdev-properties.h"
#include "hw/core/qdev-clock.h"

#include "regs.h"
#include "hw/ifx/mod.h"

#define TYPE_IFX_STM    "ifx-stm"
OBJECT_DECLARE_SIMPLE_TYPE(IfxStm, IFX_STM)

#define STM_ID_BASE 0x0000C000
#define STM_CLC_RESET_VALUE ((1U << MOD_CLC_RMC_SHIFT) | (1U << STM_CLC_RMC2_SHIFT))

struct IfxStm {
    SysBusDevice parent_obj;
    MemoryRegion mmio;
    DebugChannel dbg;
    uint32_t module_id;

    IfxClc clc;
    bool rmc2_enabled;

    QemuSeqLock seq;
    bool enabled;
    uint32_t freq;
    int64_t start;
    int64_t capture;
    int64_t counter;
};

static uint64_t stm_ns_to_ticks(uint64_t ns, uint32_t freq) {
    uint64_t seconds = ns / NANOSECONDS_PER_SECOND;
    uint64_t remainder_ns = ns % NANOSECONDS_PER_SECOND;

    return seconds * freq + remainder_ns * freq / NANOSECONDS_PER_SECOND;
}

static int64_t stm_get_time(IfxStm *p) {
    int64_t time;
    unsigned start;

    do {
        start = seqlock_read_begin(&p->seq);
        int64_t now_ns = qemu_clock_get_ns(QEMU_CLOCK_VIRTUAL);
        time = p->counter;
        if (p->enabled)
            time += stm_ns_to_ticks(now_ns - p->start, p->freq);
    } while (seqlock_read_retry(&p->seq, start));

    return time;
}

static uint32_t stm_get_frequency_hz(IfxStm *p) {
    if (!ifx_clc_is_enabled(&p->clc))
        return 0;

    uint32_t divider = ifx_clc_get_rmc(&p->clc);
    if (divider == 0)
        return 0;

    if (p->rmc2_enabled)
        divider += (ifx_clc_get(&p->clc) & STM_CLC_RMC2) >> STM_CLC_RMC2_SHIFT;

    return clock_get_hz(p->clc.clock) / divider;
}

static void stm_update_state(IfxStm *p) {
    uint32_t new_freq = stm_get_frequency_hz(p);
    bool new_enabled = new_freq > 0;

    if (new_enabled != p->enabled || new_freq != p->freq) {
        int64_t counter = stm_get_time(p);

        seqlock_write_begin(&p->seq);
        p->counter = counter;
        p->freq = new_freq;
        p->enabled = new_enabled;

        if (p->enabled) {
            p->start = qemu_clock_get_ns(QEMU_CLOCK_VIRTUAL);
        } else {
            p->start = 0;
        }
        seqlock_write_end(&p->seq);

        DEBUG_LOG(&p->dbg, "clk=%u, fSTM=%u [%s]\n", clock_get_hz(p->clc.clock), p->freq, p->enabled ? "ON" : "OFF");
    }
}

static void stm_clock_update(void *opaque) {
    stm_update_state(opaque);
}

static void stm_handle_rmc2_enable(void *opaque, int line, int level) {
    IfxStm *p = opaque;
    (void) line;

    p->rmc2_enabled = level;
    stm_update_state(p);
}

static uint64_t stm_io_read(void *opaque, hwaddr haddr, unsigned size) {
    IfxStm *p = opaque;

    uint64_t value = 0;
    switch (haddr) {
        case STM_CLC:
            value = ifx_clc_get(&p->clc);
            break;

        case STM_ID:
            value = p->module_id;
            break;

        case STM_TIM0:
            p->capture = stm_get_time(p);
            value = (p->capture >> 0) & 0xFFFFFFFF;
            break;

        case STM_TIM1:
            p->capture = stm_get_time(p);
            value = (p->capture >> 4) & 0xFFFFFFFF;
            break;

        case STM_TIM2:
            p->capture = stm_get_time(p);
            value = (p->capture >> 8) & 0xFFFFFFFF;
            break;

        case STM_TIM3:
            p->capture = stm_get_time(p);
            value = (p->capture >> 12) & 0xFFFFFFFF;
            break;

        case STM_TIM4:
            p->capture = stm_get_time(p);
            value = (p->capture >> 16) & 0xFFFFFFFF;
            break;

        case STM_TIM5:
            p->capture = stm_get_time(p);
            value = (p->capture >> 20) & 0xFFFFFFFF;
            break;

        case STM_TIM6:
            p->capture = stm_get_time(p);
            value = (p->capture >> 32) & 0x00FFFFFF;
            break;

        case STM_CAP:
            value = (p->capture >> 32) & 0x00FFFFFF;
            break;

        default:
            DEBUG_GUEST_ERROR(&p->dbg, "unknown reg read: %02"PRIX64"\n", haddr);
            break;
    }

    return value;
}

static void stm_io_write(void *opaque, hwaddr haddr, uint64_t value, unsigned size) {
    IfxStm *p = opaque;

    BQL_LOCK_GUARD();

    switch (haddr) {
        case STM_CLC:
            ifx_clc_set(&p->clc, value);
            break;

        default:
            DEBUG_GUEST_ERROR(&p->dbg, "unknown reg write: %02"PRIX64" = %08"PRIX64"\n", haddr, value);
            break;
    }
}

static const MemoryRegionOps io_ops = {
    .read           = stm_io_read,
    .write          = stm_io_write,
    .endianness     = DEVICE_NATIVE_ENDIAN,
    .valid          = {
        .min_access_size    = 1,
        .max_access_size    = 4
    }
};

static void stm_init(Object *obj) {
    struct IfxStm *p = IFX_STM(obj);
    ifx_clc_init(&p->clc, DEVICE(obj));
    ifx_clc_set_callback(&p->clc, stm_clock_update, p);
    qdev_init_gpio_in_named(DEVICE(obj), stm_handle_rmc2_enable, "RMC2_ENABLE", 1);
    seqlock_init(&p->seq);
    memory_region_init_io(&p->mmio, obj, &io_ops, p, "ifx-stm", STM_IO_SIZE);
    memory_region_enable_lockless_io(&p->mmio);
    sysbus_init_mmio(SYS_BUS_DEVICE(obj), &p->mmio);
}

static void stm_reset(DeviceState *dev) {
    IfxStm *p = IFX_STM(dev);

    ifx_clc_set(&p->clc, STM_CLC_RESET_VALUE);
    seqlock_write_begin(&p->seq);
    p->enabled = false;
    p->start = 0;
    p->counter = 0;
    seqlock_write_end(&p->seq);
    p->capture = 0;
    stm_update_state(p);
}

static void stm_realize(DeviceState *dev, Error **errp) {
    struct IfxStm *p = IFX_STM(dev);
    g_assert((p->module_id & ~MOD_ID_REV) == STM_ID_BASE);
    ifx_mod_debug_init(&p->dbg, dev, &p->mmio, &ifx_stm_debug_regs);
    ifx_clc_guard_mmio(&p->clc, &p->dbg, &p->mmio, 0);

    ifx_clc_set(&p->clc, STM_CLC_RESET_VALUE);

    stm_update_state(p);
}

static const Property stm_properties[] = {
    DEFINE_PROP_UINT32("module-id", IfxStm, module_id, STM_ID_BASE),
};

static void stm_class_init(ObjectClass *klass, const void *data) {
    DeviceClass *dc = DEVICE_CLASS(klass);
    device_class_set_props(dc, stm_properties);
    device_class_set_legacy_reset(dc, stm_reset);
    dc->realize = stm_realize;
}

static const TypeInfo stm_info = {
    .name           = TYPE_IFX_STM,
    .parent         = TYPE_SYS_BUS_DEVICE,
    .instance_size  = sizeof(struct IfxStm),
    .instance_init  = stm_init,
    .class_init     = stm_class_init,
};

static void stm_register_types(void) {
    type_register_static(&stm_info);
}
type_init(stm_register_types)
