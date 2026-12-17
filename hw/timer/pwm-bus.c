/* SPDX-License-Identifier: GPL-2.0-or-later */
#include "qemu/osdep.h"
#include "qemu/timer.h"
#include "hw/timer/pwm-bus.h"

#define TYPE_PWM_ENDPOINT "pwm-endpoint"
OBJECT_DECLARE_SIMPLE_TYPE(PWMEndpoint, PWM_ENDPOINT)

struct PWMBus {
    BusState parent_obj;
    PWMSignal signal;
    PWMDrive drive;
    void (*sinks_changed)(DeviceState *parent);
};

struct PWMEndpoint {
    DeviceState parent_obj;
    PWMSinkPort *port;
    bool connected;
};

static const PWMSignal PWM_LOW = { 0 };
static const PWMSignal PWM_HIGH = { .initial_level = true };

static uint64_t pwm_elapsed_ticks(const PWMSignal *signal, uint64_t elapsed_ns, uint32_t *fraction) {
    uint64_t seconds = elapsed_ns / NANOSECONDS_PER_SECOND;
    uint64_t ns = elapsed_ns % NANOSECONDS_PER_SECOND;
    uint64_t partial = ns * signal->clock_hz + signal->fractional_tick;
    *fraction = partial % NANOSECONDS_PER_SECOND;
    return seconds * signal->clock_hz + partial / NANOSECONDS_PER_SECOND;
}

bool pwm_signal_level(const PWMSignal *signal, int64_t now_ns) {
    if (!signal->clock_hz || now_ns <= signal->epoch_ns)
        return signal->initial_level;

    uint32_t fraction;
    uint64_t ticks = pwm_elapsed_ticks(signal, now_ns - signal->epoch_ns, &fraction);
    if (!signal->rise_ticks || ticks < signal->rise_ticks)
        return signal->initial_level && (!signal->fall_ticks || ticks < signal->fall_ticks);

    uint64_t phase = ticks - signal->rise_ticks;
    if (signal->period_ticks)
        phase %= signal->period_ticks;
    return !signal->high_ticks || phase < signal->high_ticks;
}

uint64_t pwm_signal_high_time_ns(const PWMSignal *signal, int64_t now_ns) {
    if (now_ns <= signal->epoch_ns)
        return 0;

    uint64_t elapsed_ns = now_ns - signal->epoch_ns;
    if (!signal->clock_hz)
        return signal->initial_level ? elapsed_ns : 0;

    uint32_t fraction;
    uint64_t ticks = pwm_elapsed_ticks(signal, elapsed_ns, &fraction);
    if (signal->initial_level && (!signal->fall_ticks || ticks < signal->fall_ticks))
        return elapsed_ns;

    uint64_t high = signal->fall_ticks;
    uint32_t high_fraction = 0;
    if (signal->rise_ticks && ticks >= signal->rise_ticks) {
        uint64_t phase = ticks - signal->rise_ticks;
        if (signal->period_ticks) {
            high += (phase / signal->period_ticks) * signal->high_ticks;
            phase %= signal->period_ticks;
        }
        if (!signal->high_ticks || phase < signal->high_ticks) {
            high += phase;
            high_fraction = fraction;
        } else {
            high += signal->high_ticks;
        }
    }

    if (signal->initial_level) {
        high--;
        high_fraction += NANOSECONDS_PER_SECOND - signal->fractional_tick;
    }
    uint64_t seconds = high / signal->clock_hz;
    uint64_t partial = (high % signal->clock_hz) * NANOSECONDS_PER_SECOND + high_fraction;
    return seconds * NANOSECONDS_PER_SECOND + partial / signal->clock_hz;
}

bool pwm_bus_source_level(const PWMBus *bus, int64_t now_ns) {
    return pwm_signal_level(&bus->signal, now_ns);
}

static const PWMSignal *pwm_bus_get_output(const PWMBus *bus) {
    if (bus->drive == PWM_DRIVE_SIGNAL)
        return &bus->signal;
    return bus->drive == PWM_DRIVE_HIGH ? &PWM_HIGH : &PWM_LOW;
}

PWMBus *pwm_bus_init(DeviceState *parent, const char *name, void (*sinks_changed)(DeviceState *parent)) {
    PWMBus *bus = PWM_BUS(qbus_new(TYPE_PWM_BUS, parent, name));
    bus->sinks_changed = sinks_changed;
    return bus;
}

bool pwm_bus_has_sinks(PWMBus *bus) {
    BusChild *child;
    QTAILQ_FOREACH(child, &BUS(bus)->children, sibling) {
        if (PWM_ENDPOINT(child->child)->connected)
            return true;
    }
    return false;
}

static void pwm_bus_notify(PWMBus *bus, int64_t now_ns) {
    const PWMSignal *signal = pwm_bus_get_output(bus);
    BusChild *child;
    QTAILQ_FOREACH(child, &BUS(bus)->children, sibling) {
        if (!child->child->realized)
            continue;
        PWMSinkPort *port = PWM_ENDPOINT(child->child)->port;
        port->update(port, signal, now_ns);
    }
}

void pwm_bus_set_drive(PWMBus *bus, PWMDrive drive) {
    if (bus->drive == drive)
        return;

    bus->drive = drive;
    pwm_bus_notify(bus, qemu_clock_get_ns(QEMU_CLOCK_VIRTUAL));
}

void pwm_bus_set(PWMBus *bus, const PWMSignal *signal, int64_t now_ns) {
    const PWMSignal *old = &bus->signal;
    if (old->initial_level == signal->initial_level && old->clock_hz == signal->clock_hz &&
        old->epoch_ns == signal->epoch_ns && old->fractional_tick == signal->fractional_tick &&
        old->fall_ticks == signal->fall_ticks && old->rise_ticks == signal->rise_ticks &&
        old->period_ticks == signal->period_ticks && old->high_ticks == signal->high_ticks) {
        return;
    }

    bus->signal = *signal;
    if (bus->drive == PWM_DRIVE_SIGNAL)
        pwm_bus_notify(bus, now_ns);
}

static DeviceState *pwm_create_endpoint(QDevBusPort *base, Error **_errp) {
    DeviceState *dev = qdev_new(TYPE_PWM_ENDPOINT);
    PWM_ENDPOINT(dev)->port = container_of(base, PWMSinkPort, parent);
    return dev;
}

void pwm_sink_port_init(
    PWMSinkPort *port,
    DeviceState *dev,
    const char *name,
    void (*update)(PWMSinkPort *port, const PWMSignal *signal, int64_t now_ns)
) {
    port->update = update;
    qdev_init_bus_port(dev, &port->parent, name, TYPE_PWM_BUS, pwm_create_endpoint);
}

static void pwm_endpoint_set_connected(DeviceState *dev, bool connected) {
    PWMBus *bus = PWM_BUS(qdev_get_parent_bus(dev));
    PWMEndpoint *endpoint = PWM_ENDPOINT(dev);
    endpoint->connected = connected;
    if (bus->sinks_changed && BUS(bus)->parent->realized)
        bus->sinks_changed(BUS(bus)->parent);

    const PWMSignal *signal = connected ? pwm_bus_get_output(bus) : &PWM_LOW;
    endpoint->port->update(endpoint->port, signal, qemu_clock_get_ns(QEMU_CLOCK_VIRTUAL));
}

static void pwm_endpoint_realize(DeviceState *dev, Error **_errp) {
    pwm_endpoint_set_connected(dev, true);
}

static void pwm_endpoint_unrealize(DeviceState *dev) {
    pwm_endpoint_set_connected(dev, false);
}

static void pwm_endpoint_class_init(ObjectClass *klass, const void *_data) {
    DeviceClass *dc = DEVICE_CLASS(klass);
    dc->bus_type = TYPE_PWM_BUS;
    dc->realize = pwm_endpoint_realize;
    dc->unrealize = pwm_endpoint_unrealize;
}

static const TypeInfo pwm_types[] = {
    {
        .name = TYPE_PWM_BUS,
        .parent = TYPE_BUS,
        .instance_size = sizeof(PWMBus),
    },
    {
        .name = TYPE_PWM_ENDPOINT,
        .parent = TYPE_DEVICE,
        .instance_size = sizeof(PWMEndpoint),
        .class_init = pwm_endpoint_class_init,
    },
};

DEFINE_TYPES(pwm_types)
