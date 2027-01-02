/* SPDX-License-Identifier: GPL-2.0-or-later */
#include "qemu/osdep.h"

#include "hw/core/qdev-properties.h"
#include "hw/ssi/ssi-port.h"
#include "qapi/error.h"
#include "qemu/module.h"

#define SSI_PARALLEL_DATA_ROLES(n) \
    [SSI_PARALLEL_PIN_D0 + (n)] = { "D" #n, SSI_PARALLEL_PIN_TARGET_D0 + (n), PIN_ROLE_BIDIRECTIONAL, false }, \
    [SSI_PARALLEL_PIN_TARGET_D0 + (n)] = { "D" #n, SSI_PARALLEL_PIN_D0 + (n), PIN_ROLE_BIDIRECTIONAL, false }

const PinProtocol ssi_parallel_pin_protocol = {
    .name = "SSI parallel",
    .roles = (const PinRole[SSI_PARALLEL_PINS]) {
        [SSI_PARALLEL_PIN_WR] = { "WR", SSI_PARALLEL_PIN_TARGET_WR, PIN_ROLE_OUTPUT, false },
        [SSI_PARALLEL_PIN_RD] = { "RD", SSI_PARALLEL_PIN_TARGET_RD, PIN_ROLE_OUTPUT, false },
        [SSI_PARALLEL_PIN_TARGET_WR] = { "WR", SSI_PARALLEL_PIN_WR, PIN_ROLE_INPUT, true },
        [SSI_PARALLEL_PIN_TARGET_RD] = { "RD", SSI_PARALLEL_PIN_RD, PIN_ROLE_INPUT, false },
        SSI_PARALLEL_DATA_ROLES(0), SSI_PARALLEL_DATA_ROLES(1), SSI_PARALLEL_DATA_ROLES(2), SSI_PARALLEL_DATA_ROLES(3),
        SSI_PARALLEL_DATA_ROLES(4), SSI_PARALLEL_DATA_ROLES(5), SSI_PARALLEL_DATA_ROLES(6), SSI_PARALLEL_DATA_ROLES(7),
        SSI_PARALLEL_DATA_ROLES(8), SSI_PARALLEL_DATA_ROLES(9), SSI_PARALLEL_DATA_ROLES(10),
        SSI_PARALLEL_DATA_ROLES(11), SSI_PARALLEL_DATA_ROLES(12), SSI_PARALLEL_DATA_ROLES(13),
        SSI_PARALLEL_DATA_ROLES(14), SSI_PARALLEL_DATA_ROLES(15),
    },
    .roles_count = SSI_PARALLEL_PINS,
};

const PinProtocol ssi_serial_pin_protocol = {
    .name = "SSI serial",
    .roles = (const PinRole[SSI_SERIAL_PINS]) {
        [SSI_SERIAL_PIN_SCLK] = { "SCLK", SSI_SERIAL_PIN_TARGET_SCLK, PIN_ROLE_OUTPUT, false },
        [SSI_SERIAL_PIN_MTSR] = { "MTSR", SSI_SERIAL_PIN_TARGET_MTSR, PIN_ROLE_OUTPUT, false },
        [SSI_SERIAL_PIN_MRST] = { "MRST", SSI_SERIAL_PIN_TARGET_MRST, PIN_ROLE_INPUT, false },
        [SSI_SERIAL_PIN_TARGET_SCLK] = { "SCLK", SSI_SERIAL_PIN_SCLK, PIN_ROLE_INPUT, true },
        [SSI_SERIAL_PIN_TARGET_MTSR] = { "MTSR", SSI_SERIAL_PIN_MTSR, PIN_ROLE_INPUT, true },
        [SSI_SERIAL_PIN_TARGET_MRST] = { "MRST", SSI_SERIAL_PIN_MRST, PIN_ROLE_OUTPUT, true },
    },
    .roles_count = SSI_SERIAL_PINS,
};

#define TYPE_SSI_TARGET_ENDPOINT "ssi-target-endpoint"
OBJECT_DECLARE_SIMPLE_TYPE(SSITargetEndpoint, SSI_TARGET_ENDPOINT)

struct SSITargetEndpoint {
    SSIPeripheral parent_obj;
    SSITarget *target;
    SSITargetClass *klass;
};

static uint32_t ssi_target_endpoint_transfer(SSIPeripheral *dev, uint32_t data) {
    /* WASM PORT FAST PATH (removable): D9, per display word, so no checked
     * cast and no interface class lookup */
    SSITargetEndpoint *endpoint = (SSITargetEndpoint *)dev;

    return endpoint->klass->transfer(endpoint->target, data);
}

static void ssi_target_endpoint_transfer_block(SSIPeripheral *dev, const uint32_t *tx, uint32_t *rx, size_t count) {
#ifdef CONFIG_TCG_WASM64
    /* WASM PORT FAST PATH (removable): D9. Use the same class cached
     * when the port was attached as the single-word and byte paths. */
    SSITargetEndpoint *endpoint = (SSITargetEndpoint *)dev;
    SSITarget *target = endpoint->target;
    SSITargetClass *tc = endpoint->klass;
#else
    SSITarget *target = SSI_TARGET_ENDPOINT(dev)->target;
    SSITargetClass *tc = SSI_TARGET_GET_CLASS(target);
#endif

    if (tc->transfer_block) {
        tc->transfer_block(target, tx, rx, count);
        return;
    }
    for (size_t i = 0; i < count; i++) {
        uint32_t reply = tc->transfer(target, tx[i]);

        if (rx)
            rx[i] = reply;
    }
}

/* WASM PORT FAST PATH (removable): D9 */
static void ssi_target_endpoint_transfer_bytes(SSIPeripheral *dev, const uint8_t *tx, size_t count) {
    SSITargetEndpoint *endpoint = (SSITargetEndpoint *)dev;

    if (endpoint->klass->transfer_bytes) {
        endpoint->klass->transfer_bytes(endpoint->target, tx, count);
        return;
    }
    for (size_t i = 0; i < count; i++)
        endpoint->klass->transfer(endpoint->target, tx[i]);
}

static void ssi_target_endpoint_realize(SSIPeripheral *_dev, Error **_errp) {
}

static uint8_t ssi_target_port_get_free_cs(SSIBus *bus) {
    uint8_t cs = 0;

    while (ssi_get_cs(bus, cs))
        cs++;
    return cs;
}

static DeviceState *ssi_target_port_create_endpoint(QDevBusPort *base, Error **_errp) {
    SSITargetPort *port = container_of(base, SSITargetPort, parent);
    DeviceState *dev = qdev_new(TYPE_SSI_TARGET_ENDPOINT);

    SSI_TARGET_ENDPOINT(dev)->target = port->target;
    SSI_TARGET_ENDPOINT(dev)->klass = SSI_TARGET_GET_CLASS(port->target);
    qdev_prop_set_uint8(dev, "cs", ssi_target_port_get_free_cs((SSIBus *) base->bus));
    return dev;
}

void ssi_target_port_init(SSITargetPort *port, DeviceState *dev, const char *name, SSITarget *target) {
    port->target = target;
    qdev_init_bus_port(dev, &port->parent, name, TYPE_SSI_BUS, ssi_target_port_create_endpoint);
}

static void ssi_target_port_handle_line(void *_opaque, int _n, int _level) {
}

void ssi_target_port_add_serial_pins(SSITargetPort *port, const char *sclk, const char *sdi, const char *sdo) {
    DeviceState *dev = port->parent.dev;
    const char *lines[SSI_SERIAL_PINS] = {
        [SSI_SERIAL_PIN_TARGET_SCLK] = sclk,
        [SSI_SERIAL_PIN_TARGET_MTSR] = sdi,
        [SSI_SERIAL_PIN_TARGET_MRST] = sdo,
    };
    g_autofree char *group = g_strdup_printf("%s-serial", port->parent.name);

    qdev_init_gpio_in_named(dev, ssi_target_port_handle_line, sclk, 1);
    qdev_init_gpio_in_named(dev, ssi_target_port_handle_line, sdi, 1);
    qdev_init_gpio_out_named(dev, &port->serial_out, sdo, 1);
    pin_group_add_port(dev, group, &ssi_serial_pin_protocol, lines, port->parent.name);
}

static void ssi_target_endpoint_class_init(ObjectClass *klass, const void *_data) {
    SSIPeripheralClass *k = SSI_PERIPHERAL_CLASS(klass);

    k->realize = ssi_target_endpoint_realize;
    k->transfer = ssi_target_endpoint_transfer;
    k->transfer_block = ssi_target_endpoint_transfer_block;
    k->transfer_bytes = ssi_target_endpoint_transfer_bytes;
    k->cs_polarity = SSI_CS_NONE;
}

static const TypeInfo ssi_port_types[] = {
    {
        .name = TYPE_SSI_TARGET,
        .parent = TYPE_INTERFACE,
        .class_size = sizeof(SSITargetClass),
    },
    {
        .name = TYPE_SSI_TARGET_ENDPOINT,
        .parent = TYPE_SSI_PERIPHERAL,
        .instance_size = sizeof(SSITargetEndpoint),
        .class_init = ssi_target_endpoint_class_init,
    },
};

DEFINE_TYPES(ssi_port_types)
