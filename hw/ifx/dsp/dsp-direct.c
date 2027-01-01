/* SPDX-License-Identifier: GPL-2.0-or-later */
#include "qemu/osdep.h"
#include "dsp-kernel.h"
#include "hw/audio/audio-input.h"
#include "hw/audio/audio-line.h"
#include "hw/audio/i2s.h"
#include "hw/core/qdev-clock.h"
#include "hw/gsm/iq-bus.h"
#include "hw/ifx/dsp/peripheral/regs.h"
#include "hw/ifx/mod.h"
#include "regs-mcs.h"

#define MCS_ID_BASE 0xAA00
#define DSP_DIRECT_RAM_SIZE 0x400
/* In the trace the RAM lies above the registers. */
#define DSP_DIRECT_RAM_TRACE_OFFSET 0x1000

#define TYPE_IFX_DSP_DIRECT "ifx-dsp-direct"
OBJECT_DECLARE_SIMPLE_TYPE(IfxDspDirect, IFX_DSP_DIRECT)

enum {
    DSP_I2S_OUTPUT_TX,
    DSP_I2S_OUTPUT_CLK,
    DSP_I2S_OUTPUT_WA,
    DSP_I2S_OUTPUT_COUNT,
};

/*
 * The registers hold only the flags and the semaphores, the shared RAM is a memory of its own, and the clock unit gates
 * the clocks.
 */
struct IfxDspDirect {
    IfxDspKernel kernel;
    MemoryRegion regs;
    MemoryRegion ram;
    Clock *core_clock;
    Clock *peripheral_clock;
    Clock *afe_clock;
    Clock *baseband_clock;
    /* The lines give the signals a place on the pins. The samples use the I2S bus and the levels never change. */
    qemu_irq i2s_outputs[DSP_I2S_OUTPUT_COUNT];
};

static void dsp_direct_update_clocks(void *opaque, ClockEvent _event) {
    IfxDspDirect *p = opaque;
    const DspClocks clocks = {
        .core_hz = clock_get_hz(p->core_clock),
        .peripheral_hz = clock_get_hz(p->peripheral_clock),
        .afe_hz = clock_get_hz(p->afe_clock),
        .baseband_hz = clock_get_hz(p->baseband_clock),
    };

    ifx_dsp_kernel_set_clocks(&p->kernel, &clocks);
    ifx_dsp_kernel_set_ms_clock_hz(&p->kernel, clocks.peripheral_hz);
}

static uint64_t dsp_direct_read(void *opaque, hwaddr offset, unsigned _size) {
    IfxDspDirect *p = opaque;

    ifx_dsp_kernel_sync_access(&p->kernel);

    switch (offset) {
        case MCS_MCU_CFID:
        case MCS_MCU_SEMID:
            return p->kernel.module_id;

        case MCS_MCU_CFSTA:
            return ifx_dsp_kernel_mcs_read(&p->kernel, TEAK_MCS_CFSTA);

        case MCS_MCU_SEM:
            return ifx_dsp_kernel_mcs_read(&p->kernel, TEAK_MCS_MCU_SEM);
    }
    return 0;
}

static void dsp_direct_write(void *opaque, hwaddr offset, uint64_t value, unsigned _size) {
    IfxDspDirect *p = opaque;

    ifx_dsp_kernel_sync_access(&p->kernel);
    switch (offset) {
        case MCS_MCU_CFS:
            ifx_dsp_kernel_mcs_write(&p->kernel, TEAK_MCS_CFSET, value);
            break;

        case MCS_MCU_CFR:
            ifx_dsp_kernel_mcs_write(&p->kernel, TEAK_MCS_CFR, value);
            break;

        case MCS_MCU_SEMS:
            ifx_dsp_kernel_mcs_write(&p->kernel, TEAK_MCS_MCU_SEMS, value);
            break;

        case MCS_MCU_SEMR:
            ifx_dsp_kernel_mcs_write(&p->kernel, TEAK_MCS_MCU_SEMR, value);
            break;
    }
    ifx_dsp_kernel_schedule_sync(&p->kernel);
}

static const MemoryRegionOps dsp_direct_ops = {
    .read = dsp_direct_read,
    .write = dsp_direct_write,
    .endianness = DEVICE_LITTLE_ENDIAN,
    .impl = {
        .min_access_size = 2,
        .max_access_size = 2,
    },
};

static uint64_t dsp_direct_ram_read(void *opaque, hwaddr offset, unsigned size) {
    IfxDspDirect *p = opaque;

    ifx_dsp_kernel_sync_ram_access(&p->kernel);
    return dsp_core_shared_read_bytes(p->kernel.core, offset, size);
}

/* This RAM takes only whole words, a byte write puts the byte into both halves. */
static void dsp_direct_ram_write(void *opaque, hwaddr offset, uint64_t value, unsigned size) {
    IfxDspDirect *p = opaque;
    uint16_t word = size == 1 ? (value << 8) | value : value;

    ifx_dsp_kernel_sync_ram_access(&p->kernel);
    dsp_core_shared_write_bytes(p->kernel.core, offset & ~1, word, sizeof(word));
}

static const MemoryRegionOps dsp_direct_ram_ops = {
    .read = dsp_direct_ram_read,
    .write = dsp_direct_ram_write,
    .endianness = DEVICE_LITTLE_ENDIAN,
    .impl = {
        .min_access_size = 1,
        .max_access_size = 2,
    },
};

/* Measured on hardware: a stopped DSP loses the request. */
static void dsp_direct_request(void *opaque, int index, int level) {
    IfxDspDirect *p = opaque;

    if (level && clock_is_enabled(p->core_clock))
        ifx_dsp_kernel_request(&p->kernel, index);
}

static void dsp_direct_create_i2s_bus(IfxDspDirect *p) {
    DeviceState *dev = DEVICE(p);
    const char *lines[I2S_PINS] = { [I2S_PIN_DATA_OUT] = "I2S_TX" };

    pin_group_add_bus(dev, "I2S_TX", &i2s_pin_protocol, lines, BUS(i2s_tx_bus_init(dev, "I2S_TX")));
    qdev_init_gpio_out_named(dev, &p->i2s_outputs[DSP_I2S_OUTPUT_TX], "I2S_TX", 1);
    qdev_init_gpio_out_named(dev, &p->i2s_outputs[DSP_I2S_OUTPUT_CLK], "I2S_CLK", 1);
    qdev_init_gpio_out_named(dev, &p->i2s_outputs[DSP_I2S_OUTPUT_WA], "I2S_WA", 1);
}

static void dsp_direct_init(Object *obj) {
    IfxDspDirect *p = IFX_DSP_DIRECT(obj);
    DeviceState *dev = DEVICE(obj);

    memory_region_init_io(&p->regs, obj, &dsp_direct_ops, p, "ifx-dsp-regs", MCS_IO_SIZE);
    /* The program of the DSP can reach the registers and the RAM through the bus of the MCU while the MCU uses them. */
    p->regs.disable_reentrancy_guard = true;
    memory_region_init_io(&p->ram, obj, &dsp_direct_ram_ops, p, "ifx-dsp-ram", DSP_DIRECT_RAM_SIZE);
    p->ram.disable_reentrancy_guard = true;
    sysbus_init_mmio(SYS_BUS_DEVICE(obj), &p->regs);
    sysbus_init_mmio(SYS_BUS_DEVICE(obj), &p->ram);
    qbus_new(TYPE_IQ_BUS, dev, "IQ_RX");
    audio_line_bus_init(dev, "AFE_EP");
    audio_input_bus_init(dev, "AFE_MIC1");
    dsp_direct_create_i2s_bus(p);
    qdev_init_gpio_in_named(dev, dsp_direct_request, "INT", DSP_EXT_REQUEST_COUNT);
    p->core_clock = qdev_init_clock_in(dev, "CORE", NULL, NULL, 0);
    p->peripheral_clock = qdev_init_clock_in(dev, "PERIPHERALS", NULL, NULL, 0);
    p->afe_clock = qdev_init_clock_in(dev, "AFE", NULL, NULL, 0);
    p->baseband_clock = qdev_init_clock_in(dev, "BASEBAND", NULL, NULL, 0);
}

static void dsp_direct_realize(DeviceState *dev, Error **errp) {
    IfxDspDirect *p = IFX_DSP_DIRECT(dev);
    Clock *const clocks[] = { p->core_clock, p->peripheral_clock, p->afe_clock, p->baseband_clock };

    g_assert((p->kernel.module_id & ~MOD16_ID_REV) == MCS_ID_BASE);
    ifx_mod_debug_init(&p->kernel.dbg, dev, &p->regs, &ifx_mcs_debug_regs);
    if (!ifx_dsp_kernel_realize(&p->kernel, errp))
        return;

    g_assert(p->kernel.config->shared_size * sizeof(uint16_t) == DSP_DIRECT_RAM_SIZE);
    debug_channel_attach_mr(&p->kernel.dbg, &p->ram, DSP_DIRECT_RAM_TRACE_OFFSET);
    for (size_t i = 0; i < ARRAY_SIZE(clocks); i++)
        clock_set_callback(clocks[i], dsp_direct_update_clocks, p, ClockUpdate);
    dsp_direct_update_clocks(p, ClockUpdate);
}

static void dsp_direct_reset(DeviceState *dev) {
    IfxDspDirect *p = IFX_DSP_DIRECT(dev);

    ifx_dsp_kernel_reset(&p->kernel);
    dsp_direct_update_clocks(p, ClockUpdate);
}

static void dsp_direct_class_init(ObjectClass *klass, const void *_data) {
    DeviceClass *dc = DEVICE_CLASS(klass);

    dc->realize = dsp_direct_realize;
    device_class_set_legacy_reset(dc, dsp_direct_reset);
}

static const TypeInfo dsp_direct_info = {
    .name = TYPE_IFX_DSP_DIRECT,
    .parent = TYPE_IFX_DSP_KERNEL,
    .instance_size = sizeof(IfxDspDirect),
    .instance_init = dsp_direct_init,
    .class_init = dsp_direct_class_init,
};

static void dsp_direct_register_types(void) {
    type_register_static(&dsp_direct_info);
}
type_init(dsp_direct_register_types)
