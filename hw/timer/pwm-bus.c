/* SPDX-License-Identifier: GPL-2.0-or-later */
#include "qemu/osdep.h"
#include "qemu/timer.h"
#include "hw/core/irq.h"
#include "hw/core/pin-net.h"
#include "hw/timer/pwm-bus.h"

#define TYPE_PWM_ENDPOINT "pwm-endpoint"
OBJECT_DECLARE_SIMPLE_TYPE(PWMEndpoint, PWM_ENDPOINT)

struct PWMBus {
    BusState parent_obj;
    PWMSignal signal;
    void (*sinks_changed)(DeviceState *parent);
    qemu_irq line;
    bool is_released;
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

int pwm_bus_get_line_level(PinLevelSource *source, const char *line, int n, int64_t now_ns) {
    BusState *bus = qdev_get_child_bus(DEVICE(source), line);

    if (n || !bus || !object_dynamic_cast(OBJECT(bus), TYPE_PWM_BUS) || PWM_BUS(bus)->is_released)
        return -1;
    return pwm_bus_source_level(PWM_BUS(bus), now_ns);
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
    BusChild *child;
    QTAILQ_FOREACH(child, &BUS(bus)->children, sibling) {
        if (!child->child->realized)
            continue;
        PWMSinkPort *port = PWM_ENDPOINT(child->child)->port;
        port->update(port, &bus->signal, now_ns);
    }
}

static void pwm_bus_update_line(PWMBus *bus) {
    if (bus->is_released) {
        qemu_set_irq(bus->line, PIN_NET_RELEASED);
    } else {
        bool is_high = !bus->signal.clock_hz && bus->signal.initial_level;
        qemu_set_irq(bus->line, is_high ? PIN_NET_HIGH : PIN_NET_LOW);
    }
}

void pwm_bus_set_released(PWMBus *bus, bool is_released) {
    if (bus->is_released == is_released)
        return;

    bus->is_released = is_released;
    pwm_bus_update_line(bus);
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
    pwm_bus_notify(bus, now_ns);
    pwm_bus_update_line(bus);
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

const PinProtocol pwm_pin_protocol = {
    .name = "PWM",
    .roles = (const PinRole[PWM_PINS]) {
        [PWM_PIN_OUT] = { "OUT", PWM_PIN_IN, PIN_ROLE_OUTPUT, false },
        [PWM_PIN_IN] = { "IN", PWM_PIN_OUT, PIN_ROLE_INPUT, true },
    },
    .roles_count = PWM_PINS,
};

static void pwm_sink_port_handle_line(void *opaque, int _n, int level) {
    PWMSinkPort *port = opaque;

    port->line_level = level;
    if (!port->parent.endpoint)
        port->update(port, level ? &PWM_HIGH : &PWM_LOW, qemu_clock_get_ns(QEMU_CLOCK_VIRTUAL));
}

void pwm_sink_port_add_pin(PWMSinkPort *port, const char *line) {
    DeviceState *dev = port->parent.dev;
    const char *lines[PWM_PINS] = { [PWM_PIN_IN] = line };

    qdev_init_gpio_in_named_with_opaque(dev, pwm_sink_port_handle_line, port, line, 1);
    pin_group_add_port(dev, port->parent.name, &pwm_pin_protocol, lines, port->parent.name);
}

void pwm_bus_add_pin(PWMBus *bus) {
    DeviceState *dev = BUS(bus)->parent;
    const char *name = BUS(bus)->name;
    const char *lines[PWM_PINS] = { [PWM_PIN_OUT] = name };

    qdev_init_gpio_out_named(dev, &bus->line, name, 1);
    pin_group_add_bus(dev, name, &pwm_pin_protocol, lines, BUS(bus));
}

static void pwm_endpoint_set_connected(DeviceState *dev, bool connected) {
    PWMBus *bus = PWM_BUS(qdev_get_parent_bus(dev));
    PWMEndpoint *endpoint = PWM_ENDPOINT(dev);
    endpoint->connected = connected;
    if (bus->sinks_changed && BUS(bus)->parent->realized)
        bus->sinks_changed(BUS(bus)->parent);

    PWMSinkPort *port = endpoint->port;
    const PWMSignal *idle = port->line_level ? &PWM_HIGH : &PWM_LOW;
    const PWMSignal *signal = connected ? &bus->signal : idle;
    port->update(port, signal, qemu_clock_get_ns(QEMU_CLOCK_VIRTUAL));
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
