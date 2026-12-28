/* SPDX-License-Identifier: GPL-2.0-or-later */
#include "qemu/osdep.h"
#include "hw/core/qdev-clock.h"
#include "hw/core/sysbus.h"
#include "hw/qcom/mod.h"
#include "hw/ssi/sbi-bus.h"
#include "system/debug-channel.h"

#include "regs.h"

#define TYPE_QCOM_SBI "qcom-sbi"
OBJECT_DECLARE_SIMPLE_TYPE(QcomSbi, QCOM_SBI)

#define SBI_MAX_ACCESSES 3

/*
 * A frame has a start clock and the address byte, then a register and a data byte per access. A pause clock precedes
 * every byte but the first one.
 */
#define SBI_HEADER_CLOCKS 9
#define SBI_ACCESS_CLOCKS 18

struct QcomSbi {
    SysBusDevice parent_obj;
    MemoryRegion mmio;
    DebugChannel dbg;
    QcomClockGate clock_gate;
    Clock *clock;
    SbiBus bus;

    QcomCycleTimer access_timer;
    uint32_t accesses[SBI_MAX_ACCESSES];
    int accesses_count;
    int access_index;
    uint8_t rdata[SBI_MAX_ACCESSES];
    bool is_busy;

    uint32_t ctrl;
    uint32_t cfg;
    uint32_t start;
    uint32_t slave_id;
    uint32_t done;
    uint32_t clk_en;
};

static bool sbi_is_clocked(QcomSbi *p) {
    return (p->clk_en & SBI_CLK_EN_EN) && clock_get_hz(p->clock);
}

static uint32_t sbi_get_sbck_hz(QcomSbi *p) {
    uint32_t divider = ((p->ctrl & SBI_CTRL_DIVIDER) >> SBI_CTRL_DIVIDER_SHIFT) + 1;

    return sbi_is_clocked(p) ? clock_get_hz(p->clock) / divider : 0;
}

static void sbi_update_rate(QcomSbi *p) {
    qcom_cycle_timer_set_hz(&p->access_timer, qemu_clock_get_ns(QEMU_CLOCK_VIRTUAL), sbi_get_sbck_hz(p));
}

static void sbi_update_clock(QcomSbi *p) {
    qcom_clock_gate_set_open(&p->clock_gate, sbi_is_clocked(p));
    sbi_update_rate(p);
}

static void sbi_handle_clock(void *opaque, ClockEvent _event) {
    QcomSbi *p = opaque;

    if (DEVICE(p)->realized)
        sbi_update_clock(p);
}

static void sbi_push_access(QcomSbi *p, uint32_t value) {
    if (p->is_busy || p->accesses_count == SBI_MAX_ACCESSES) {
        DEBUG_GUEST_ERROR(&p->dbg, "access %04X does not fit into the operation\n", value);
        return;
    }
    p->accesses[p->accesses_count++] = value;
}

static void sbi_start(QcomSbi *p) {
    if (p->is_busy) {
        DEBUG_GUEST_ERROR(&p->dbg, "start of an operation while another one is in progress\n");
        return;
    }
    if ((p->cfg & SBI_CFG_MODE) != SBI_CFG_MODE_FAST)
        DEBUG_UNIMP(&p->dbg, "transfer mode of CFG = %08X\n", p->cfg);

    uint32_t clocks = SBI_HEADER_CLOCKS + (p->accesses_count ? SBI_ACCESS_CLOCKS : 0);
    p->is_busy = true;
    p->access_index = 0;
    qcom_cycle_timer_start(&p->access_timer, qemu_clock_get_ns(QEMU_CLOCK_VIRTUAL), clocks, sbi_get_sbck_hz(p));
}

static void sbi_execute_access(QcomSbi *p, uint32_t access, int64_t end_ns) {
    uint8_t address = (p->cfg & SBI_CFG_SLAVE_ID) >> SBI_CFG_SLAVE_ID_SHIFT;
    uint8_t reg = (access & SBI_CMD_REG) >> SBI_CMD_REG_SHIFT;

    if ((p->cfg & SBI_CFG_MODE) != SBI_CFG_MODE_FAST)
        return;
    if (!(access & SBI_CMD_READ)) {
        sbi_bus_write(&p->bus, address, reg, access & SBI_CMD_DATA, end_ns);
        return;
    }

    p->rdata[2] = p->rdata[1];
    p->rdata[1] = p->rdata[0];
    p->rdata[0] = sbi_bus_read(&p->bus, address, reg, end_ns);
}

static void sbi_handle_access_timer(void *opaque) {
    QcomSbi *p = opaque;
    int64_t now_ns = qemu_clock_get_ns(QEMU_CLOCK_VIRTUAL);

    while (p->is_busy && p->access_timer.end_ns <= now_ns) {
        int64_t end_ns = p->access_timer.end_ns;

        qcom_cycle_timer_stop(&p->access_timer);
        if (p->access_index < p->accesses_count)
            sbi_execute_access(p, p->accesses[p->access_index++], end_ns);
        if (p->access_index < p->accesses_count) {
            qcom_cycle_timer_start(&p->access_timer, end_ns, SBI_ACCESS_CLOCKS, sbi_get_sbck_hz(p));
        } else {
            p->is_busy = false;
            p->accesses_count = 0;
            p->done = SBI_DONE_DONE;
        }
    }
}

static uint64_t sbi_io_read(void *opaque, hwaddr addr, unsigned _size) {
    QcomSbi *p = opaque;

    switch (addr) {
        case SBI_CTRL:
            return p->ctrl;
        case SBI_CFG:
            return p->cfg;
        case SBI_RDATA0:
            return p->rdata[0];
        case SBI_RDATA1:
            return p->rdata[1];
        case SBI_RDATA2:
            return p->rdata[2];
        case SBI_START:
            return p->start;
        case SBI_SLAVE_ID:
            return p->slave_id;
        case SBI_STATUS:
            return p->is_busy ? SBI_STATUS_BUSY : 0;
        case SBI_DONE:
            return p->done;
        case SBI_CLK_EN:
            return p->clk_en;
        default:
            return 0;
    }
}

static void sbi_io_write(void *opaque, hwaddr addr, uint64_t value, unsigned _size) {
    QcomSbi *p = opaque;

    switch (addr) {
        case SBI_CTRL:
            p->ctrl = value;
            sbi_update_rate(p);
            break;
        case SBI_CFG:
            p->cfg = value;
            break;
        case SBI_CMD:
            sbi_push_access(p, value);
            break;
        case SBI_START: {
            bool is_started = value & ~p->start & SBI_START_START;

            p->start = value;
            if (is_started)
                sbi_start(p);
            break;
        }
        case SBI_SLAVE_ID:
            p->slave_id = value;
            break;
        case SBI_DONE:
            p->done &= value;
            break;
        case SBI_CLK_EN:
            p->clk_en = value;
            sbi_update_clock(p);
            break;
        default:
            break;
    }
}

static const MemoryRegionOps sbi_io_ops = {
    .read = sbi_io_read,
    .write = sbi_io_write,
    .endianness = DEVICE_LITTLE_ENDIAN,
    .valid = {
        .min_access_size = 1,
        .max_access_size = 4,
    },
};

static void sbi_init(Object *obj) {
    QcomSbi *p = QCOM_SBI(obj);
    DeviceState *dev = DEVICE(obj);

    memory_region_init_io(&p->mmio, obj, &sbi_io_ops, p, TYPE_QCOM_SBI, SBI_IO_SIZE);
    sysbus_init_mmio(SYS_BUS_DEVICE(obj), &p->mmio);
    p->clock = qdev_init_clock_in(dev, "SBI_CLK", sbi_handle_clock, p, ClockUpdate);
    qbus_init(&p->bus, sizeof(p->bus), TYPE_SBI_BUS, dev, "SBI");
    sbi_bus_add_pins(&p->bus, "SBCK", "SBST", "SBDT");
    qcom_cycle_timer_init(&p->access_timer, sbi_handle_access_timer, p);
}

static void sbi_realize(DeviceState *dev, Error **_errp) {
    QcomSbi *p = QCOM_SBI(dev);

    debug_channel_init_device_regs(&p->dbg, dev, &qcom_sbi_debug_regs);
    debug_channel_attach_mr(&p->dbg, &p->mmio, 0);
    qcom_clock_gate_init(&p->clock_gate, &p->dbg, &p->mmio, p->clock, SBI_CLK_EN);
}

static void sbi_finalize(Object *obj) {
    qcom_cycle_timer_destroy(&QCOM_SBI(obj)->access_timer);
}

static void sbi_reset(DeviceState *dev) {
    QcomSbi *p = QCOM_SBI(dev);

    qcom_cycle_timer_stop(&p->access_timer);
    p->accesses_count = 0;
    p->access_index = 0;
    p->is_busy = false;
    memset(p->rdata, 0, sizeof(p->rdata));
    p->ctrl = 0;
    p->cfg = 0;
    p->start = 0;
    p->slave_id = 0;
    p->done = 0;
    p->clk_en = 0;
    sbi_update_clock(p);
}

static void sbi_class_init(ObjectClass *klass, const void *_data) {
    DeviceClass *dc = DEVICE_CLASS(klass);

    dc->realize = sbi_realize;
    device_class_set_legacy_reset(dc, sbi_reset);
}

static const TypeInfo sbi_types[] = {
    {
        .name = TYPE_QCOM_SBI,
        .parent = TYPE_SYS_BUS_DEVICE,
        .instance_size = sizeof(QcomSbi),
        .instance_init = sbi_init,
        .instance_finalize = sbi_finalize,
        .class_init = sbi_class_init,
    },
};

DEFINE_TYPES(sbi_types)
