/* SPDX-License-Identifier: GPL-2.0-or-later */
#include "qemu/osdep.h"
#include "qemu/bitops.h"

#include "hw/ifx/dsp/peripheral/internal.h"
#include "hw/ifx/dsp/peripheral/regs.h"

/*
 * WASM PORT FAST PATH (removable): dsp_bus_advance() only counts cycles
 * while they end before the first cycle at which a device can do anything
 * but count them itself, and dsp_bus_flush() hands the devices the sum:
 * before an access to a device that takes cycles, and before anything else
 * that changes one. An active device that dsp_bus_get_horizon() has no
 * horizon for keeps the bus advancing on every call, and so does a device
 * it does not know.
 */
#define DSP_BUS_HORIZON_MAX ((size_t) 1 << 24)

static void dsp_device_debug_print(const DebugChannel *ch, const DebugIoAccess *io, GString *out) {
    if (ch->io_format_opaque) {
        debug_regs_format.print(ch, io, out);
    } else {
        debug_io_print_access(ch->name, io, 4, out);
    }
    g_string_append_printf(out, " (PC: %05" PRIX64 ")", io->pc);
}

static const DebugIoFormat dsp_device_debug_format = {
    .print = dsp_device_debug_print,
};

DspDevice *dsp_device_create(
    const IfxDspPeripheralConfig *config,
    const DebugChannel *parent,
    const DspDeviceOps *ops,
    void *state
) {
    DspDevice *device = g_new0(DspDevice, 1);
    device->config = config;
    device->ops = ops;
    device->state = state;

    debug_channel_init_child(&device->dbg, parent, config->name);
    device->dbg.io_format = &dsp_device_debug_format;
    device->dbg.io_format_opaque = config->regs;
    return device;
}

static void dsp_device_destroy(DspDevice *device) {
    device->ops->destroy(device);
    debug_channel_cleanup(&device->dbg);
    g_free(device);
}

static bool dsp_bus_device_takes_cycles(const IfxDspPeripheralConfig *config) {
    switch (config->type) {
        case IFX_DSP_PERIPHERAL_BASEBAND:
        case IFX_DSP_PERIPHERAL_CIPHER:
        case IFX_DSP_PERIPHERAL_DSP:
        case IFX_DSP_PERIPHERAL_INTERRUPT:
        case IFX_DSP_PERIPHERAL_MCS:
        case IFX_DSP_PERIPHERAL_XBIU:
            return false;

        default:
            return true;
    }
}

static DspDevice *dsp_bus_create_device(DspBus *bus, const IfxDspPeripheralConfig *config) {
    DspDevice *device;

    switch (config->type) {
        case IFX_DSP_PERIPHERAL_AFE:
            g_assert(bus->interrupt != NULL);

            device = afe_create(config, bus->dbg, bus->interrupt, &bus->host,
                bus->ports.afe_ep, bus->ports.afe_eppa, bus->ports.afe_mic1, bus->ports.afe_mic2);
            bus->afe = device;
            return device;

        case IFX_DSP_PERIPHERAL_BASEBAND:
            g_assert(bus->interrupt != NULL);

            device = baseband_create(config, bus->dbg, bus->interrupt, &bus->host);
            bus->baseband = device;
            return device;

        case IFX_DSP_PERIPHERAL_DSP:
            device = control_create(config, bus->dbg, &bus->host);
            bus->dsp = device;
            return device;

        case IFX_DSP_PERIPHERAL_CIPHER:
            g_assert(bus->interrupt != NULL);

            device = cipher_create(config, bus->dbg, bus->interrupt, &bus->host);
            bus->cipher = device;
            return device;

        case IFX_DSP_PERIPHERAL_CHANNEL_DECODER:
            g_assert(bus->interrupt != NULL);

            device = chdec_create(config, bus->dbg, bus->interrupt);
            bus->channel_decoder = device;
            return device;

        case IFX_DSP_PERIPHERAL_EQUALIZER:
            g_assert(bus->interrupt != NULL);

            device = equalizer_create(config, bus->dbg, bus->interrupt);
            bus->equalizer = device;
            return device;

        case IFX_DSP_PERIPHERAL_INTERRUPT:
            device = dsp_int_create(config, bus->dbg, &bus->host);
            bus->interrupt = device;
            return device;

        case IFX_DSP_PERIPHERAL_I2S:
            g_assert(bus->interrupt != NULL);
            g_assert(bus->i2s_count < ARRAY_SIZE(bus->i2s));

            const DspI2sPort *i2s_port = &bus->ports.i2s[bus->i2s_count];
            uint16_t interrupt_flag = (uint16_t) BIT(bus->i2s_count * 2);
            device = dsp_i2s_create(config, bus->dbg, bus->interrupt, &bus->host, i2s_port, interrupt_flag);
            bus->i2s[bus->i2s_count++] = device;
            return device;

        case IFX_DSP_PERIPHERAL_I2S_TX:
            g_assert(bus->interrupt != NULL);

            device = dsp_i2s_tx_create(config, bus->dbg, bus->interrupt);
            bus->i2s_tx = device;
            return device;

        case IFX_DSP_PERIPHERAL_MCS:
            device = mcs_create(config, bus->dbg, &bus->host);
            bus->mcs = device;
            return device;

        case IFX_DSP_PERIPHERAL_MODULATOR:
            g_assert(bus->interrupt != NULL);

            device = modulator_create(config, bus->dbg, bus->interrupt, &bus->host);
            bus->modulator = device;
            return device;

        case IFX_DSP_PERIPHERAL_SSC:
            g_assert(bus->interrupt != NULL);

            device = ssc_create(config, bus->dbg, bus->interrupt, &bus->host);
            bus->ssc = device;
            return device;

        case IFX_DSP_PERIPHERAL_TIMER1:
            g_assert(bus->interrupt != NULL);

            device = timer1_create(config, bus->dbg, bus->interrupt);
            bus->timer1 = device;
            return device;

        case IFX_DSP_PERIPHERAL_TIMER2:
            g_assert(bus->interrupt != NULL);

            device = timer2_create(config, bus->dbg, bus->interrupt);
            bus->timer2 = device;
            return device;

        default:
            return unknown_create(config, bus->dbg);
    }
}

DspBus *dsp_bus_create(
    const IfxDspConfig *config,
    const DspHost *host,
    const DspPorts *ports,
    const DebugChannel *dbg
) {
    DspBus *bus = g_new0(DspBus, 1);
    bus->dbg = dbg;
    bus->device_count = config->peripheral_count;
    bus->host = *host;
    bus->ports = *ports;
    bus->devices = g_new0(DspDevice *, bus->device_count);
    for (size_t i = 0; i < bus->device_count; i++) {
        bus->devices[i] = dsp_bus_create_device(bus, &config->peripherals[i]);
        bus->devices[i]->dsp_config = config;
    }

    size_t timed = 0;
    for (size_t i = 0; i < bus->device_count; i++) {
        bus->devices[i]->timed = dsp_bus_device_takes_cycles(&config->peripherals[i]);
        timed += bus->devices[i]->timed;
    }
    if (timed == bus->i2s_count + (bus->afe != NULL) + (bus->channel_decoder != NULL) +
            (bus->equalizer != NULL) + (bus->i2s_tx != NULL) + (bus->modulator != NULL) +
            (bus->ssc != NULL) + (bus->timer1 != NULL) + (bus->timer2 != NULL))
        bus->horizon_max = DSP_BUS_HORIZON_MAX;

    bus->fallback_config = (IfxDspPeripheralConfig) {
        .name = "UNKNOWN",
        .base = config->mmio_base,
        .size = config->mmio_size,
    };
    bus->fallback = unknown_create(&bus->fallback_config, dbg);

    bus->routes = g_new(DspRoute, config->mmio_size);
    for (size_t offset = 0; offset < config->mmio_size; offset++) {
        bus->routes[offset].device = bus->fallback;
        bus->routes[offset].offset = offset;
    }

    for (size_t i = 0; i < bus->device_count; i++) {
        size_t base_offset = config->peripherals[i].base - config->mmio_base;
        for (size_t offset = 0; offset < config->peripherals[i].size; offset++) {
            bus->routes[base_offset + offset].device = bus->devices[i];
            bus->routes[base_offset + offset].offset = offset;
        }
    }

    g_assert(bus->interrupt != NULL);
    g_assert(bus->mcs != NULL);
    g_assert(bus->dsp != NULL);
    return bus;
}

void dsp_bus_destroy(DspBus *bus) {
    if (bus == NULL)
        return;

    dsp_device_destroy(bus->fallback);
    for (size_t i = 0; i < bus->device_count; i++)
        dsp_device_destroy(bus->devices[i]);

    g_free(bus->routes);
    g_free(bus->devices);
    g_free(bus);
}

void dsp_bus_reset(DspBus *bus) {
    bus->pending_cycles = 0;
    bus->horizon_cycles = 0;
    qatomic_set(&bus->gsm_signals, 0);
    bus->fallback->ops->reset(bus->fallback);
    for (size_t i = 0; i < bus->device_count; i++)
        bus->devices[i]->ops->reset(bus->devices[i]);
}

void dsp_bus_set_clock_hz(DspBus *bus, uint32_t frequency_hz) {
    dsp_bus_flush(bus);
    if (bus->afe != NULL)
        afe_set_clock_hz(bus->afe, frequency_hz);
    if (bus->cipher != NULL)
        cipher_set_clock_hz(bus->cipher, frequency_hz);
    for (size_t i = 0; i < bus->i2s_count; i++)
        dsp_i2s_set_clock_hz(bus->i2s[i], frequency_hz);
    if (bus->i2s_tx != NULL)
        dsp_i2s_tx_set_clock_hz(bus->i2s_tx, frequency_hz);
    if (bus->modulator != NULL)
        modulator_set_clock_hz(bus->modulator, frequency_hz);
}

void dsp_bus_set_ms_clock_hz(DspBus *bus, uint32_t frequency_hz) {
    dsp_bus_flush(bus);
    if (bus->afe != NULL)
        afe_set_ms_clock_hz(bus->afe, frequency_hz);
    for (size_t i = 0; i < bus->i2s_count; i++)
        dsp_i2s_set_ms_clock_hz(bus->i2s[i], frequency_hz);
    if (bus->i2s_tx != NULL)
        dsp_i2s_tx_set_ms_clock_hz(bus->i2s_tx, frequency_hz);
    if (bus->modulator != NULL)
        modulator_set_ms_clock_hz(bus->modulator, frequency_hz);
}

void dsp_bus_update_time(DspBus *bus) {
    if (bus->cipher != NULL)
        cipher_update_time(bus->cipher);
}

static void dsp_bus_advance_devices(DspBus *bus, bool baseband) {
    size_t cycles = bus->pending_cycles;

    bus->pending_cycles = 0;
    if (bus->afe != NULL && afe_is_active(bus->afe))
        afe_advance(bus->afe, cycles);
    if (baseband)
        baseband_advance(bus->baseband);
    if (bus->channel_decoder != NULL && chdec_is_active(bus->channel_decoder))
        chdec_advance(bus->channel_decoder, cycles);
    if (bus->equalizer != NULL && equalizer_is_active(bus->equalizer))
        equalizer_advance(bus->equalizer, cycles);
    for (size_t i = 0; i < bus->i2s_count; i++)
        if (dsp_i2s_is_active(bus->i2s[i]))
            dsp_i2s_advance(bus->i2s[i], cycles);
    if (bus->i2s_tx != NULL && dsp_i2s_tx_is_active(bus->i2s_tx))
        dsp_i2s_tx_advance(bus->i2s_tx, cycles);
    if (bus->modulator != NULL && modulator_is_active(bus->modulator))
        modulator_advance(bus->modulator, cycles);
    if (bus->ssc != NULL && ssc_is_active(bus->ssc))
        ssc_advance(bus->ssc, cycles);
    if (bus->timer1 != NULL && timer1_is_active(bus->timer1))
        timer1_advance(bus->timer1, cycles);
    if (bus->timer2 != NULL && timer2_is_active(bus->timer2))
        timer2_advance(bus->timer2, cycles);
}

static size_t dsp_bus_get_horizon(const DspBus *bus) {
    size_t cycles = bus->horizon_max;

    if (bus->afe != NULL && afe_is_active(bus->afe))
        return 0;
    if (bus->channel_decoder != NULL && chdec_is_active(bus->channel_decoder))
        return 0;
    if (bus->equalizer != NULL && equalizer_is_active(bus->equalizer))
        return 0;
    if (bus->i2s_tx != NULL && dsp_i2s_tx_is_active(bus->i2s_tx))
        return 0;
    if (bus->modulator != NULL && modulator_is_active(bus->modulator))
        return 0;
    if (bus->ssc != NULL && ssc_is_active(bus->ssc))
        return 0;
    if (bus->timer1 != NULL && timer1_is_active(bus->timer1))
        return 0;
    for (size_t i = 0; i < bus->i2s_count; i++)
        cycles = MIN(cycles, dsp_i2s_get_cycles_until_frame(bus->i2s[i]));
    if (bus->timer2 != NULL && timer2_is_active(bus->timer2))
        cycles = MIN(cycles, timer2_get_cycles_until_interrupt(bus->timer2));
    return cycles;
}

void dsp_bus_flush(DspBus *bus) {
    if (bus->pending_cycles != 0)
        dsp_bus_advance_devices(bus, false);
    bus->horizon_cycles = 0;
}

void dsp_bus_advance(DspBus *bus, size_t cycles) {
    bool baseband = bus->baseband != NULL && baseband_is_active(bus->baseband);

    bus->pending_cycles += cycles;
    if (bus->pending_cycles < bus->horizon_cycles && !baseband)
        return;
    dsp_bus_advance_devices(bus, baseband);
    bus->horizon_cycles = dsp_bus_get_horizon(bus);
}

void dsp_bus_advance_idle(DspBus *bus, size_t cycles) {
    dsp_bus_advance(bus, cycles);
}

size_t dsp_bus_get_cycles_until_event(const DspBus *bus) {
    size_t cycles = SIZE_MAX;

    if (bus->afe != NULL && afe_is_active(bus->afe))
        cycles = afe_get_cycles_until_event(bus->afe);
    for (size_t i = 0; i < bus->i2s_count; i++)
        cycles = MIN(cycles, dsp_i2s_get_cycles_until_receive_interrupt(bus->i2s[i]));
    if (bus->modulator != NULL && modulator_is_active(bus->modulator))
        cycles = MIN(cycles, modulator_get_cycles_until_interrupt(bus->modulator));
    if (cycles != SIZE_MAX)
        cycles -= bus->pending_cycles;
    return cycles;
}

bool dsp_bus_needs_core_catchup(const DspBus *bus) {
    if (bus->baseband != NULL && baseband_is_active(bus->baseband))
        return true;
    if (bus->afe != NULL && afe_is_active(bus->afe))
        return true;
    if (bus->channel_decoder != NULL && chdec_is_active(bus->channel_decoder))
        return true;
    if (bus->equalizer != NULL && equalizer_is_active(bus->equalizer))
        return true;
    for (size_t i = 0; i < bus->i2s_count; i++)
        if (dsp_i2s_is_active(bus->i2s[i]))
            return true;
    if (bus->i2s_tx != NULL && dsp_i2s_tx_is_active(bus->i2s_tx))
        return true;
    if (bus->modulator != NULL && modulator_is_active(bus->modulator))
        return true;
    if (bus->ssc != NULL && ssc_is_active(bus->ssc))
        return true;
    return false;
}

uint16_t dsp_bus_read(DspBus *bus, uint16_t address) {
    size_t offset = address - bus->fallback_config.base;
    uint32_t pc = bus->host.get_pc(bus->host.opaque);
    uint16_t value;

    if (offset < bus->fallback_config.size)
        return dsp_bus_read_at(bus, address, pc);
    bus->fallback->ops->read(bus->fallback, offset, pc, &value);
    return value;
}

void dsp_bus_write(DspBus *bus, uint16_t address, uint16_t value) {
    size_t offset = address - bus->fallback_config.base;
    uint32_t pc = bus->host.get_pc(bus->host.opaque);

    if (offset < bus->fallback_config.size) {
        dsp_bus_write_at(bus, address, value, pc);
        return;
    }
    bus->fallback->ops->write(bus->fallback, offset, pc, value);
}

uint16_t dsp_bus_external_read(DspBus *bus, size_t index) {
    dsp_bus_flush(bus);
    if (index == 0 && bus->channel_decoder != NULL)
        return chdec_external_read(bus->channel_decoder);
    if (index == 1 && bus->equalizer != NULL)
        return equalizer_external_read(bus->equalizer);
    return 0;
}

void dsp_bus_external_write(DspBus *bus, size_t index, uint16_t value) {
    dsp_bus_flush(bus);
    if (index == 0 && bus->channel_decoder != NULL)
        chdec_external_write(bus->channel_decoder, value);
    if (index == 1 && bus->equalizer != NULL)
        equalizer_external_write(bus->equalizer, value);
}

uint8_t dsp_bus_get_irq_lines(DspBus *bus) {
    return dsp_int_get_lines(bus->interrupt);
}

uint16_t dsp_bus_get_irq_flags(DspBus *bus, size_t group) {
    return dsp_int_get_flags(bus->interrupt, group);
}

uint16_t dsp_bus_get_irq_pending_flags(DspBus *bus, size_t group) {
    return dsp_int_get_pending_flags(bus->interrupt, group);
}

void dsp_bus_set_request(DspBus *bus, size_t index, bool level) {
    dsp_int_set_request(bus->interrupt, index, level);
}

void dsp_bus_set_input(DspBus *bus, size_t index, bool level) {
    int edge = control_set_input(bus->dsp, index, level);
    uint16_t flag;

    if (edge == 0)
        return;
    flag = (uint16_t) BIT(4 + index * 2 + (edge < 0));
    dsp_int_set_flags(bus->interrupt, 2, flag);
}

void dsp_bus_set_iq_bus(DspBus *bus, IQBus *iq_bus) {
    if (bus->baseband != NULL)
        baseband_set_iq_bus(bus->baseband, iq_bus);
    if (bus->modulator != NULL)
        modulator_set_iq_bus(bus->modulator, iq_bus);
}

void dsp_bus_commit_transmit(DspBus *bus, int64_t idle_until_ns) {
    if (bus->modulator != NULL)
        modulator_commit_transmit(bus->modulator, idle_until_ns);
}

void dsp_bus_set_gsm_signal(
    DspBus *bus,
    IfxDspGsmSignal signal,
    bool level,
    int64_t timestamp_ns
) {
    uint16_t mask;
    uint16_t old_signals;

    g_assert(signal < IFX_DSP_GSM_SIGNAL_COUNT);

    mask = (uint16_t) BIT(signal);
    old_signals = qatomic_read(&bus->gsm_signals);
    if (((old_signals & mask) != 0) == level)
        return;
    if (level) {
        qatomic_or(&bus->gsm_signals, mask);
    } else {
        qatomic_and(&bus->gsm_signals, (uint16_t) ~mask);
    }

    if (signal <= IFX_DSP_GSM_SIGNAL_RXON) {
        if (bus->baseband != NULL)
            baseband_set_signal(bus->baseband, signal, level, timestamp_ns);
        return;
    }

    if (signal == IFX_DSP_GSM_SIGNAL_CODON) {
        dsp_bus_flush(bus);
        if (bus->modulator != NULL)
            modulator_set_codon(bus->modulator, level, timestamp_ns);

        uint16_t flag = level ? TEAK_INT_FINTA0_CODONHI : TEAK_INT_FINTA0_CODONLO;
        dsp_int_set_flags(bus->interrupt, 0, flag);
        return;
    }

    if (signal == IFX_DSP_GSM_SIGNAL_FRAME && level)
        dsp_int_set_flags(bus->interrupt, 0, TEAK_INT_FINTA0_FRAME);

    if (signal == IFX_DSP_GSM_SIGNAL_SYSMCU && level)
        dsp_int_set_flags(bus->interrupt, 1, TEAK_INT_FINTB0_SYSMCU);
}

uint16_t dsp_bus_get_outputs(DspBus *bus) {
    return control_get_outputs(bus->dsp);
}

uint16_t dsp_bus_take_output_events(DspBus *bus) {
    return control_take_output_events(bus->dsp);
}

uint16_t dsp_bus_get_comm(DspBus *bus) {
    return mcs_get_flags(bus->mcs);
}

void dsp_bus_set_comm(DspBus *bus, uint16_t value) {
    mcs_set_flags(bus->mcs, value);
}

void dsp_bus_clear_comm(DspBus *bus, uint16_t value) {
    mcs_clear_flags(bus->mcs, value);
}

uint16_t dsp_bus_take_comm_clear(DspBus *bus) {
    return mcs_take_clear(bus->mcs);
}

uint16_t dsp_bus_take_mcu_irqs(DspBus *bus) {
    return dsp_int_take_mcu_events(bus->interrupt);
}

uint16_t dsp_bus_get_mcu_semaphores(DspBus *bus) {
    return mcs_get_mcu_semaphore_status(bus->mcs);
}

void dsp_bus_request_mcu_semaphores(DspBus *bus, uint16_t value) {
    mcs_request_mcu_semaphores(bus->mcs, value);
}

void dsp_bus_release_mcu_semaphores(DspBus *bus, uint16_t value) {
    mcs_release_mcu_semaphores(bus->mcs, value);
}
