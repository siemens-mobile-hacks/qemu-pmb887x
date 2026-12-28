/* SPDX-License-Identifier: GPL-2.0-or-later */
#pragma once

#include "hw/core/bus-port.h"
#include "qom/object.h"

/*
 * The Qualcomm serial bus interface at the level of register accesses: the
 * master addresses a slave by its 6-bit address and reads or writes one of
 * its 128 registers of 8 bits. The pins only name the lines and carry no
 * level.
 */
#define TYPE_SBI_BUS "sbi-bus"
OBJECT_DECLARE_SIMPLE_TYPE(SbiBus, SBI_BUS)

#define TYPE_SBI_SLAVE "sbi-slave"

typedef struct SbiSlave SbiSlave;
typedef struct SbiSlaveClass SbiSlaveClass;
typedef struct SbiSlavePort SbiSlavePort;

#define SBI_SLAVE(obj) INTERFACE_CHECK(SbiSlave, (obj), TYPE_SBI_SLAVE)
DECLARE_CLASS_CHECKERS(SbiSlaveClass, SBI_SLAVE, TYPE_SBI_SLAVE)

struct SbiBus {
    BusState parent_obj;
    qemu_irq sbck;
    qemu_irq sbst;
    qemu_irq sbdt;
};

/**
 * SbiSlaveClass:
 * @end_ns: the virtual time when the access ends on the wire. It may differ
 * from the current time, because a master may run a list of timed accesses at once.
 */
struct SbiSlaveClass {
    InterfaceClass parent_class;
    uint8_t address;
    uint8_t (*read)(SbiSlave *slave, uint8_t reg, int64_t end_ns);
    void (*write)(SbiSlave *slave, uint8_t reg, uint8_t value, int64_t end_ns);
};

struct SbiSlavePort {
    QDevBusPort parent;
    SbiSlave *slave;
};

void sbi_bus_add_pins(SbiBus *bus, const char *sbck, const char *sbst, const char *sbdt);
void sbi_slave_port_init(SbiSlavePort *port, DeviceState *dev, const char *name, SbiSlave *slave);
void sbi_slave_port_add_pins(SbiSlavePort *port, const char *sbck, const char *sbst, const char *sbdt);

/**
 * sbi_bus_read: read register @reg of the slave @address.
 *
 * @end_ns is the virtual time when the access ends on the wire. Without a
 * slave the pull-up of the data line gives 0xFF.
 */
uint8_t sbi_bus_read(SbiBus *bus, uint8_t address, uint8_t reg, int64_t end_ns);

/**
 * sbi_bus_write: write register @reg of the slave @address.
 */
void sbi_bus_write(SbiBus *bus, uint8_t address, uint8_t reg, uint8_t value, int64_t end_ns);
