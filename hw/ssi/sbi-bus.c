/* SPDX-License-Identifier: GPL-2.0-or-later */
#include "qemu/osdep.h"
#include "hw/ssi/sbi-bus.h"

static SbiSlave *sbi_bus_find_slave(SbiBus *bus, uint8_t address) {
    BusChild *child;

    QTAILQ_FOREACH(child, &BUS(bus)->children, sibling) {
        SbiSlave *slave = SBI_SLAVE(child->child);

        if (SBI_SLAVE_GET_CLASS(slave)->address == address)
            return slave;
    }
    return NULL;
}

uint8_t sbi_bus_read(SbiBus *bus, uint8_t address, uint8_t reg, int64_t end_ns) {
    SbiSlave *slave = sbi_bus_find_slave(bus, address);

    return slave ? SBI_SLAVE_GET_CLASS(slave)->read(slave, reg, end_ns) : 0xFF;
}

void sbi_bus_write(SbiBus *bus, uint8_t address, uint8_t reg, uint8_t value, int64_t end_ns) {
    SbiSlave *slave = sbi_bus_find_slave(bus, address);

    if (slave)
        SBI_SLAVE_GET_CLASS(slave)->write(slave, reg, value, end_ns);
}

static void sbi_slave_class_init(ObjectClass *klass, const void *_data) {
    DEVICE_CLASS(klass)->bus_type = TYPE_SBI_BUS;
}

static const TypeInfo sbi_types[] = {
    {
        .name = TYPE_SBI_BUS,
        .parent = TYPE_BUS,
        .instance_size = sizeof(SbiBus),
    }, {
        .name = TYPE_SBI_SLAVE,
        .parent = TYPE_DEVICE,
        .instance_size = sizeof(SbiSlave),
        .class_size = sizeof(SbiSlaveClass),
        .class_init = sbi_slave_class_init,
        .abstract = true,
    },
};

DEFINE_TYPES(sbi_types)
