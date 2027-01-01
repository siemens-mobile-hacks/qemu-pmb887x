/* SPDX-License-Identifier: GPL-2.0-or-later */
#include "qemu/osdep.h"
#include "qemu/atomic.h"
#include "qemu/bitops.h"

#include "hw/ifx/dsp/peripheral/internal.h"
#include "hw/ifx/dsp/peripheral/regs.h"

#define MCS_SEMAPHORE_COUNT 16
#define MCS_SEMAPHORE_STATE_BITS    4
#define MCS_SEMAPHORE_OWNER_MASK    3U
#define MCS_SEMAPHORE_MCU_WAITING   BIT(2)
#define MCS_SEMAPHORE_DSP_WAITING   BIT(3)

typedef enum McsSemaphoreOwner McsSemaphoreOwner;

enum McsSemaphoreOwner {
    MCS_SEMAPHORE_FREE,
    MCS_SEMAPHORE_MCU,
    MCS_SEMAPHORE_DSP,
};

typedef struct IfxDspMcs IfxDspMcs;

struct IfxDspMcs {
    DspPeripheral peripheral;
    MemoryRegion mcu_mmio;
    uint16_t comm_status;
    uint64_t semaphores;
};

#define TYPE_IFX_DSP_MCS "ifx-dsp-mcs"
OBJECT_DECLARE_SIMPLE_TYPE(IfxDspMcs, IFX_DSP_MCS)

static uint64_t mcs_waiting_mask(McsSemaphoreOwner owner) {
    return owner == MCS_SEMAPHORE_MCU ? MCS_SEMAPHORE_MCU_WAITING : MCS_SEMAPHORE_DSP_WAITING;
}

static uint16_t mcs_get_semaphore_status(IfxDspMcs *p, McsSemaphoreOwner owner) {
    uint64_t semaphores = qatomic_read(&p->semaphores);
    uint16_t status = 0;

    for (size_t i = 0; i < MCS_SEMAPHORE_COUNT; i++) {
        uint64_t current_owner = semaphores >> (i * MCS_SEMAPHORE_STATE_BITS) & MCS_SEMAPHORE_OWNER_MASK;
        if (current_owner != owner)
            status |= (uint16_t) BIT(i);
    }
    return status;
}

static void mcs_request_semaphores(IfxDspMcs *p, uint16_t value, McsSemaphoreOwner owner) {
    uint64_t semaphores;
    uint64_t updated;
    uint64_t waiting = mcs_waiting_mask(owner);

    do {
        semaphores = qatomic_read(&p->semaphores);
        updated = semaphores;
        for (size_t i = 0; i < MCS_SEMAPHORE_COUNT; i++) {
            uint32_t shift = i * MCS_SEMAPHORE_STATE_BITS;
            uint64_t owner_mask = (uint64_t) MCS_SEMAPHORE_OWNER_MASK << shift;
            uint64_t current_owner = semaphores & owner_mask;
            uint64_t requested_owner = (uint64_t) owner << shift;

            if ((value & BIT(i)) == 0)
                continue;

            if (current_owner == 0) {
                updated &= ~owner_mask;
                updated |= requested_owner;
            } else if (current_owner != requested_owner) {
                updated |= waiting << shift;
            }
        }
    } while (qatomic_cmpxchg(&p->semaphores, semaphores, updated) != semaphores);
}

static void mcs_release_semaphores(IfxDspMcs *p, uint16_t value, McsSemaphoreOwner owner) {
    uint64_t semaphores;
    uint64_t updated;
    McsSemaphoreOwner next_owner = owner == MCS_SEMAPHORE_MCU ? MCS_SEMAPHORE_DSP : MCS_SEMAPHORE_MCU;
    uint64_t next_waiting = mcs_waiting_mask(next_owner);

    do {
        semaphores = qatomic_read(&p->semaphores);
        updated = semaphores;
        for (size_t i = 0; i < MCS_SEMAPHORE_COUNT; i++) {
            uint32_t shift = i * MCS_SEMAPHORE_STATE_BITS;
            uint64_t owner_mask = (uint64_t) MCS_SEMAPHORE_OWNER_MASK << shift;
            uint64_t current_owner = semaphores & owner_mask;
            uint64_t releasing_owner = (uint64_t) owner << shift;

            if ((value & BIT(i)) == 0)
                continue;
            if (current_owner != releasing_owner)
                continue;

            updated &= ~owner_mask;
            if ((semaphores & (next_waiting << shift)) != 0) {
                updated &= ~(next_waiting << shift);
                updated |= (uint64_t) next_owner << shift;
            }
        }
    } while (qatomic_cmpxchg(&p->semaphores, semaphores, updated) != semaphores);
}

static void mcs_reset(DeviceState *dev) {
    IfxDspMcs *p = IFX_DSP_MCS(dev);
    uint64_t semaphores = qatomic_read(&p->semaphores);
    uint64_t preserved = 0;

    for (size_t i = 0; i < MCS_SEMAPHORE_COUNT; i++) {
        uint32_t shift = i * MCS_SEMAPHORE_STATE_BITS;
        uint64_t owner = (semaphores >> shift) & MCS_SEMAPHORE_OWNER_MASK;

        if (owner == MCS_SEMAPHORE_MCU)
            preserved |= (uint64_t) MCS_SEMAPHORE_MCU << shift;
    }

    p->comm_status = 0;
    qatomic_set(&p->semaphores, preserved);
}

static void mcs_set_flags(IfxDspMcs *p, uint16_t flags) {
    if (flags == p->comm_status)
        return;
    p->comm_status = flags;
    dsp_time_end_slice(p->peripheral.time);
}

static uint64_t mcs_read(void *opaque, hwaddr address, unsigned _size) {
    IfxDspMcs *p = opaque;
    uint16_t offset = address / sizeof(uint16_t);
    uint16_t value = 0;

    switch (offset) {
        case TEAK_MCS_CFSTA:
            value = p->comm_status;
            break;

        case TEAK_MCS_MCU_SEM:
            value = mcs_get_semaphore_status(p, MCS_SEMAPHORE_DSP);
            break;
    }

    dsp_peripheral_debug_io(&p->peripheral, offset, value, false);
    return value;
}

static void mcs_write(void *opaque, hwaddr address, uint64_t value, unsigned _size) {
    IfxDspMcs *p = opaque;
    uint16_t offset = address / sizeof(uint16_t);

    switch (offset) {
        case TEAK_MCS_CFSET:
            mcs_set_flags(p, p->comm_status | value);
            break;

        case TEAK_MCS_CFR:
            mcs_set_flags(p, p->comm_status & ~value);
            break;

        case TEAK_MCS_MCU_SEMS:
            mcs_request_semaphores(p, value, MCS_SEMAPHORE_DSP);
            break;

        case TEAK_MCS_MCU_SEMR:
            mcs_release_semaphores(p, value, MCS_SEMAPHORE_DSP);
            break;
    }

    dsp_peripheral_debug_io(&p->peripheral, offset, value, true);
}

static const MemoryRegionOps mcs_mmio_ops = {
    .read = mcs_read,
    .write = mcs_write,
    .endianness = DEVICE_LITTLE_ENDIAN,
    .valid = {
        .min_access_size = 2,
        .max_access_size = 2,
    },
};

/* The side of the MCU: the registers have the same order, and the semaphore registers act for the MCU. */
static uint64_t mcs_mcu_read(void *opaque, hwaddr address, unsigned _size) {
    IfxDspMcs *p = opaque;

    switch (address / sizeof(uint16_t)) {
        case TEAK_MCS_CFSTA:
            return p->comm_status;

        case TEAK_MCS_MCU_SEM:
            return mcs_get_semaphore_status(p, MCS_SEMAPHORE_MCU);
    }
    return 0;
}

static void mcs_mcu_write(void *opaque, hwaddr address, uint64_t value, unsigned _size) {
    IfxDspMcs *p = opaque;

    switch (address / sizeof(uint16_t)) {
        case TEAK_MCS_CFSET:
            p->comm_status |= value;
            break;

        case TEAK_MCS_CFR:
            p->comm_status &= ~value;
            break;

        case TEAK_MCS_MCU_SEMS:
            mcs_request_semaphores(p, value, MCS_SEMAPHORE_MCU);
            break;

        case TEAK_MCS_MCU_SEMR:
            mcs_release_semaphores(p, value, MCS_SEMAPHORE_MCU);
            break;
    }
}

static const MemoryRegionOps mcs_mcu_ops = {
    .read = mcs_mcu_read,
    .write = mcs_mcu_write,
    .endianness = DEVICE_LITTLE_ENDIAN,
    .valid = {
        .min_access_size = 2,
        .max_access_size = 2,
    },
};

static void mcs_init(Object *obj) {
    IfxDspMcs *p = IFX_DSP_MCS(obj);

    memory_region_init_io(&p->mcu_mmio, obj, &mcs_mcu_ops, p, "MCS-mcu",
        (TEAK_MCS_MCU_SEMR + 1) * sizeof(uint16_t));
    sysbus_init_mmio(SYS_BUS_DEVICE(obj), &p->mcu_mmio);
}

static void mcs_class_init(ObjectClass *klass, const void *_data) {
    DspPeripheralClass *class = IFX_DSP_PERIPHERAL_CLASS(klass);

    class->mmio_ops = &mcs_mmio_ops;
    device_class_set_legacy_reset(DEVICE_CLASS(klass), mcs_reset);
}

static const TypeInfo mcs_info = {
    .name = TYPE_IFX_DSP_MCS,
    .parent = TYPE_IFX_DSP_PERIPHERAL,
    .instance_size = sizeof(IfxDspMcs),
    .instance_init = mcs_init,
    .class_init = mcs_class_init,
};

static void mcs_register_types(void) {
    type_register_static(&mcs_info);
}
type_init(mcs_register_types)
