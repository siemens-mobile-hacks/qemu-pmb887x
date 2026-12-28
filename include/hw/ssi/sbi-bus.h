/* SPDX-License-Identifier: GPL-2.0-or-later */
#pragma once

#include "hw/core/qdev.h"

/*
 * The Qualcomm serial bus interface at the level of register accesses: the
 * master addresses a slave by its 6-bit address and reads or writes one of
 * its 128 registers of 8 bits.
 */
#define TYPE_SBI_BUS "sbi-bus"
OBJECT_DECLARE_SIMPLE_TYPE(SbiBus, SBI_BUS)

#define TYPE_SBI_SLAVE "sbi-slave"
OBJECT_DECLARE_TYPE(SbiSlave, SbiSlaveClass, SBI_SLAVE)

struct SbiBus {
    BusState parent_obj;
};

struct SbiSlave {
    DeviceState parent_obj;
};

struct SbiSlaveClass {
    DeviceClass parent_class;
    uint8_t address;
    uint8_t (*read)(SbiSlave *slave, uint8_t reg, int64_t end_ns);
    void (*write)(SbiSlave *slave, uint8_t reg, uint8_t value, int64_t end_ns);
};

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
