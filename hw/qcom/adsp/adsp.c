/* SPDX-License-Identifier: GPL-2.0-or-later */
#include "qemu/osdep.h"
#include "hw/core/qdev-clock.h"
#include "hw/core/qdev-properties.h"
#include "hw/qcom/adie.h"
#include "hw/qcom/gsm-core.h"
#include "qapi/error.h"
#include "qemu/bswap.h"
#include "qemu/units.h"

#include "adsp.h"
#include "firmware.h"

typedef struct AdspBankInfo AdspBankInfo;

struct AdspBankInfo {
    const char *name;
    uint32_t offset;
    uint32_t size;
};

static const AdspBankInfo ADSP_BANKS[ADSP_BANK_COUNT] = {
    [ADSP_BANK_A] = { "ADSP_BANK_A", 0x000000, 32 * KiB },
    [ADSP_BANK_B] = { "ADSP_BANK_B", 0x200000, 32 * KiB },
    [ADSP_BANK_C] = { "ADSP_BANK_C", 0x400000, 32 * KiB },
    [ADSP_BANK_PROGRAM] = { "ADSP_PROGRAM", 0x800000, 20 * KiB },
};

void *adsp_get_memory(QcomAdsp *p, uint32_t addr, size_t size) {
    for (size_t i = 0; i < ARRAY_SIZE(ADSP_BANKS); i++) {
        const AdspBankInfo *bank = &ADSP_BANKS[i];

        if (addr >= bank->offset && addr - bank->offset + size <= bank->size)
            return (uint8_t *) memory_region_get_ram_ptr(&p->banks[i]) + (addr - bank->offset);
    }
    DEBUG_GUEST_ERROR(&p->dbg, "no DSP memory at %06X\n", addr);
    return NULL;
}

uint16_t adsp_read16(QcomAdsp *p, uint32_t addr) {
    const void *memory = adsp_get_memory(p, addr, sizeof(uint16_t));

    return memory ? lduw_le_p(memory) : 0;
}

uint32_t adsp_read32(QcomAdsp *p, uint32_t addr) {
    const void *memory = adsp_get_memory(p, addr, sizeof(uint32_t));

    return memory ? ldl_le_p(memory) : 0;
}

void adsp_write16(QcomAdsp *p, uint32_t addr, uint16_t value) {
    void *memory = adsp_get_memory(p, addr, sizeof(uint16_t));

    if (memory)
        stw_le_p(memory, value);
}

static void adsp_update_clock(QcomAdsp *p) {
    bool is_clocked = clock_is_enabled(p->clock);

    qcom_clock_gate_set_open(&p->clock_gate, is_clocked);
    memory_region_transaction_begin();
    for (size_t i = 0; i < ARRAY_SIZE(p->banks); i++)
        memory_region_set_enabled(&p->banks[i], is_clocked);
    memory_region_transaction_commit();

    if (is_clocked) {
        adsp_firmware_resume(p->firmware);
    } else {
        adsp_firmware_pause(p->firmware);
    }
}

static void adsp_write_reset(QcomAdsp *p, uint32_t value) {
    bool was_in_reset = p->reset & ADSP_RESET_RESET;

    p->reset = value;
    if (value & ADSP_RESET_RESET) {
        adsp_firmware_stop(p->firmware);
    } else if (was_in_reset) {
        adsp_firmware_start(p->firmware);
    }
}

static uint64_t adsp_io_read(void *opaque, hwaddr addr, unsigned _size) {
    QcomAdsp *p = opaque;

    switch (addr) {
        case ADSP_RESET:
            return p->reset;
        default:
            return 0;
    }
}

static void adsp_io_write(void *opaque, hwaddr addr, uint64_t value, unsigned _size) {
    QcomAdsp *p = opaque;

    switch (addr) {
        case ADSP_RESET:
            adsp_write_reset(p, value);
            break;
        case ADSP_CMD_INT:
            if (value & ADSP_CMD_INT_REQUEST)
                adsp_firmware_handle_command_interrupt(p->firmware);
            break;
        default:
            break;
    }
}

static const MemoryRegionOps adsp_io_ops = {
    .read = adsp_io_read,
    .write = adsp_io_write,
    .endianness = DEVICE_LITTLE_ENDIAN,
    .valid = {
        .min_access_size = 1,
        .max_access_size = 4,
    },
};

static void adsp_handle_vfr(void *opaque, int _id, int level) {
    QcomAdsp *p = opaque;

    if (level && clock_is_enabled(p->clock))
        adsp_firmware_handle_vfr(p->firmware, qcom_gsm_core_get_vfr_ns(p->gsm_core));
}

static void adsp_handle_clock(void *opaque, ClockEvent _event) {
    QcomAdsp *p = opaque;

    if (DEVICE(p)->realized)
        adsp_update_clock(p);
}

static void adsp_init(Object *obj) {
    QcomAdsp *p = QCOM_ADSP(obj);

    memory_region_init_io(&p->mmio, obj, &adsp_io_ops, p, TYPE_QCOM_ADSP, ADSP_IO_SIZE);
    sysbus_init_mmio(SYS_BUS_DEVICE(obj), &p->mmio);
    for (size_t i = 0; i < ARRAY_SIZE(p->irqs); i++)
        sysbus_init_irq(SYS_BUS_DEVICE(obj), &p->irqs[i]);
    qdev_init_gpio_in_named(DEVICE(obj), adsp_handle_vfr, "VFR", 1);
    p->clock = qdev_init_clock_in(DEVICE(obj), "ADSP_CLK", adsp_handle_clock, p, ClockUpdate);
    p->firmware = adsp_firmware_new(p);
}

static void adsp_realize(DeviceState *dev, Error **errp) {
    QcomAdsp *p = QCOM_ADSP(dev);

    if (!p->adie) {
        error_setg(errp, "link property 'adie' is not set");
        return;
    }
    if (!p->gsm_core) {
        error_setg(errp, "link property 'gsm-core' is not set");
        return;
    }
    debug_channel_init_device_regs(&p->dbg, dev, &qcom_adsp_debug_regs);
    debug_channel_attach_mr(&p->dbg, &p->mmio, 0);
    qcom_clock_gate_init(&p->clock_gate, &p->dbg, &p->mmio, p->clock, HWADDR_MAX);
    for (size_t i = 0; i < ARRAY_SIZE(p->banks); i++) {
        const AdspBankInfo *bank = &ADSP_BANKS[i];

        if (!memory_region_init_ram(&p->banks[i], OBJECT(p), bank->name, bank->size, errp))
            return;
        memory_region_add_subregion(&p->mmio, bank->offset, &p->banks[i]);
    }
}

static void adsp_finalize(Object *obj) {
    adsp_firmware_free(QCOM_ADSP(obj)->firmware);
}

static void adsp_reset(DeviceState *dev) {
    QcomAdsp *p = QCOM_ADSP(dev);

    p->reset = ADSP_RESET_RESET;
    adsp_firmware_stop(p->firmware);
    adsp_update_clock(p);
}

static const Property adsp_properties[] = {
    DEFINE_PROP_LINK("adie", QcomAdsp, adie, TYPE_QCOM_ADIE, DeviceState *),
    DEFINE_PROP_LINK("gsm-core", QcomAdsp, gsm_core, TYPE_QCOM_GSM_CORE, DeviceState *),
};

static void adsp_class_init(ObjectClass *klass, const void *_data) {
    DeviceClass *dc = DEVICE_CLASS(klass);

    device_class_set_props(dc, adsp_properties);
    dc->realize = adsp_realize;
    device_class_set_legacy_reset(dc, adsp_reset);
}

static const TypeInfo adsp_types[] = {
    {
        .name = TYPE_QCOM_ADSP,
        .parent = TYPE_SYS_BUS_DEVICE,
        .instance_size = sizeof(QcomAdsp),
        .instance_init = adsp_init,
        .instance_finalize = adsp_finalize,
        .class_init = adsp_class_init,
    },
};

DEFINE_TYPES(adsp_types)
