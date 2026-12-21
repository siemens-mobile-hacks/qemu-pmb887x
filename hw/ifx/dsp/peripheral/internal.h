/* SPDX-License-Identifier: GPL-2.0-or-later */
#ifndef HW_IFX_DSP_PERIPHERAL_INTERNAL_H
#define HW_IFX_DSP_PERIPHERAL_INTERNAL_H

#include "hw/ifx/dsp/peripheral.h"

typedef struct DspDevice DspDevice;
typedef struct DspDeviceOps DspDeviceOps;
typedef struct DspRoute DspRoute;

struct DspDeviceOps {
    void (*destroy)(DspDevice *device);
    void (*reset)(DspDevice *device);
    bool (*read)(DspDevice *device, uint16_t offset, uint32_t pc, uint16_t *value);
    bool (*write)(DspDevice *device, uint16_t offset, uint32_t pc, uint16_t value);
};

struct DspDevice {
    const IfxDspConfig *dsp_config;
    const IfxDspPeripheralConfig *config;
    const DspDeviceOps *ops;
    void *state;
    DebugChannel dbg;
    bool timed;
};

static inline void dsp_device_debug_io(
    DspDevice *device,
    uint16_t offset,
    uint16_t value,
    bool is_write,
    uint32_t pc
) {
    DEBUG_IO_ACCESS(&device->dbg, device->config->base + offset, offset, sizeof(value), value, is_write, false, pc, 0);
}

struct DspRoute {
    DspDevice *device;
    uint16_t offset;
};

struct DspBus {
    const DebugChannel *dbg;
    DspDevice **devices;
    DspRoute *routes;
    size_t device_count;
    DspDevice *fallback;
    IfxDspPeripheralConfig fallback_config;
    DspHost host;
    DspPorts ports;
    uint16_t gsm_signals;
    DspDevice *afe;
    DspDevice *baseband;
    DspDevice *channel_decoder;
    DspDevice *cipher;
    DspDevice *equalizer;
    DspDevice *interrupt;
    DspDevice *i2s[DSP_I2S_COUNT];
    DspDevice *i2s_tx;
    size_t i2s_count;
    DspDevice *mcs;
    DspDevice *modulator;
    DspDevice *dsp;
    DspDevice *ssc;
    DspDevice *timer1;
    DspDevice *timer2;
    size_t pending_cycles;
    size_t horizon_cycles;
    size_t horizon_max;
};

void dsp_bus_flush(DspBus *bus);

static inline void dsp_bus_access(DspBus *bus, const DspDevice *device) {
    if (device->timed)
        dsp_bus_flush(bus);
}

static inline uint16_t dsp_bus_read_at(DspBus *bus, uint16_t address, uint32_t pc) {
    DspRoute *route = &bus->routes[address - bus->fallback_config.base];
    DspDevice *device = route->device;
    uint16_t value;

    dsp_bus_access(bus, device);
    if (!device->ops->read(device, route->offset, pc, &value))
        bus->fallback->ops->read(bus->fallback, address - bus->fallback->config->base, pc, &value);
    return value;
}

static inline void dsp_bus_write_at(DspBus *bus, uint16_t address, uint16_t value, uint32_t pc) {
    DspRoute *route = &bus->routes[address - bus->fallback_config.base];
    DspDevice *device = route->device;

    dsp_bus_access(bus, device);
    if (!device->ops->write(device, route->offset, pc, value))
        bus->fallback->ops->write(bus->fallback, address - bus->fallback->config->base, pc, value);
}

DspDevice *dsp_device_create(
    const IfxDspPeripheralConfig *config,
    const DebugChannel *parent,
    const DspDeviceOps *ops,
    void *state
);

DspDevice *afe_create(
    const IfxDspPeripheralConfig *config,
    const DebugChannel *parent,
    DspDevice *interrupt,
    const DspHost *host,
    AudioLineBus *ep_bus,
    AudioLineBus *eppa_bus,
    AudioInputBus *mic1_bus,
    AudioInputBus *mic2_bus
);
void afe_advance(DspDevice *device, size_t cycles);
bool afe_is_active(const DspDevice *device);
size_t afe_get_cycles_until_event(const DspDevice *device);
void afe_set_clock_hz(DspDevice *device, uint32_t frequency_hz);
void afe_set_ms_clock_hz(DspDevice *device, uint32_t frequency_hz);

DspDevice *baseband_create(
    const IfxDspPeripheralConfig *config,
    const DebugChannel *parent,
    DspDevice *interrupt,
    const DspHost *host
);
void baseband_set_signal(
    DspDevice *device,
    IfxDspGsmSignal signal,
    bool level,
    int64_t timestamp_ns
);
void baseband_set_iq_bus(DspDevice *device, IQBus *iq_bus);
void baseband_advance(DspDevice *device);
bool baseband_is_active(const DspDevice *device);

DspDevice *chdec_create(
    const IfxDspPeripheralConfig *config,
    const DebugChannel *parent,
    DspDevice *interrupt
);
void chdec_advance(DspDevice *device, size_t cycles);
bool chdec_is_active(const DspDevice *device);
uint16_t chdec_external_read(DspDevice *device);
void chdec_external_write(DspDevice *device, uint16_t value);

DspDevice *cipher_create(
    const IfxDspPeripheralConfig *config,
    const DebugChannel *parent,
    DspDevice *interrupt,
    const DspHost *host
);
void cipher_set_clock_hz(DspDevice *device, uint32_t frequency_hz);
void cipher_update_time(DspDevice *device);

DspDevice *control_create(
    const IfxDspPeripheralConfig *config,
    const DebugChannel *parent,
    const DspHost *host
);
int control_set_input(DspDevice *device, size_t index, bool level);
uint16_t control_get_outputs(DspDevice *device);
uint16_t control_take_output_events(DspDevice *device);

DspDevice *equalizer_create(
    const IfxDspPeripheralConfig *config,
    const DebugChannel *parent,
    DspDevice *interrupt
);
void equalizer_advance(DspDevice *device, size_t cycles);
bool equalizer_is_active(const DspDevice *device);
uint16_t equalizer_external_read(DspDevice *device);
void equalizer_external_write(DspDevice *device, uint16_t value);

DspDevice *dsp_i2s_create(
    const IfxDspPeripheralConfig *config,
    const DebugChannel *parent,
    DspDevice *interrupt,
    const DspHost *host,
    const DspI2sPort *i2s_port,
    uint16_t interrupt_flag
);
void dsp_i2s_set_clock_hz(DspDevice *device, uint32_t frequency_hz);
void dsp_i2s_set_ms_clock_hz(DspDevice *device, uint32_t frequency_hz);
void dsp_i2s_advance(DspDevice *device, size_t cycles);
size_t dsp_i2s_get_cycles_until_receive_interrupt(const DspDevice *device);
size_t dsp_i2s_get_cycles_until_frame(const DspDevice *device);
bool dsp_i2s_is_active(const DspDevice *device);

DspDevice *dsp_i2s_tx_create(
    const IfxDspPeripheralConfig *config,
    const DebugChannel *parent,
    DspDevice *interrupt
);
void dsp_i2s_tx_set_clock_hz(DspDevice *device, uint32_t frequency_hz);
void dsp_i2s_tx_set_ms_clock_hz(DspDevice *device, uint32_t frequency_hz);
void dsp_i2s_tx_advance(DspDevice *device, size_t cycles);
bool dsp_i2s_tx_is_active(const DspDevice *device);

DspDevice *dsp_int_create(
    const IfxDspPeripheralConfig *config,
    const DebugChannel *parent,
    const DspHost *host
);
uint8_t dsp_int_get_lines(DspDevice *device);
uint16_t dsp_int_get_flags(DspDevice *device, size_t group);
uint16_t dsp_int_get_pending_flags(DspDevice *device, size_t group);
void dsp_int_set_request(DspDevice *device, size_t index, bool level);
void dsp_int_set_flags(DspDevice *device, size_t group, uint16_t flags);
void dsp_int_set_i2s3_tx(DspDevice *device);
uint16_t dsp_int_take_mcu_events(DspDevice *device);

DspDevice *mcs_create(
    const IfxDspPeripheralConfig *config,
    const DebugChannel *parent,
    const DspHost *host
);
uint16_t mcs_get_flags(DspDevice *device);
void mcs_set_flags(DspDevice *device, uint16_t value);
void mcs_clear_flags(DspDevice *device, uint16_t value);
uint16_t mcs_take_clear(DspDevice *device);
uint16_t mcs_get_mcu_semaphore_status(DspDevice *device);
void mcs_request_mcu_semaphores(DspDevice *device, uint16_t value);
void mcs_release_mcu_semaphores(DspDevice *device, uint16_t value);

DspDevice *modulator_create(
    const IfxDspPeripheralConfig *config,
    const DebugChannel *parent,
    DspDevice *interrupt,
    const DspHost *host
);
uint16_t modulator_ram_stored_bits(uint16_t hardware_version);
void modulator_set_codon(DspDevice *device, bool level, int64_t timestamp_ns);
void modulator_set_iq_bus(DspDevice *device, IQBus *iq_bus);
void modulator_commit_transmit(DspDevice *device, int64_t idle_until_ns);
void modulator_set_clock_hz(DspDevice *device, uint32_t frequency_hz);
void modulator_set_ms_clock_hz(DspDevice *device, uint32_t frequency_hz);
void modulator_advance(DspDevice *device, size_t cycles);
size_t modulator_get_cycles_until_interrupt(const DspDevice *device);
bool modulator_is_active(const DspDevice *device);

DspDevice *ssc_create(
    const IfxDspPeripheralConfig *config,
    const DebugChannel *parent,
    DspDevice *interrupt,
    const DspHost *host
);
void ssc_advance(DspDevice *device, size_t cycles);
bool ssc_is_active(const DspDevice *device);

DspDevice *timer1_create(
    const IfxDspPeripheralConfig *config,
    const DebugChannel *parent,
    DspDevice *interrupt
);
void timer1_advance(DspDevice *device, size_t cycles);
bool timer1_is_active(const DspDevice *device);

DspDevice *timer2_create(
    const IfxDspPeripheralConfig *config,
    const DebugChannel *parent,
    DspDevice *interrupt
);
void timer2_advance(DspDevice *device, size_t cycles);
size_t timer2_get_cycles_until_interrupt(const DspDevice *device);
bool timer2_is_active(const DspDevice *device);

DspDevice *unknown_create(const IfxDspPeripheralConfig *config, const DebugChannel *parent);

#endif
