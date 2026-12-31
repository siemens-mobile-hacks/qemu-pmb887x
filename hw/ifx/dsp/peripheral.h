/* SPDX-License-Identifier: GPL-2.0-or-later */
#ifndef HW_IFX_DSP_PERIPHERAL_H
#define HW_IFX_DSP_PERIPHERAL_H

#include <stdbool.h>

#include "hw/audio/audio-input.h"
#include "hw/audio/audio-line.h"
#include "hw/audio/i2s.h"
#include "hw/core/irq.h"
#include "hw/ifx/dsp/config.h"
#include "hw/ifx/dsp-signals.h"

typedef struct DspBus DspBus;
typedef struct DspClocks DspClocks;
typedef struct DspI2sPort DspI2sPort;
typedef struct DspPorts DspPorts;
typedef struct IQBus IQBus;
typedef struct DspRuntime DspRuntime;
typedef struct SSIBus SSIBus;

#define DSP_I2S_COUNT       2
#define DSP_CORE_IRQ_COUNT  3

struct DspClocks {
    uint32_t core_hz;
    uint32_t peripheral_hz;
    uint32_t afe_hz;
    uint32_t baseband_hz;
};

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
    IQBus *iq;
    SSIBus *ssc;
    qemu_irq *mcu_irqs;
};

DspBus *dsp_bus_create(
    const IfxDspConfig *config,
    Object *parent,
    DspRuntime *runtime,
    qemu_irq *core_irqs,
    const DspPorts *ports,
    const DebugChannel *dbg
);
void dsp_bus_destroy(DspBus *bus);
DeviceState *dsp_bus_get_peripheral(const DspBus *bus, IfxDspPeripheralType type);
void dsp_bus_reset(DspBus *bus);
void dsp_bus_set_position(DspBus *bus, int64_t position_ns);
void dsp_bus_set_clocks(DspBus *bus, const DspClocks *clocks, int64_t position_ns);
void dsp_bus_set_ms_clock_hz(DspBus *bus, uint32_t frequency_hz);
void dsp_bus_advance(DspBus *bus, size_t cycles);
size_t dsp_bus_get_cycles_until_event(DspBus *bus);
bool dsp_bus_needs_core_catchup(const DspBus *bus);
uint16_t dsp_bus_read(DspBus *bus, uint16_t address);
void dsp_bus_write(DspBus *bus, uint16_t address, uint16_t value);
uint16_t dsp_bus_external_read(DspBus *bus, size_t index);
void dsp_bus_external_write(DspBus *bus, size_t index, uint16_t value);
void dsp_bus_set_request(DspBus *bus, size_t index, bool level);
void dsp_bus_set_input(DspBus *bus, size_t index, bool level);
void dsp_bus_commit_transmit(DspBus *bus, int64_t idle_until_ns);
void dsp_bus_set_gsm_signal(
    DspBus *bus,
    IfxDspGsmSignal signal,
    bool level,
    int64_t timestamp_ns
);

#endif
