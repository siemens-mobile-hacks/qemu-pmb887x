/* SPDX-License-Identifier: GPL-2.0-or-later */
#include "qemu/osdep.h"
#include "hw/core/qdev-clock.h"
#include "hw/core/qdev-properties.h"
#include "hw/qcom/gsm-core.h"
#include "hw/qcom/stmr.h"
#include "qapi/error.h"
#include "qemu/bswap.h"
#include "qemu/units.h"

#include "firmware.h"
#include "mdsp.h"

typedef struct MdspBankInfo MdspBankInfo;

struct MdspBankInfo {
    const char *name;
    uint32_t offset;
    uint32_t size;
};

static const MdspBankInfo mdsp_banks[MDSP_BANK_COUNT] = {
    [MDSP_BANK_A] = { "BANK_A", 0x000000, 32 * KiB },
    [MDSP_BANK_B] = { "BANK_B", 0x200000, 32 * KiB },
    [MDSP_BANK_C] = { "BANK_C", 0x400000, 48 * KiB },
    [MDSP_BANK_PROGRAM] = { "PROGRAM", 0x800000, 80 * KiB },
};

void *mdsp_get_memory(QcomMdsp *p, uint32_t addr, size_t size) {
    for (size_t i = 0; i < ARRAY_SIZE(mdsp_banks); i++) {
        const MdspBankInfo *bank = &mdsp_banks[i];

        if (addr >= bank->offset && addr - bank->offset + size <= bank->size)
            return (uint8_t *) memory_region_get_ram_ptr(&p->banks[i]) + (addr - bank->offset);
    }
    DEBUG_GUEST_ERROR(&p->dbg, "no DSP memory at %06X\n", addr);
    return NULL;
}

uint16_t mdsp_read16(QcomMdsp *p, uint32_t addr) {
    const void *memory = mdsp_get_memory(p, addr, sizeof(uint16_t));

    return memory ? lduw_le_p(memory) : 0;
}

uint32_t mdsp_read32(QcomMdsp *p, uint32_t addr) {
    const void *memory = mdsp_get_memory(p, addr, sizeof(uint32_t));

    return memory ? ldl_le_p(memory) : 0;
}

void mdsp_write16(QcomMdsp *p, uint32_t addr, uint16_t value) {
    void *memory = mdsp_get_memory(p, addr, sizeof(uint16_t));

    if (memory)
        stw_le_p(memory, value);
}

void mdsp_write32(QcomMdsp *p, uint32_t addr, uint32_t value) {
    void *memory = mdsp_get_memory(p, addr, sizeof(uint32_t));

    if (memory)
        stl_le_p(memory, value);
}

static void mdsp_update_clock(QcomMdsp *p) {
    bool is_clocked = clock_is_enabled(p->clock);

    qcom_clock_gate_set_open(&p->clock_gate, is_clocked);
    memory_region_transaction_begin();
    for (size_t i = 0; i < ARRAY_SIZE(p->banks); i++)
        memory_region_set_enabled(&p->banks[i], is_clocked);
    memory_region_transaction_commit();

    if (is_clocked) {
        mdsp_firmware_resume(p->firmware);
    } else {
        mdsp_firmware_pause(p->firmware);
    }
}

static void mdsp_write_reset(QcomMdsp *p, uint32_t value) {
    bool was_in_reset = p->reset & MDSP_RESET_RESET;

    p->reset = value;
    if (value & MDSP_RESET_RESET) {
        mdsp_firmware_stop(p->firmware);
    } else if (was_in_reset) {
        mdsp_firmware_start(p->firmware);
    }
}

static uint64_t mdsp_io_read(void *opaque, hwaddr addr, unsigned _size) {
    QcomMdsp *p = opaque;

    switch (addr) {
        case MDSP_RESET:
            return p->reset;
        default:
            return 0;
    }
}

static void mdsp_io_write(void *opaque, hwaddr addr, uint64_t value, unsigned _size) {
    QcomMdsp *p = opaque;

    switch (addr) {
        case MDSP_RESET:
            mdsp_write_reset(p, value);
            break;
        case MDSP_CMD_INT:
            if (value & MDSP_CMD_INT_REQUEST)
                mdsp_firmware_handle_command_interrupt(p->firmware);
            break;
        case MDSP_DSP_INT:
            mdsp_firmware_handle_interrupts(p->firmware, value);
            break;
        default:
            break;
    }
}

static const MemoryRegionOps mdsp_io_ops = {
    .read = mdsp_io_read,
    .write = mdsp_io_write,
    .endianness = DEVICE_LITTLE_ENDIAN,
    .valid = {
        .min_access_size = 1,
        .max_access_size = 4,
    },
};

static void mdsp_handle_clock(void *opaque, ClockEvent _event) {
    QcomMdsp *p = opaque;

    if (DEVICE(p)->realized)
        mdsp_update_clock(p);
}

static void mdsp_handle_gsm_frame(void *opaque, int _n, int level) {
    QcomMdsp *p = opaque;

    if (level)
        mdsp_firmware_handle_gsm_frame(p->firmware);
}

static void mdsp_init(Object *obj) {
    QcomMdsp *p = QCOM_MDSP(obj);

    memory_region_init_io(&p->mmio, obj, &mdsp_io_ops, p, TYPE_QCOM_MDSP, MDSP_IO_SIZE);
    sysbus_init_mmio(SYS_BUS_DEVICE(obj), &p->mmio);
    for (size_t i = 0; i < ARRAY_SIZE(p->irqs); i++)
        sysbus_init_irq(SYS_BUS_DEVICE(obj), &p->irqs[i]);
    p->clock = qdev_init_clock_in(DEVICE(obj), "MDSP_CLK", mdsp_handle_clock, p, ClockUpdate);
    qdev_init_gpio_in_named(DEVICE(obj), mdsp_handle_gsm_frame, "GSM_FRAME", 1);
    p->rx_bus = IQ_BUS(qbus_new(TYPE_IQ_BUS, DEVICE(obj), "RX_CH0"));
    iq_bus_add_pins(p->rx_bus, "I_IP_CH0", "I_IM_CH0", "Q_IP_CH0", "Q_IM_CH0");
    p->tx_bus = IQ_BUS(qbus_new(TYPE_IQ_BUS, DEVICE(obj), "TX"));
    iq_bus_add_pins(p->tx_bus, "I_OUT", "I_OUT_N", "Q_OUT", "Q_OUT_N");
    p->firmware = mdsp_firmware_new(p);
}

static void mdsp_realize(DeviceState *dev, Error **errp) {
    QcomMdsp *p = QCOM_MDSP(dev);

    if (!p->sbi) {
        error_setg(errp, "link property 'sbi' is not set");
        return;
    }
    if (!p->stmr) {
        error_setg(errp, "link property 'stmr' is not set");
        return;
    }
    if (!p->gsm_core) {
        error_setg(errp, "link property 'gsm-core' is not set");
        return;
    }
    debug_channel_init_device_regs(&p->dbg, dev, &qcom_mdsp_debug_regs);
    debug_channel_attach_mr(&p->dbg, &p->mmio, 0);
    qcom_clock_gate_init(&p->clock_gate, &p->dbg, &p->mmio, p->clock, HWADDR_MAX);
    for (size_t i = 0; i < ARRAY_SIZE(p->banks); i++) {
        const MdspBankInfo *bank = &mdsp_banks[i];

        if (!memory_region_init_ram(&p->banks[i], OBJECT(p), bank->name, bank->size, errp))
            return;
        memory_region_add_subregion(&p->mmio, bank->offset, &p->banks[i]);
    }
}

static void mdsp_finalize(Object *obj) {
    mdsp_firmware_free(QCOM_MDSP(obj)->firmware);
}

static void mdsp_reset(DeviceState *dev) {
    QcomMdsp *p = QCOM_MDSP(dev);

    p->reset = MDSP_RESET_RESET;
    mdsp_firmware_stop(p->firmware);
    mdsp_update_clock(p);
}

static const Property mdsp_properties[] = {
    DEFINE_PROP_LINK("sbi", QcomMdsp, sbi, TYPE_SBI_BUS, SbiBus *),
    DEFINE_PROP_LINK("stmr", QcomMdsp, stmr, TYPE_QCOM_STMR, DeviceState *),
    DEFINE_PROP_LINK("gsm-core", QcomMdsp, gsm_core, TYPE_QCOM_GSM_CORE, DeviceState *),
};

static void mdsp_class_init(ObjectClass *klass, const void *_data) {
    DeviceClass *dc = DEVICE_CLASS(klass);

    dc->realize = mdsp_realize;
    device_class_set_legacy_reset(dc, mdsp_reset);
    device_class_set_props(dc, mdsp_properties);
}

static const TypeInfo mdsp_types[] = {
    {
        .name = TYPE_QCOM_MDSP,
        .parent = TYPE_SYS_BUS_DEVICE,
        .instance_size = sizeof(QcomMdsp),
        .instance_init = mdsp_init,
        .instance_finalize = mdsp_finalize,
        .class_init = mdsp_class_init,
    },
};

DEFINE_TYPES(mdsp_types)
