/* SPDX-License-Identifier: GPL-2.0-or-later */
#ifndef HW_TIMER_PWM_BUS_H
#define HW_TIMER_PWM_BUS_H

#include "hw/core/bus-port.h"

#define TYPE_PWM_BUS "pwm-bus"
OBJECT_DECLARE_SIMPLE_TYPE(PWMBus, PWM_BUS)

typedef enum PWMDrive PWMDrive;
typedef struct PWMSignal PWMSignal;
typedef struct PWMSinkPort PWMSinkPort;

enum PWMDrive {
    PWM_DRIVE_SIGNAL,
    PWM_DRIVE_LOW,
    PWM_DRIVE_HIGH,
};

/**
 * PWMSignal - waveform in source ticks from epoch_ns on QEMU_CLOCK_VIRTUAL
 *
 * fractional_tick is the elapsed fraction of tick zero in billionths.
 * An initially high line falls at fall_ticks. Pulses begin at rise_ticks
 * and last high_ticks. Zero edge times omit the corresponding edge, zero
 * high_ticks holds the rising edge, and zero period_ticks disables repeats.
 */
struct PWMSignal {
    int64_t epoch_ns;
    uint32_t clock_hz;
    uint32_t fractional_tick;
    bool initial_level;
    uint32_t fall_ticks;
    uint32_t rise_ticks;
    uint32_t high_ticks;
    uint32_t period_ticks;
};

struct PWMSinkPort {
    QDevBusPort parent;
    void (*update)(PWMSinkPort *port, const PWMSignal *signal, int64_t now_ns);
};

PWMBus *pwm_bus_init(DeviceState *parent, const char *name, void (*sinks_changed)(DeviceState *parent));
bool pwm_bus_has_sinks(PWMBus *bus);
void pwm_sink_port_init(
    PWMSinkPort *port,
    DeviceState *dev,
    const char *name,
    void (*update)(PWMSinkPort *port, const PWMSignal *signal, int64_t now_ns)
);
void pwm_bus_set(PWMBus *bus, const PWMSignal *signal, int64_t now_ns);
void pwm_bus_set_drive(PWMBus *bus, PWMDrive drive);
bool pwm_bus_source_level(const PWMBus *bus, int64_t now_ns);
bool pwm_signal_level(const PWMSignal *signal, int64_t now_ns);
uint64_t pwm_signal_high_time_ns(const PWMSignal *signal, int64_t now_ns);

#endif
