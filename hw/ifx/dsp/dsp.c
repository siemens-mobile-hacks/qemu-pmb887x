/* SPDX-License-Identifier: GPL-2.0-or-later */
#include "qemu/osdep.h"
#include "hw/core/qdev-clock.h"
#include "hw/audio/audio-input.h"
#include "hw/audio/audio-line.h"
#include "hw/audio/i2s.h"
#include "hw/ssi/ssi.h"

#include "hw/ifx/dsp/runtime.h"

#include "regs.h"
#include "dsp-kernel.h"
#include "hw/ifx/dsp/config.h"
#include "hw/ifx/mod.h"
#include "hw/gsm/iq-bus.h"

#define DSP_BOOT_DATA_OFFSET    2
#define DSP_RUNTIME_PIPE_OFFSET 5
#define DSP_RUNTIME_PIPE_STRIDE 0x1C

#define TYPE_IFX_DSP "ifx-dsp"
OBJECT_DECLARE_SIMPLE_TYPE(IfxDsp, IFX_DSP)

enum {
    DSP_BOOT_PLOAD,
    DSP_BOOT_DLOAD,
    DSP_BOOT_BRANCH,
    DSP_BOOT_PREAD,
    DSP_BOOT_DREAD,
};

enum {
    DSP_I2S_OUTPUT_CLK0,
    DSP_I2S_OUTPUT_TX,
    DSP_I2S_OUTPUT_WA0,
    DSP_I2S_OUTPUT_CLK1,
    DSP_I2S_OUTPUT_WA1,
    DSP_I2S_OUTPUT_COUNT,
};

struct IfxDsp {
    IfxDspKernel kernel;
    MemoryRegion mmio;
    MemoryRegion regs;
    MemoryRegion ram;
    IfxClc clc;
    Clock *gsm_clock;
    Clock *ms_clock;
    qemu_irq i2s1_outputs[DSP_I2S_OUTPUT_COUNT];
    qemu_irq i2s2_outputs[DSP_I2S_OUTPUT_COUNT];
};

static bool dsp_mcu_interface_is_enabled(IfxDsp *p) {
    return ifx_clc_is_enabled(&p->clc) && ifx_clc_get_rmc(&p->clc) != 0;
}

static void dsp_clock_update(void *opaque) {
    IfxDsp *p = opaque;
    uint32_t clock_hz = ifx_clc_get_input_hz(&p->clc);

    if (!dsp_mcu_interface_is_enabled(p) && dsp_runtime_is_idle(p->kernel.runtime))
        clock_hz = 0;

    const DspClocks clocks = {
        .core_hz = clock_hz,
        .peripheral_hz = clock_hz,
        .afe_hz = clock_hz,
        .baseband_hz = clock_hz,
    };
    ifx_dsp_kernel_set_clocks(&p->kernel, &clocks);
}

static void dsp_ms_clock_update(void *opaque, ClockEvent _event) {
    IfxDsp *p = opaque;
    if (p->kernel.runtime == NULL)
        return;
    ifx_dsp_kernel_set_ms_clock_hz(&p->kernel, clock_get_hz(p->ms_clock));
}

static const char *dsp_boot_command_name(uint16_t command) {
    switch (command) {
        case DSP_BOOT_PLOAD:
            return "PLOAD";
        case DSP_BOOT_DLOAD:
            return "DLOAD";
        case DSP_BOOT_BRANCH:
            return "BRANCH";
        case DSP_BOOT_PREAD:
            return "PREAD";
        case DSP_BOOT_DREAD:
            return "DREAD";
        default:
            return "UNKNOWN";
    }
}

static void dsp_trace_command(IfxDsp *p, size_t pipe) {
    if (p->kernel.trace_boot_mode) {
        uint16_t command = dsp_runtime_shared_read(p->kernel.runtime, DSP_BOOT_DATA_OFFSET);
        uint16_t address = dsp_runtime_shared_read(p->kernel.runtime, DSP_BOOT_DATA_OFFSET + 1);
        uint16_t words = 0;

        if (command != DSP_BOOT_BRANCH)
            words = dsp_runtime_shared_read(p->kernel.runtime, DSP_BOOT_DATA_OFFSET + 2);

        DEBUG_LOG(&p->kernel.dbg, "boot command: %s(%u) address=%04X words=%u\n", dsp_boot_command_name(command), command, address, words);

        if (command == DSP_BOOT_BRANCH)
            p->kernel.trace_boot_mode = false;
        return;
    }

    uint16_t offset = DSP_RUNTIME_PIPE_OFFSET + pipe * DSP_RUNTIME_PIPE_STRIDE;
    uint16_t command = dsp_runtime_shared_read(p->kernel.runtime, offset);
    g_autoptr(GString) args = g_string_new("");
    for (uint16_t i = 1; i < DSP_RUNTIME_PIPE_STRIDE; i++)
        g_string_append_printf(args, " %04X", dsp_runtime_shared_read(p->kernel.runtime, offset + i));

    DEBUG_LOG(&p->kernel.dbg, "runtime command: pipe=%zu command=%u (0x%04X) args:%s\n", pipe, command, command, args->str);
}

static void dsp_interrupt_input(void *opaque, int id, int level) {
    IfxDsp *p = opaque;

    if (!level)
        return;

    if (debug_channel_is_enabled(&p->kernel.dbg, DEBUG_CH_LOG))
        dsp_trace_command(p, id);

    ifx_dsp_kernel_request(&p->kernel, id);
}

static void dsp_input0(void *opaque, int _id, int level) {
    ifx_dsp_kernel_set_input(opaque, 0, level != 0);
}

static void dsp_input1(void *opaque, int _id, int level) {
    ifx_dsp_kernel_set_input(opaque, 1, level != 0);
}

static void dsp_i2s_input(void *_opaque, int _signal, int _level) {
    /* The GPIOs describe pin state; audio frames use the I2S bus. */
}

static uint64_t dsp_io_read(void *opaque, hwaddr haddr, unsigned size) {
    IfxDsp *p = opaque;
    uint64_t value = 0;

    if (haddr != DSP_COM_STATUS)
        ifx_dsp_kernel_sync_access(&p->kernel);

    switch (haddr) {
        case DSP_CLC:
            value = ifx_clc_get(&p->clc);
            break;

        case DSP_ID:
            value = p->kernel.module_id;
            break;

        case DSP_COM_STATUS:
            value = ifx_dsp_kernel_get_flags(&p->kernel);
            break;

        case DSP_COM_SET:
        case DSP_COM_CLEAR:
        case DSP_SEM_SET:
        case DSP_SEM_CLEAR:
            break;

        case DSP_SEM_STATUS:
            value = dsp_runtime_get_mcu_semaphores(p->kernel.runtime);
            break;

        default:
            DEBUG_GUEST_ERROR(&p->kernel.dbg, "unknown reg read: %02"PRIX64"\n", haddr);
            break;
    }

    return value;
}

static void dsp_io_write(void *opaque, hwaddr haddr, uint64_t value, unsigned size) {
    IfxDsp *p = opaque;

    ifx_dsp_kernel_sync_access(&p->kernel);

    switch (haddr) {
        case DSP_CLC:
            ifx_clc_set(&p->clc, value);
            break;

        case DSP_COM_SET:
            ifx_dsp_kernel_set_flags(&p->kernel, (value & DSP_COM_SET_FLAGS));
            break;

        case DSP_COM_CLEAR:
            ifx_dsp_kernel_clear_flags(&p->kernel, (value & DSP_COM_CLEAR_FLAGS));
            break;

        case DSP_SEM_SET:
            dsp_runtime_request_mcu_semaphores(p->kernel.runtime, (value & DSP_SEM_SET_FLAGS));
            break;

        case DSP_SEM_CLEAR:
            dsp_runtime_release_mcu_semaphores(p->kernel.runtime, (value & DSP_SEM_CLEAR_FLAGS));
            break;

        default:
            DEBUG_GUEST_ERROR(&p->kernel.dbg, "unknown reg write: %02"PRIX64" = %08"PRIX64"\n", haddr, value);
            break;
    }

    ifx_dsp_kernel_schedule_sync(&p->kernel);
}

static const MemoryRegionOps io_ops = {
    .read           = dsp_io_read,
    .write          = dsp_io_write,
    .endianness     = DEVICE_NATIVE_ENDIAN,
    .valid          = {
        .min_access_size    = 4,
        .max_access_size    = 4,
    },
};

static uint64_t dsp_ram_read(void *opaque, hwaddr haddr, unsigned size) {
    IfxDsp *p = opaque;

    ifx_dsp_kernel_sync_ram_access(&p->kernel);
    return dsp_runtime_shared_read_bytes(p->kernel.runtime, haddr, size);
}

static void dsp_ram_write(void *opaque, hwaddr haddr, uint64_t value, unsigned size) {
    IfxDsp *p = opaque;

    ifx_dsp_kernel_sync_ram_access(&p->kernel);
    dsp_runtime_shared_write_bytes(p->kernel.runtime, haddr, value, size);
}

static const MemoryRegionOps ram_io_ops = {
    .read           = dsp_ram_read,
    .write          = dsp_ram_write,
    .endianness     = DEVICE_LITTLE_ENDIAN,
    .valid          = {
        .min_access_size    = 1,
        .max_access_size    = 4,
        .unaligned      = true,
    },
    .impl           = {
        .min_access_size    = 1,
        .max_access_size    = 4,
        .unaligned      = true,
    },
};

static void dsp_add_i2s_pin_groups(DeviceState *dev, DspI2sPort *port, const char *tx, const char *rx) {
    const char *tx_lines[I2S_PINS] = { [I2S_PIN_DATA_OUT] = tx };
    const char *rx_lines[I2S_PINS] = { [I2S_PIN_DATA_IN] = rx };
    pin_group_add_bus(dev, tx, &i2s_pin_protocol, tx_lines, BUS(port->tx_bus));
    pin_group_add_bus(dev, rx, &i2s_pin_protocol, rx_lines, BUS(port->rx_bus));
}

static void dsp_init(Object *obj) {
    IfxDsp *p = IFX_DSP(obj);
    DspPorts *ports = &p->kernel.ports;

    ifx_clc_init(&p->clc, DEVICE(obj));
    ifx_clc_set_callback(&p->clc, dsp_clock_update, p);
    ports->ssc = ssi_create_bus(DEVICE(obj), "SSC");
    ports->i2s[0].tx_bus = i2s_tx_bus_init(DEVICE(obj), "I2S1_TX");
    ports->i2s[0].rx_bus = i2s_rx_bus_init(DEVICE(obj), "I2S1_RX");
    ports->i2s[1].tx_bus = i2s_tx_bus_init(DEVICE(obj), "I2S2_TX");
    ports->i2s[1].rx_bus = i2s_rx_bus_init(DEVICE(obj), "I2S2_RX");
    dsp_add_i2s_pin_groups(DEVICE(obj), &ports->i2s[0], "I2S1_TX", "I2S1_RX");
    dsp_add_i2s_pin_groups(DEVICE(obj), &ports->i2s[1], "I2S2_TX", "I2S2_RX");
    ports->iq = IQ_BUS(qbus_new(TYPE_IQ_BUS, DEVICE(obj), "IQ_RX"));
    iq_bus_add_pins(ports->iq, "BB_I", "BB_IX", "BB_Q", "BB_QX");
    ports->afe_ep = audio_line_bus_init(DEVICE(obj), "AFE_EP");
    ports->afe_eppa = audio_line_bus_init(DEVICE(obj), "AFE_EPPA");
    ports->afe_mic1 = audio_input_bus_init(DEVICE(obj), "AFE_MIC1");
    ports->afe_mic2 = audio_input_bus_init(DEVICE(obj), "AFE_MIC2");
    audio_line_bus_add_pins(ports->afe_ep, "EP_P1", "EP_N1");
    audio_line_bus_add_pins(ports->afe_eppa, "EP_PA1", "EP_PA2");
    audio_input_bus_add_pins(ports->afe_mic1, "MICP1", "MICN1");
    audio_input_bus_add_pins(ports->afe_mic2, "MICP2", "MICN2");
    memory_region_init(&p->mmio, obj, "ifx-dsp", DSP_IO_SIZE);
    memory_region_init_io(&p->regs, obj, &io_ops, p, "ifx-dsp-regs", DSP_RAM0);
    memory_region_add_subregion(&p->mmio, 0, &p->regs);
    sysbus_init_mmio(SYS_BUS_DEVICE(obj), &p->mmio);
    qdev_init_gpio_in_named(DEVICE(obj), dsp_interrupt_input, "INT", IFX_DSP_INT_COUNT);
    qdev_init_gpio_in_named(DEVICE(obj), dsp_input0, "DSPIN0", 1);
    qdev_init_gpio_in_named(DEVICE(obj), dsp_input1, "DSPIN1", 1);
    qdev_init_gpio_in_named(DEVICE(obj), dsp_i2s_input, "I2S1_RX", 1);
    qdev_init_gpio_in_named(DEVICE(obj), dsp_i2s_input, "I2S1_WA0", 1);
    qdev_init_gpio_in_named(DEVICE(obj), dsp_i2s_input, "I2S2_RX", 1);
    p->gsm_clock = qdev_init_clock_in(DEVICE(obj), "GSM_CLOCK", NULL, p, 0);
    p->ms_clock = qdev_init_clock_in(DEVICE(obj), "MS_CLOCK", dsp_ms_clock_update, p, ClockUpdate);
    qdev_init_gpio_out_named(DEVICE(obj), &p->kernel.outputs[0], "DSPOUT0", 1);
    qdev_init_gpio_out_named(DEVICE(obj), &p->kernel.outputs[1], "DSPOUT1", 1);
    qdev_init_gpio_out_named(DEVICE(obj), &p->kernel.outputs[2], "DSPOUT2", 1);
    qdev_init_gpio_out_named(DEVICE(obj), &p->i2s1_outputs[DSP_I2S_OUTPUT_CLK0], "I2S1_CLK0", 1);
    qdev_init_gpio_out_named(DEVICE(obj), &p->i2s1_outputs[DSP_I2S_OUTPUT_TX], "I2S1_TX", 1);
    qdev_init_gpio_out_named(DEVICE(obj), &p->i2s1_outputs[DSP_I2S_OUTPUT_WA0], "I2S1_WA0", 1);
    qdev_init_gpio_out_named(DEVICE(obj), &p->i2s2_outputs[DSP_I2S_OUTPUT_CLK0], "I2S2_CLK0", 1);
    qdev_init_gpio_out_named(DEVICE(obj), &p->i2s2_outputs[DSP_I2S_OUTPUT_TX], "I2S2_TX", 1);
    qdev_init_gpio_out_named(DEVICE(obj), &p->i2s2_outputs[DSP_I2S_OUTPUT_WA0], "I2S2_WA0", 1);
    qdev_init_gpio_out_named(DEVICE(obj), &p->i2s2_outputs[DSP_I2S_OUTPUT_CLK1], "I2S2_CLK1", 1);
    qdev_init_gpio_out_named(DEVICE(obj), &p->i2s2_outputs[DSP_I2S_OUTPUT_WA1], "I2S2_WA1", 1);
}

static void dsp_reset(DeviceState *dev) {
    IfxDsp *p = IFX_DSP(dev);

    ifx_clc_set(&p->clc, MOD_CLC_DISR);
    ifx_dsp_kernel_reset(&p->kernel);
}

static void dsp_realize(DeviceState *dev, Error **errp) {
    IfxDsp *p = IFX_DSP(dev);
    size_t shared_ram_size;

    ifx_mod_debug_init(&p->kernel.dbg, dev, &p->regs, &ifx_dsp_debug_regs);
    ifx_clc_guard_mmio(&p->clc, &p->kernel.dbg, &p->regs, 0);
    if (!ifx_dsp_kernel_realize(&p->kernel, errp))
        return;

    shared_ram_size = p->kernel.config->shared_size * sizeof(uint16_t);
    memory_region_init_io(&p->ram, OBJECT(dev), &ram_io_ops, p, "ifx-dsp-ram", shared_ram_size);
    memory_region_add_subregion(&p->mmio, DSP_RAM0, &p->ram);
    debug_channel_attach_mr(&p->kernel.dbg, &p->ram, DSP_RAM_BASE);
    ifx_clc_guard_extra_mmio(&p->clc, &p->kernel.dbg, &p->ram, 0);

    ifx_dsp_kernel_set_ms_clock_hz(&p->kernel, clock_get_hz(p->ms_clock));
    ifx_clc_set(&p->clc, MOD_CLC_DISR);
}

static void dsp_class_init(ObjectClass *klass, const void *_data) {
    DeviceClass *dc = DEVICE_CLASS(klass);

    device_class_set_legacy_reset(dc, dsp_reset);
    dc->realize = dsp_realize;
}

static const TypeInfo dsp_info = {
    .name           = TYPE_IFX_DSP,
    .parent         = TYPE_IFX_DSP_KERNEL,
    .instance_size  = sizeof(struct IfxDsp),
    .instance_init  = dsp_init,
    .class_init     = dsp_class_init,
};

static void dsp_register_types(void) {
    type_register_static(&dsp_info);
}
type_init(dsp_register_types)
