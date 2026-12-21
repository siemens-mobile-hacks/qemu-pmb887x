/* SPDX-License-Identifier: GPL-2.0-or-later */
#ifndef HW_IFX_DSP_PERIPHERAL_H
#define HW_IFX_DSP_PERIPHERAL_H

#include <stdbool.h>

#include "hw/audio/audio-input.h"
#include "hw/audio/audio-line.h"
#include "hw/audio/i2s.h"
#include "hw/ifx/dsp/config.h"
#include "hw/ifx/dsp-signals.h"

typedef struct DspBus DspBus;
typedef struct DspHost DspHost;
typedef struct DspI2sPort DspI2sPort;
typedef struct DspPorts DspPorts;
typedef struct IQBus IQBus;

#define DSP_I2S_COUNT   2

struct DspI2sPort {
    I2STxBus *tx_bus;
    I2SRxBus *rx_bus;
};

struct DspPorts {
    DspI2sPort i2s[DSP_I2S_COUNT];
    AudioLineBus *afe_ep;
    AudioLineBus *afe_eppa;
    AudioInputBus *afe_mic1;
    AudioInputBus *afe_mic2;
};

struct DspHost {
    void *opaque;
    void *ssc_opaque;
    void (*set_page)(void *opaque, uint16_t value);
    void (*set_core_disabled)(void *opaque, bool disabled);
    void (*set_interrupt_lines)(void *opaque, uint8_t lines);
    void (*comm_changed)(void *opaque, uint16_t flags, bool set);
    void (*events_changed)(void *opaque);
    int64_t (*get_time_ns)(void *opaque);
    uint32_t (*get_pc)(void *opaque);
    uint16_t (*data_read)(void *opaque, uint16_t address);
    void (*data_write)(void *opaque, uint16_t address, uint16_t value);
    uint32_t (*ssc_transfer)(void *opaque, uint32_t value);
};

DspBus *dsp_bus_create(
    const IfxDspConfig *config,
    const DspHost *host,
    const DspPorts *ports,
    const DebugChannel *dbg
);
void dsp_bus_destroy(DspBus *bus);
void dsp_bus_reset(DspBus *bus);
void dsp_bus_set_clock_hz(DspBus *bus, uint32_t frequency_hz);
void dsp_bus_set_ms_clock_hz(DspBus *bus, uint32_t frequency_hz);
void dsp_bus_update_time(DspBus *bus);
void dsp_bus_advance(DspBus *bus, size_t cycles);
void dsp_bus_advance_idle(DspBus *bus, size_t cycles);
size_t dsp_bus_get_cycles_until_event(const DspBus *bus);
bool dsp_bus_needs_core_catchup(const DspBus *bus);
uint16_t dsp_bus_read(DspBus *bus, uint16_t address);
void dsp_bus_write(DspBus *bus, uint16_t address, uint16_t value);
uint16_t dsp_bus_external_read(DspBus *bus, size_t index);
void dsp_bus_external_write(DspBus *bus, size_t index, uint16_t value);
uint8_t dsp_bus_get_irq_lines(DspBus *bus);
uint16_t dsp_bus_get_irq_flags(DspBus *bus, size_t group);
uint16_t dsp_bus_get_irq_pending_flags(DspBus *bus, size_t group);
void dsp_bus_set_request(DspBus *bus, size_t index, bool level);
void dsp_bus_set_input(DspBus *bus, size_t index, bool level);
void dsp_bus_set_iq_bus(DspBus *bus, IQBus *iq_bus);
void dsp_bus_commit_transmit(DspBus *bus, int64_t idle_until_ns);
void dsp_bus_set_gsm_signal(
    DspBus *bus,
    IfxDspGsmSignal signal,
    bool level,
    int64_t timestamp_ns
);
uint16_t dsp_bus_get_outputs(DspBus *bus);
uint16_t dsp_bus_take_output_events(DspBus *bus);
uint16_t dsp_bus_get_comm(DspBus *bus);
void dsp_bus_set_comm(DspBus *bus, uint16_t value);
void dsp_bus_clear_comm(DspBus *bus, uint16_t value);
uint16_t dsp_bus_take_comm_clear(DspBus *bus);
uint16_t dsp_bus_take_mcu_irqs(DspBus *bus);
uint16_t dsp_bus_get_mcu_semaphores(DspBus *bus);
void dsp_bus_request_mcu_semaphores(DspBus *bus, uint16_t value);
void dsp_bus_release_mcu_semaphores(DspBus *bus, uint16_t value);

#endif
