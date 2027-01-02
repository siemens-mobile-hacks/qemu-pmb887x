/* SPDX-License-Identifier: GPL-2.0-or-later */
#ifndef HW_SSI_SSI_PORT_H
#define HW_SSI_SSI_PORT_H

#include "hw/core/bus-port.h"
#include "hw/core/pin-group.h"
#include "hw/ssi/ssi.h"

/*
 * An SSI target is a device that talks to an SSI bus through a bus port
 * instead of being a child of the bus. The device decodes its own chip
 * select line; the port endpoint passes every bus transfer to it while the
 * port is bound.
 */
#define TYPE_SSI_TARGET "ssi-target"

typedef struct SSITarget SSITarget;
typedef struct SSITargetClass SSITargetClass;

DECLARE_CLASS_CHECKERS(SSITargetClass, SSI_TARGET, TYPE_SSI_TARGET)
#define SSI_TARGET(obj) INTERFACE_CHECK(SSITarget, (obj), TYPE_SSI_TARGET)

struct SSITargetClass {
    InterfaceClass parent_class;
    uint32_t (*transfer)(SSITarget *target, uint32_t data);
    void (*transfer_block)(SSITarget *target, const uint32_t *tx, uint32_t *rx, size_t count);
    /* WASM PORT FAST PATH (removable): D9, see ssi_transfer_bytes() */
    void (*transfer_bytes)(SSITarget *target, const uint8_t *tx, size_t count);
};

typedef struct SSITargetPort SSITargetPort;

struct SSITargetPort {
    QDevBusPort parent;
    SSITarget *target;
    qemu_irq serial_out;
};

void ssi_target_port_init(SSITargetPort *port, DeviceState *dev, const char *name, SSITarget *target);

#define SSI_PARALLEL_MAX_DATA_LINES 16

/*
 * Pin roles of the two SSI wirings: the parallel 8080 interface (write and
 * read strobes, optional data lines) and the serial interface (clock, data to
 * the target, data from the target). Every line has a controller role and a
 * target role.
 */
enum SSIParallelPin {
    SSI_PARALLEL_PIN_WR,
    SSI_PARALLEL_PIN_RD,
    SSI_PARALLEL_PIN_D0,
    SSI_PARALLEL_PIN_TARGET_WR = SSI_PARALLEL_PIN_D0 + SSI_PARALLEL_MAX_DATA_LINES,
    SSI_PARALLEL_PIN_TARGET_RD,
    SSI_PARALLEL_PIN_TARGET_D0,
    SSI_PARALLEL_PINS = SSI_PARALLEL_PIN_TARGET_D0 + SSI_PARALLEL_MAX_DATA_LINES,
};

enum SSISerialPin {
    SSI_SERIAL_PIN_SCLK,
    SSI_SERIAL_PIN_MTSR,
    SSI_SERIAL_PIN_MRST,
    SSI_SERIAL_PIN_TARGET_SCLK,
    SSI_SERIAL_PIN_TARGET_MTSR,
    SSI_SERIAL_PIN_TARGET_MRST,
    SSI_SERIAL_PINS,
};

extern const PinProtocol ssi_parallel_pin_protocol;
extern const PinProtocol ssi_serial_pin_protocol;

/*
 * Give the target port @port the serial lines @sclk, @sdi (data to the
 * target) and @sdo (data from the target) and declare them as its serial
 * pin group. The words still travel on the SSI bus; the lines carry no
 * state of their own.
 */
void ssi_target_port_add_serial_pins(SSITargetPort *port, const char *sclk, const char *sdi, const char *sdo);

#endif
