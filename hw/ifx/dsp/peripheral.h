#ifndef HW_ARM_PMB887X_DSP_PERIPHERAL_H
#define HW_ARM_PMB887X_DSP_PERIPHERAL_H

#include <stdbool.h>

#include "hw/audio/audio-input.h"
#include "hw/audio/audio-line.h"
#include "hw/audio/i2s.h"
#include "hw/arm/pmb887x/dsp/config.h"
#include "hw/arm/pmb887x/dsp/signals.h"

typedef struct dsp_bus_t dsp_bus_t;
typedef struct dsp_host_t dsp_host_t;
typedef struct dsp_i2s_port_t dsp_i2s_port_t;
typedef struct dsp_ports_t dsp_ports_t;
typedef struct IQBus IQBus;

#define DSP_I2S_COUNT   2

struct dsp_i2s_port_t {
    I2STxBus *tx_bus;
    I2SRxBus *rx_bus;
};

struct dsp_ports_t {
    dsp_i2s_port_t i2s[DSP_I2S_COUNT];
    AudioLineBus *afe_ep;
    AudioLineBus *afe_eppa;
    AudioInputBus *afe_mic1;
    AudioInputBus *afe_mic2;
};

struct dsp_host_t {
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

dsp_bus_t *dsp_bus_create(
    const pmb887x_dsp_config_t *config,
    const dsp_host_t *host,
    const dsp_ports_t *ports,
    const DebugChannel *dbg
);
void dsp_bus_destroy(dsp_bus_t *bus);
void dsp_bus_reset(dsp_bus_t *bus);
void dsp_bus_set_clock_hz(dsp_bus_t *bus, uint32_t frequency_hz);
void dsp_bus_set_ms_clock_hz(dsp_bus_t *bus, uint32_t frequency_hz);
void dsp_bus_update_time(dsp_bus_t *bus);
void dsp_bus_advance(dsp_bus_t *bus, size_t cycles);
void dsp_bus_advance_idle(dsp_bus_t *bus, size_t cycles);
size_t dsp_bus_get_cycles_until_event(const dsp_bus_t *bus);
bool dsp_bus_needs_core_catchup(const dsp_bus_t *bus);
uint16_t dsp_bus_read(dsp_bus_t *bus, uint16_t address);
void dsp_bus_write(dsp_bus_t *bus, uint16_t address, uint16_t value);
uint16_t dsp_bus_external_read(dsp_bus_t *bus, size_t index);
void dsp_bus_external_write(dsp_bus_t *bus, size_t index, uint16_t value);
uint8_t dsp_bus_get_irq_lines(dsp_bus_t *bus);
uint16_t dsp_bus_get_irq_flags(dsp_bus_t *bus, size_t group);
uint16_t dsp_bus_get_irq_pending_flags(dsp_bus_t *bus, size_t group);
void dsp_bus_set_request(dsp_bus_t *bus, size_t index, bool level);
void dsp_bus_set_input(dsp_bus_t *bus, size_t index, bool level);
void dsp_bus_set_iq_bus(dsp_bus_t *bus, IQBus *iq_bus);
void dsp_bus_commit_transmit(dsp_bus_t *bus, int64_t idle_until_ns);
void dsp_bus_set_gsm_signal(
    dsp_bus_t *bus,
    pmb887x_dsp_gsm_signal_t signal,
    bool level,
    int64_t timestamp_ns
);
uint16_t dsp_bus_get_outputs(dsp_bus_t *bus);
uint16_t dsp_bus_take_output_events(dsp_bus_t *bus);
uint16_t dsp_bus_get_comm(dsp_bus_t *bus);
void dsp_bus_set_comm(dsp_bus_t *bus, uint16_t value);
void dsp_bus_clear_comm(dsp_bus_t *bus, uint16_t value);
uint16_t dsp_bus_take_comm_clear(dsp_bus_t *bus);
uint16_t dsp_bus_take_mcu_irqs(dsp_bus_t *bus);
uint16_t dsp_bus_get_mcu_semaphores(dsp_bus_t *bus);
void dsp_bus_request_mcu_semaphores(dsp_bus_t *bus, uint16_t value);
void dsp_bus_release_mcu_semaphores(dsp_bus_t *bus, uint16_t value);

#endif
