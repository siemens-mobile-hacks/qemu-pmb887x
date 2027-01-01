/* SPDX-License-Identifier: GPL-2.0-or-later */
#ifndef HW_TIMER_PWM_BUS_H
#define HW_TIMER_PWM_BUS_H

#include "hw/core/bus-port.h"
#include "hw/core/pin-group.h"
#include "hw/core/pinmux.h"

#define TYPE_PWM_BUS "pwm-bus"
OBJECT_DECLARE_SIMPLE_TYPE(PWMBus, PWM_BUS)

typedef struct PWMSignal PWMSignal;
typedef struct PWMSinkPort PWMSinkPort;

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
    bool line_level;
};

enum PWMPin {
    PWM_PIN_OUT,
    PWM_PIN_IN,
    PWM_PINS,
};

extern const PinProtocol pwm_pin_protocol;

PWMBus *pwm_bus_init(DeviceState *parent, const char *name, void (*sinks_changed)(DeviceState *parent));
bool pwm_bus_has_sinks(PWMBus *bus);
void pwm_sink_port_init(
    PWMSinkPort *port,
    DeviceState *dev,
    const char *name,
    void (*update)(PWMSinkPort *port, const PWMSignal *signal, int64_t now_ns)
);
/*
 * Give the sink port the input line @line and declare it as the port's pin
 * group. While the port is bound the sink follows the bus signal; otherwise
 * it sees the constant level of @line.
 */
void pwm_sink_port_add_pin(PWMSinkPort *port, const char *line);
/*
 * Declare that the GPIO output line named like @bus carries it: the line
 * names the pad function and has the level of a constant signal. A waveform
 * travels only on the bus and leaves the line low.
 */
void pwm_bus_add_pin(PWMBus *bus);
/* Stop driving the line of @bus, for example while its pin is an input. */
void pwm_bus_set_released(PWMBus *bus, bool is_released);
/*
 * PinLevelSourceClass::get_level for a device whose output lines are its PWM
 * buses: the level of the bus named @line.
 */
int pwm_bus_get_line_level(PinLevelSource *source, const char *line, int n, int64_t now_ns);
void pwm_bus_set(PWMBus *bus, const PWMSignal *signal, int64_t now_ns);
bool pwm_bus_source_level(const PWMBus *bus, int64_t now_ns);
bool pwm_signal_level(const PWMSignal *signal, int64_t now_ns);
uint64_t pwm_signal_high_time_ns(const PWMSignal *signal, int64_t now_ns);

#endif
