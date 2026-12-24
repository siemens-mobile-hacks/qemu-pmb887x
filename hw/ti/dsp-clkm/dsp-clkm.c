/* SPDX-License-Identifier: GPL-2.0-or-later */
#include "qemu/osdep.h"
#include "hw/core/irq.h"
#include "hw/core/qdev-clock.h"
#include "hw/core/sysbus.h"
#include "system/debug-channel.h"

#include "regs.h"

#define TYPE_TI_DSP_CLKM "ti-dsp-clkm"
OBJECT_DECLARE_SIMPLE_TYPE(TiDspClkm, TI_DSP_CLKM)

/* SPRU678A Figure 6: DSPTIM_CK is CK_GEN2 / 2 with TIMXO, DSPWD_CK is CLKIN / 14. */
#define DSP_CLKM_DSPTIM_CK_GEN2_DIVIDER 2
#define DSP_CLKM_DSPWD_DIVIDER 14

#define DSP_CLKM_SYSST_RESET_FLAGS (DSP_CLKM_DSP_SYSST_POR | DSP_CLKM_DSP_SYSST_EXT_RST | \
    DSP_CLKM_DSP_SYSST_ARM_WDRST | DSP_CLKM_DSP_SYSST_GLOB_SWRST | DSP_CLKM_DSP_SYSST_DSP_WDRST)

/*
 * CLKM2 of SPRU678A section 2.5. Without a DSP core the DSP never enters idle mode, so DSP_IDLECT1 only stores its
 * value; the clocks follow the DSP_IDLECT2 enables.
 */
struct TiDspClkm {
    SysBusDevice parent_obj;
    MemoryRegion mmio;
    DebugChannel dbg;

    Clock *clkin;
    Clock *ck_gen2;
    Clock *dsp_gpio_ck;
    Clock *dspxor_ck;
    Clock *dsptim_ck;
    Clock *dspwd_ck;
    qemu_irq dspper_nrst;

    uint16_t dsp_ckctl;
    uint16_t dsp_idlect1;
    uint16_t dsp_idlect2;
    uint16_t dsp_rstct2;
    uint16_t dsp_sysst;
};

static void dsp_clkm_set_clock(TiDspClkm *p, Clock *clock, uint64_t hz) {
    if (clock_get_hz(clock) == hz)
        return;
    DEBUG_LOG(&p->dbg, "%s %"PRIu64" Hz\n", object_get_canonical_path_component(OBJECT(clock)), hz);
    clock_update_hz(clock, hz);
}

/* SPRU678A Figure 6 and Table 18 */
static void dsp_clkm_update_clocks(TiDspClkm *p) {
    uint64_t clkin_hz = clock_get_hz(p->clkin);
    uint64_t ck_gen2_hz = clock_get_hz(p->ck_gen2);
    uint16_t ckctl = p->dsp_ckctl;
    uint16_t enabled = p->dsp_idlect2;

    uint32_t gpiodiv = (ckctl & DSP_CLKM_DSP_CKCTL_GPIODIV) >> DSP_CLKM_DSP_CKCTL_GPIODIV_SHIFT;
    uint64_t gpio_hz = (ckctl & DSP_CLKM_DSP_CKCTL_GPIOXO) ? ck_gen2_hz >> gpiodiv : clkin_hz;
    dsp_clkm_set_clock(p, p->dsp_gpio_ck, (enabled & DSP_CLKM_DSP_IDLECT2_EN_GPIOCK) ? gpio_hz : 0);

    dsp_clkm_set_clock(p, p->dspxor_ck, (enabled & DSP_CLKM_DSP_IDLECT2_EN_XORPCK) ? clkin_hz : 0);

    uint64_t tim_hz = (ckctl & DSP_CLKM_DSP_CKCTL_TIMXO) ? ck_gen2_hz / DSP_CLKM_DSPTIM_CK_GEN2_DIVIDER : clkin_hz;
    dsp_clkm_set_clock(p, p->dsptim_ck, (enabled & DSP_CLKM_DSP_IDLECT2_EN_TIMCK) ? tim_hz : 0);

    uint64_t wd_hz = clkin_hz / DSP_CLKM_DSPWD_DIVIDER;
    dsp_clkm_set_clock(p, p->dspwd_ck, (enabled & DSP_CLKM_DSP_IDLECT2_EN_WDTCK) ? wd_hz : 0);
}

/* SPRU678A Table 22: PER_EN releases DSPPER_nRST of the DSP peripherals. */
static void dsp_clkm_write_rstct2(TiDspClkm *p, uint16_t value) {
    p->dsp_rstct2 = value;
    qemu_set_irq(p->dspper_nrst, value & DSP_CLKM_DSP_RSTCT2_PER_EN);
}

static uint64_t dsp_clkm_io_read(void *opaque, hwaddr addr, unsigned _size) {
    TiDspClkm *p = opaque;

    switch (addr) {
        case DSP_CLKM_DSP_CKCTL:
            return p->dsp_ckctl;
        case DSP_CLKM_DSP_IDLECT1:
            return p->dsp_idlect1;
        case DSP_CLKM_DSP_IDLECT2:
            return p->dsp_idlect2;
        case DSP_CLKM_DSP_RSTCT2:
            return p->dsp_rstct2;
        case DSP_CLKM_DSP_SYSST:
            return p->dsp_sysst;
        default:
            return 0;
    }
}

static void dsp_clkm_io_write(void *opaque, hwaddr addr, uint64_t value, unsigned _size) {
    TiDspClkm *p = opaque;

    switch (addr) {
        case DSP_CLKM_DSP_CKCTL:
            p->dsp_ckctl = value;
            dsp_clkm_update_clocks(p);
            break;
        case DSP_CLKM_DSP_IDLECT1:
            p->dsp_idlect1 = value;
            break;
        case DSP_CLKM_DSP_IDLECT2:
            p->dsp_idlect2 = value;
            dsp_clkm_update_clocks(p);
            break;
        case DSP_CLKM_DSP_RSTCT2:
            dsp_clkm_write_rstct2(p, value);
            break;
        case DSP_CLKM_DSP_SYSST:
            p->dsp_sysst = (value & ~DSP_CLKM_SYSST_RESET_FLAGS) |
                (p->dsp_sysst & value & DSP_CLKM_SYSST_RESET_FLAGS);
            break;
        default:
            break;
    }
}

static const MemoryRegionOps dsp_clkm_io_ops = {
    .read = dsp_clkm_io_read,
    .write = dsp_clkm_io_write,
    .endianness = DEVICE_NATIVE_ENDIAN,
    .valid = {
        .min_access_size = 1,
        .max_access_size = 4,
    },
};

static void dsp_clkm_input_update(void *opaque, ClockEvent _event) {
    dsp_clkm_update_clocks(opaque);
}

static void dsp_clkm_init(Object *obj) {
    TiDspClkm *p = TI_DSP_CLKM(obj);
    DeviceState *dev = DEVICE(obj);

    memory_region_init_io(&p->mmio, obj, &dsp_clkm_io_ops, p, TYPE_TI_DSP_CLKM, DSP_CLKM_IO_SIZE);
    sysbus_init_mmio(SYS_BUS_DEVICE(obj), &p->mmio);
    p->clkin = qdev_init_clock_in(dev, "CLKIN", dsp_clkm_input_update, p, ClockUpdate);
    p->ck_gen2 = qdev_init_clock_in(dev, "CK_GEN2", dsp_clkm_input_update, p, ClockUpdate);
    p->dsp_gpio_ck = qdev_init_clock_out(dev, "DSP_GPIO_CK");
    p->dspxor_ck = qdev_init_clock_out(dev, "DSPXOR_CK");
    p->dsptim_ck = qdev_init_clock_out(dev, "DSPTIM_CK");
    p->dspwd_ck = qdev_init_clock_out(dev, "DSPWD_CK");
    qdev_init_gpio_out_named(dev, &p->dspper_nrst, "DSPPER_nRST", 1);
}

static void dsp_clkm_realize(DeviceState *dev, Error **_errp) {
    TiDspClkm *p = TI_DSP_CLKM(dev);

    debug_channel_init_device_regs(&p->dbg, dev, &ti_dsp_clkm_debug_regs);
    debug_channel_attach_mr(&p->dbg, &p->mmio, 0);
}

/* SPRU678A Table 17: every register resets to 0. */
static void dsp_clkm_reset_hold(Object *obj, ResetType _type) {
    TiDspClkm *p = TI_DSP_CLKM(obj);

    p->dsp_ckctl = 0;
    p->dsp_idlect1 = 0;
    p->dsp_idlect2 = 0;
    p->dsp_sysst = 0;
    dsp_clkm_write_rstct2(p, 0);
    dsp_clkm_update_clocks(p);
}

static void dsp_clkm_class_init(ObjectClass *klass, const void *_data) {
    DeviceClass *dc = DEVICE_CLASS(klass);

    dc->realize = dsp_clkm_realize;
    RESETTABLE_CLASS(klass)->phases.hold = dsp_clkm_reset_hold;
}

static const TypeInfo dsp_clkm_types[] = {
    {
        .name = TYPE_TI_DSP_CLKM,
        .parent = TYPE_SYS_BUS_DEVICE,
        .instance_size = sizeof(TiDspClkm),
        .instance_init = dsp_clkm_init,
        .class_init = dsp_clkm_class_init,
    },
};

DEFINE_TYPES(dsp_clkm_types)
