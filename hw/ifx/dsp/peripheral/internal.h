/* SPDX-License-Identifier: GPL-2.0-or-later */
#ifndef HW_IFX_DSP_PERIPHERAL_INTERNAL_H
#define HW_IFX_DSP_PERIPHERAL_INTERNAL_H

#include "hw/core/clock.h"
#include "hw/core/irq.h"
#include "hw/core/sysbus.h"
#include "hw/ifx/dsp/peripheral.h"
#include "hw/ifx/dsp/runtime.h"
#include "hw/ifx/dsp/time.h"
#include "system/debug-channel.h"

#define TYPE_IFX_DSP_PERIPHERAL "ifx-dsp-peripheral"
#define TYPE_IFX_DSP_AFE        "ifx-dsp-afe"
#define TYPE_IFX_DSP_BASEBAND   "ifx-dsp-baseband"
#define TYPE_IFX_DSP_CHDEC      "ifx-dsp-chdec"
#define TYPE_IFX_DSP_CIPHER     "ifx-dsp-cipher"
#define TYPE_IFX_DSP_CONTROL    "ifx-dsp-control"
#define TYPE_IFX_DSP_CONTROL_V3 "ifx-dsp-control-v3"
#define TYPE_IFX_DSP_EQUALIZER  "ifx-dsp-equalizer"
#define TYPE_IFX_DSP_I2S        "ifx-dsp-i2s"
#define TYPE_IFX_DSP_I2S_TX     "ifx-dsp-i2s-tx"
#define TYPE_IFX_DSP_INT        "ifx-dsp-int"
#define TYPE_IFX_DSP_INT_V2     "ifx-dsp-int-v2"
#define TYPE_IFX_DSP_MCS        "ifx-dsp-mcs"
#define TYPE_IFX_DSP_MODULATOR  "ifx-dsp-modulator"
#define TYPE_IFX_DSP_SSC        "ifx-dsp-ssc"
#define TYPE_IFX_DSP_TIMER1     "ifx-dsp-timer1"
#define TYPE_IFX_DSP_TIMER2     "ifx-dsp-timer2"
#define TYPE_IFX_DSP_UNKNOWN    "ifx-dsp-unknown"

OBJECT_DECLARE_TYPE(DspPeripheral, DspPeripheralClass, IFX_DSP_PERIPHERAL)

/* The creator fills the fields from config to parent_dbg before realize. */
struct DspPeripheral {
    SysBusDevice parent_obj;
    /* Every update needs the class, so it is looked up once. */
    const DspPeripheralClass *class;
    const IfxDspPeripheralConfig *config;
    uint16_t hardware_version;
    DspRuntime *runtime;
    DspTime *time;
    const DebugChannel *parent_dbg;
    MemoryRegion mmio;
    DebugChannel dbg;
    Clock *clock;
    Clock *ms_clock;
    uint32_t clock_hz;
    uint32_t ms_clock_hz;
    QEMUTimer *event_timer;
    QEMUTimer *background_timer;
    int64_t base_ns;
    uint64_t taken_cycles;
};

struct DspPeripheralClass {
    SysBusDeviceClass parent_class;
    const MemoryRegionOps *mmio_ops;
    /* Brings the state to the current time and arms the timers. */
    void (*update)(DspPeripheral *peripheral);
    void (*clock_changed)(DspPeripheral *peripheral);
    bool (*is_active)(DspPeripheral *peripheral);
};

/* Module clock cycles since the previous call. */
size_t dsp_peripheral_take_cycles(DspPeripheral *peripheral);
/* The timers count from the last dsp_peripheral_take_cycles(); SIZE_MAX stops them. */
void dsp_peripheral_arm_event(DspPeripheral *peripheral, size_t cycles);
void dsp_peripheral_arm_background(DspPeripheral *peripheral, size_t cycles);
/* After the position of the DSP was set. */
void dsp_peripheral_restart_time(DspPeripheral *peripheral);
void dsp_peripheral_debug_io(DspPeripheral *peripheral, uint16_t offset, uint16_t value, bool is_write);

void afe_set_buses(
    DeviceState *dev,
    AudioLineBus *ep_bus,
    AudioLineBus *eppa_bus,
    AudioInputBus *mic1_bus,
    AudioInputBus *mic2_bus
);

void baseband_connect(DeviceState *dev, DeviceState *interrupt, IQBus *iq_bus);
void baseband_set_signal(DeviceState *dev, IfxDspGsmSignal signal, bool level, int64_t timestamp_ns);

uint16_t chdec_external_read(DeviceState *dev);
void chdec_external_write(DeviceState *dev, uint16_t value);

size_t cipher_get_ram_word_bits(const IfxDspPeripheralConfig *config);

int control_set_input(DeviceState *dev, size_t index, bool level);
uint16_t control_get_outputs(DeviceState *dev);
uint16_t control_take_output_events(DeviceState *dev);

uint16_t equalizer_external_read(DeviceState *dev);
void equalizer_external_write(DeviceState *dev, uint16_t value);

void dsp_i2s_set_port(DeviceState *dev, const DspI2sPort *port);

uint8_t dsp_int_get_lines(DeviceState *dev);
uint16_t dsp_int_get_flags(DeviceState *dev, size_t group);
uint16_t dsp_int_get_pending_flags(DeviceState *dev, size_t group);
void dsp_int_set_flags(DeviceState *dev, size_t group, uint16_t flags);

uint16_t mcs_get_flags(DeviceState *dev);
void mcs_set_flags(DeviceState *dev, uint16_t value);
void mcs_clear_flags(DeviceState *dev, uint16_t value);
uint16_t mcs_take_clear(DeviceState *dev);
uint16_t mcs_get_mcu_semaphore_status(DeviceState *dev);
void mcs_request_mcu_semaphores(DeviceState *dev, uint16_t value);
void mcs_release_mcu_semaphores(DeviceState *dev, uint16_t value);

uint16_t modulator_ram_stored_bits(uint16_t hardware_version);
void modulator_set_iq_bus(DeviceState *dev, IQBus *iq_bus);
void modulator_set_codon(DeviceState *dev, bool level, int64_t timestamp_ns);
void modulator_commit_transmit(DeviceState *dev, int64_t idle_until_ns);
void ssc_set_bus(DeviceState *dev, SSIBus *bus);

#endif
