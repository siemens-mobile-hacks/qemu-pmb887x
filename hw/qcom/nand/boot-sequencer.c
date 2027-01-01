/* SPDX-License-Identifier: GPL-2.0-or-later */
#include "qemu/osdep.h"
#include "hw/core/clock.h"
#include "hw/core/irq.h"
#include "hw/core/qdev-clock.h"
#include "hw/core/qdev-properties.h"
#include "hw/core/sysbus.h"
#include "qapi/error.h"
#include "qemu/timer.h"
#include "system/address-spaces.h"
#include "system/debug-channel.h"

#include "regs.h"

#define TYPE_QCOM_BOOT_SEQUENCER "qcom-boot-sequencer"
OBJECT_DECLARE_SIMPLE_TYPE(QcomBootSequencer, QCOM_BOOT_SEQUENCER)

#define BOOT_PAGES 16
#define BOOT_PAGE_SIZE 512
#define BOOT_TIMEOUT_CLOCKS 8192

enum BootStep {
    BOOT_STEP_FLASH_RESET,
    BOOT_STEP_PAGE_READ,
    BOOT_STEP_DONE,
};

/*
 * After reset the hardware copies the first pages of the NAND flash to the SRAM through the NAND controller, then it
 * releases the CPU, also when the copy fails.
 */
struct QcomBootSequencer {
    SysBusDevice parent_obj;
    DebugChannel dbg;
    Clock *tcxo;
    QEMUTimer *timeout;
    qemu_irq cpu_run;
    uint32_t nand_base;
    uint32_t sram_base;
    bool is_nand_boot;

    enum BootStep step;
    uint32_t page;
};

static uint32_t boot_sequencer_read(uint32_t addr) {
    return address_space_ldl_le(&address_space_memory, addr, MEMTXATTRS_UNSPECIFIED, NULL);
}

static void boot_sequencer_write(uint32_t addr, uint32_t value) {
    address_space_stl_le(&address_space_memory, addr, value, MEMTXATTRS_UNSPECIFIED, NULL);
}

static void boot_sequencer_finish(QcomBootSequencer *p) {
    timer_del(p->timeout);
    p->step = BOOT_STEP_DONE;
    qemu_irq_raise(p->cpu_run);
}

static void boot_sequencer_start_operation(QcomBootSequencer *p, uint32_t operation) {
    int64_t timeout_ns = clock_ticks_to_ns(p->tcxo, BOOT_TIMEOUT_CLOCKS);

    timer_mod(p->timeout, qemu_clock_get_ns(QEMU_CLOCK_VIRTUAL) + timeout_ns);
    boot_sequencer_write(p->nand_base + NAND_FLASH_CMD, operation);
}

static void boot_sequencer_read_page(QcomBootSequencer *p) {
    p->step = BOOT_STEP_PAGE_READ;
    boot_sequencer_write(p->nand_base + NAND_FLASH_ADDR, p->page << NAND_FLASH_ADDR_PAGE_SHIFT);
    boot_sequencer_start_operation(p, NAND_FLASH_CMD_OP_CMD_PAGE_READ);
}

static bool boot_sequencer_copy_page(QcomBootSequencer *p) {
    uint32_t errors = NAND_FLASH_STATUS_UNK3 | NAND_FLASH_STATUS_UNK7;

    if (boot_sequencer_read(p->nand_base + NAND_FLASH_STATUS) & errors)
        return false;
    for (uint32_t i = 0; i < BOOT_PAGE_SIZE; i += sizeof(uint32_t)) {
        uint32_t word = boot_sequencer_read(p->nand_base + NAND_BUFFER_BASE + i);
        boot_sequencer_write(p->sram_base + p->page * BOOT_PAGE_SIZE + i, word);
    }
    return true;
}

static void boot_sequencer_handle_done(void *opaque, int _n, int level) {
    QcomBootSequencer *p = opaque;

    if (!level || p->step == BOOT_STEP_DONE)
        return;

    if (p->step == BOOT_STEP_PAGE_READ) {
        if (!boot_sequencer_copy_page(p)) {
            DEBUG_LOG(&p->dbg, "can't read page %u\n", p->page);
            boot_sequencer_finish(p);
            return;
        }
        p->page++;
    }
    if (p->page == BOOT_PAGES) {
        boot_sequencer_finish(p);
        return;
    }
    boot_sequencer_read_page(p);
}

static void boot_sequencer_handle_timeout(void *opaque) {
    QcomBootSequencer *p = opaque;

    DEBUG_LOG(&p->dbg, "the NAND controller does not answer\n");
    boot_sequencer_finish(p);
}

static void boot_sequencer_set_mode(void *opaque, int _n, int level) {
    QCOM_BOOT_SEQUENCER(opaque)->is_nand_boot = level;
}

static void boot_sequencer_reset_hold(Object *obj, ResetType _type) {
    QcomBootSequencer *p = QCOM_BOOT_SEQUENCER(obj);

    timer_del(p->timeout);
    p->step = BOOT_STEP_DONE;
    p->page = 0;
    qemu_irq_lower(p->cpu_run);
}

static void boot_sequencer_reset_exit(Object *obj, ResetType _type) {
    QcomBootSequencer *p = QCOM_BOOT_SEQUENCER(obj);

    if (!p->is_nand_boot) {
        boot_sequencer_finish(p);
        return;
    }
    p->step = BOOT_STEP_FLASH_RESET;
    boot_sequencer_start_operation(p, NAND_FLASH_CMD_OP_CMD_FLASH_RESET);
}

static void boot_sequencer_init(Object *obj) {
    QcomBootSequencer *p = QCOM_BOOT_SEQUENCER(obj);
    DeviceState *dev = DEVICE(obj);

    p->tcxo = qdev_init_clock_in(dev, "TCXO", NULL, NULL, 0);
    qdev_init_gpio_in_named(dev, boot_sequencer_handle_done, "NAND_DONE", 1);
    qdev_init_gpio_in_named(dev, boot_sequencer_set_mode, "BOOT_MODE", 1);
    qdev_init_gpio_out_named(dev, &p->cpu_run, "CPU_RUN", 1);
}

static void boot_sequencer_realize(DeviceState *dev, Error **errp) {
    QcomBootSequencer *p = QCOM_BOOT_SEQUENCER(dev);

    if (!clock_has_source(p->tcxo)) {
        error_setg(errp, "the clock TCXO is not connected");
        return;
    }
    debug_channel_init_device(&p->dbg, dev);
    p->timeout = timer_new_ns(QEMU_CLOCK_VIRTUAL, boot_sequencer_handle_timeout, p);
}

static const Property boot_sequencer_properties[] = {
    DEFINE_PROP_UINT32("nand-base", QcomBootSequencer, nand_base, 0),
    DEFINE_PROP_UINT32("sram-base", QcomBootSequencer, sram_base, 0),
};

static void boot_sequencer_class_init(ObjectClass *klass, const void *_data) {
    DeviceClass *dc = DEVICE_CLASS(klass);
    ResettableClass *rc = RESETTABLE_CLASS(klass);

    dc->realize = boot_sequencer_realize;
    device_class_set_props(dc, boot_sequencer_properties);
    rc->phases.hold = boot_sequencer_reset_hold;
    rc->phases.exit = boot_sequencer_reset_exit;
}

static const TypeInfo boot_sequencer_types[] = {
    {
        .name = TYPE_QCOM_BOOT_SEQUENCER,
        .parent = TYPE_SYS_BUS_DEVICE,
        .instance_size = sizeof(QcomBootSequencer),
        .instance_init = boot_sequencer_init,
        .class_init = boot_sequencer_class_init,
    },
};

DEFINE_TYPES(boot_sequencer_types)
