/* SPDX-License-Identifier: GPL-2.0-or-later */
#include "qemu/osdep.h"
#include "exec/cpu-interrupt.h"
#include "hw/core/cpu.h"
#include "hw/core/qdev-clock.h"
#include "hw/core/qdev-properties.h"
#include "hw/core/sysbus.h"
#include "system/debug-channel.h"

#include "regs.h"

#define TYPE_QCOM_CLK "qcom-clk"
OBJECT_DECLARE_SIMPLE_TYPE(QcomClk, QCOM_CLK)

#define CLK_HKADC_DIVIDER 4
#define CLK_CHIPX8_DIVIDER 4

/* The M/N setting that divides the clock of the application DSP by 3. */
#define ADSP_CLK_MN_THIRD 0x3FFE4005
#define ADSP_CLK_DIV_THIRD 0x80030000

struct QcomClk {
    SysBusDevice parent_obj;
    MemoryRegion mmio;
    DebugChannel dbg;
    CPUState *cpu;

    Clock *tcxo;
    Clock *mclk;
    Clock *hclk;
    Clock *uart_clk;
    Clock *sbi_clk;
    Clock *hkadc_clk;
    Clock *gsm_clk;
    Clock *chipx8;
    Clock *mdsp_clk;
    Clock *adsp_clk;

    uint32_t pll0_mode;
    uint32_t pll0_lmn;
    uint32_t pll1_mode;
    uint32_t pll1_lmn;
    uint32_t analog_clk_0;
    uint32_t analog_clk_1;
    uint32_t arm_clk_mn;
    uint32_t arm_clk_div;
    uint32_t applied_arm_clk_mn;
    uint32_t applied_arm_clk_div;
    bool is_arm_clk_off_armed;
    uint32_t hclk_div;
    uint32_t mdsp_clk_mn;
    uint32_t mdsp_clk_div;
    uint32_t applied_mdsp_clk_mn;
    uint32_t applied_mdsp_clk_div;
    uint32_t adsp_clk_mn;
    uint32_t adsp_clk_div;
    uint32_t applied_adsp_clk_mn;
    uint32_t applied_adsp_clk_div;
    uint32_t msm_clk_ena0;
    uint32_t clk_en2;
    uint32_t unk108;
    uint32_t gsm_clk_0;
    uint32_t gsm_clk_1;
    uint32_t pcm_clk_ctl;
    uint32_t uart_clk_sel;
    uint32_t hkadc_clk_ctl;
};

/* PLL0 and PLL1 have the same register layout. */
static uint64_t clk_get_pll_hz(QcomClk *p, uint32_t mode, uint32_t lmn) {
    uint64_t tcxo_hz = clock_get_hz(p->tcxo);

    if (!(mode & CLK_PLL0_MODE_PLL_OUTCTRL))
        return 0;
    if (!(mode & CLK_PLL0_MODE_PLL_BYPASSNL))
        return tcxo_hz;
    if (!(mode & CLK_PLL0_MODE_PLL_RESET_N))
        return 0;

    uint32_t l = (lmn & CLK_PLL0_LMN_L) >> CLK_PLL0_LMN_L_SHIFT;
    uint32_t m = (lmn & CLK_PLL0_LMN_M) >> CLK_PLL0_LMN_M_SHIFT;
    uint32_t n = (lmn & CLK_PLL0_LMN_N) >> CLK_PLL0_LMN_N_SHIFT;
    if (!l || !n)
        return 0;

    uint32_t pre_divider = ((mode & CLK_PLL0_MODE_PLL_PRE_DIV) >> CLK_PLL0_MODE_PLL_PRE_DIV_SHIFT) + 1;
    return muldiv64(tcxo_hz, (l - 1) * n + m, n * pre_divider);
}

static uint64_t clk_get_core_source_hz(QcomClk *p, uint32_t div) {
    switch (div & CLK_ARM_CLK_DIV_SOURCE_A) {
        case CLK_ARM_CLK_DIV_SOURCE_A_TCXO:
            return clock_get_hz(p->tcxo);
        case CLK_ARM_CLK_DIV_SOURCE_A_PLL0:
            return clk_get_pll_hz(p, p->pll0_mode, p->pll0_lmn);
        case CLK_ARM_CLK_DIV_SOURCE_A_PLL1:
            return clk_get_pll_hz(p, p->pll1_mode, p->pll1_lmn);
        default:
            return 0;
    }
}

/* The clock settings of the ARM and of the modem DSP have the same register layout. */
static uint64_t clk_get_core_hz(QcomClk *p, uint32_t mn, uint32_t div) {
    uint32_t divider = ((div & CLK_ARM_CLK_DIV_DIVIDER_A) >> CLK_ARM_CLK_DIV_DIVIDER_A_SHIFT) + 1;
    uint64_t hz = clk_get_core_source_hz(p, div) / divider;

    if (!(div & CLK_ARM_CLK_DIV_MN_EN))
        return hz;

    uint32_t m = (mn & CLK_ARM_CLK_MN_M) >> CLK_ARM_CLK_MN_M_SHIFT;
    uint32_t n_minus_m = (~div & CLK_ARM_CLK_DIV_N_M_INV) >> CLK_ARM_CLK_DIV_N_M_INV_SHIFT;
    if (!m)
        return 0;
    return muldiv64(hz, m, m + n_minus_m);
}

static uint64_t clk_get_uart_clk_hz(QcomClk *p) {
    if (!(p->msm_clk_ena0 & CLK_MSM_CLK_ENA0_UART_SBI))
        return 0;
    if ((p->uart_clk_sel & CLK_UART_CLK_SEL_SOURCE) != CLK_UART_CLK_SEL_SOURCE_TCXO)
        return 0;
    return clock_get_hz(p->tcxo) >> ((p->uart_clk_sel & CLK_UART_CLK_SEL_DIVIDER) >> CLK_UART_CLK_SEL_DIVIDER_SHIFT);
}

static uint64_t clk_get_sbi_clk_hz(QcomClk *p) {
    return (p->msm_clk_ena0 & CLK_MSM_CLK_ENA0_UART_SBI) ? clock_get_hz(p->tcxo) : 0;
}

static uint64_t clk_get_hkadc_clk_hz(QcomClk *p) {
    if (!(p->hkadc_clk_ctl & CLK_HKADC_CLK_CTL_EN))
        return 0;
    if ((p->hkadc_clk_ctl & CLK_HKADC_CLK_CTL_HKADC_CLK_SRC_SEL) != CLK_HKADC_CLK_CTL_HKADC_CLK_SRC_SEL_TCXO)
        return 0;
    return clock_get_hz(p->tcxo) / CLK_HKADC_DIVIDER;
}

static uint64_t clk_get_gsm_clk_hz(QcomClk *p) {
    if (!(p->msm_clk_ena0 & CLK_MSM_CLK_ENA0_GSM_MN) || (p->gsm_clk_0 & CLK_GSM_CLK_0_RESET))
        return 0;

    uint32_t m = (p->gsm_clk_1 & CLK_GSM_CLK_1_M) >> CLK_GSM_CLK_1_M_SHIFT;
    uint32_t n_minus_m = (~p->gsm_clk_1 & CLK_GSM_CLK_1_N_M_INV) >> CLK_GSM_CLK_1_N_M_INV_SHIFT;
    if (!m)
        return 0;
    return muldiv64(clk_get_pll_hz(p, p->pll0_mode, p->pll0_lmn), m, m + n_minus_m);
}

/* The chip rate is 3.84 MHz, PLL0 runs at 122.88 MHz. */
static uint64_t clk_get_chipx8_hz(QcomClk *p) {
    if (!(p->msm_clk_ena0 & CLK_MSM_CLK_ENA0_MODEM))
        return 0;
    return clk_get_pll_hz(p, p->pll0_mode, p->pll0_lmn) / CLK_CHIPX8_DIVIDER;
}

static uint64_t clk_get_mdsp_clk_hz(QcomClk *p) {
    if (!(p->msm_clk_ena0 & CLK_MSM_CLK_ENA0_MDSP))
        return 0;
    return clk_get_core_hz(p, p->applied_mdsp_clk_mn, p->applied_mdsp_clk_div);
}

static uint64_t clk_get_adsp_clk_hz(QcomClk *p) {
    uint32_t div = p->applied_adsp_clk_div;
    uint32_t divider_log2 = (div & CLK_ADSP_CLK_DIV_DIVIDER_A) >> CLK_ADSP_CLK_DIV_DIVIDER_A_SHIFT;
    uint64_t hz = clk_get_core_source_hz(p, div) >> divider_log2;

    if (!(p->msm_clk_ena0 & CLK_MSM_CLK_ENA0_ADSP))
        return 0;
    if (!(div & CLK_ADSP_CLK_DIV_MN_EN))
        return hz;
    if (p->applied_adsp_clk_mn != ADSP_CLK_MN_THIRD || (div & CLK_ADSP_CLK_DIV_UNK16) != ADSP_CLK_DIV_THIRD) {
        DEBUG_UNIMP(&p->dbg, "M/N counter of ADSP_CLK %08X %08X\n", p->applied_adsp_clk_mn, div);
        return 0;
    }
    return hz / 3;
}

static void clk_set_clock(QcomClk *p, Clock *clock, uint64_t hz) {
    if (clock_get_hz(clock) == hz)
        return;
    DEBUG_LOG(&p->dbg, "%s %"PRIu64" Hz\n", object_get_canonical_path_component(OBJECT(clock)), hz);
    clock_update_hz(clock, hz);
}

static void clk_update_clocks(QcomClk *p) {
    uint64_t mclk_hz = clk_get_core_hz(p, p->applied_arm_clk_mn, p->applied_arm_clk_div);
    uint32_t hclk_divider = ((p->hclk_div & CLK_HCLK_DIV_DIVIDER) >> CLK_HCLK_DIV_DIVIDER_SHIFT) + 1;

    clk_set_clock(p, p->mclk, mclk_hz);
    clk_set_clock(p, p->hclk, mclk_hz / hclk_divider);
    clk_set_clock(p, p->uart_clk, clk_get_uart_clk_hz(p));
    clk_set_clock(p, p->sbi_clk, clk_get_sbi_clk_hz(p));
    clk_set_clock(p, p->hkadc_clk, clk_get_hkadc_clk_hz(p));
    clk_set_clock(p, p->gsm_clk, clk_get_gsm_clk_hz(p));
    clk_set_clock(p, p->chipx8, clk_get_chipx8_hz(p));
    clk_set_clock(p, p->mdsp_clk, clk_get_mdsp_clk_hz(p));
    clk_set_clock(p, p->adsp_clk, clk_get_adsp_clk_hz(p));
}

static void clk_apply_arm_clk(QcomClk *p) {
    p->applied_arm_clk_mn = p->arm_clk_mn;
    p->applied_arm_clk_div = p->arm_clk_div;
    clk_update_clocks(p);
}

static void clk_apply_mdsp_clk(QcomClk *p) {
    p->applied_mdsp_clk_mn = p->mdsp_clk_mn;
    p->applied_mdsp_clk_div = p->mdsp_clk_div;
    clk_update_clocks(p);
}

static void clk_apply_adsp_clk(QcomClk *p) {
    p->applied_adsp_clk_mn = p->adsp_clk_mn;
    p->applied_adsp_clk_div = p->adsp_clk_div;
    clk_update_clocks(p);
}

static void clk_write_arm_clk_off(QcomClk *p, uint32_t value) {
    bool is_armed = value & CLK_ARM_CLK_OFF_ARM;

    if (p->is_arm_clk_off_armed && !is_armed) {
        DEBUG_LOG(&p->dbg, "MCLK off until an interrupt\n");
        cpu_interrupt(p->cpu, CPU_INTERRUPT_HALT);
    }
    p->is_arm_clk_off_armed = is_armed;
}

static uint64_t clk_io_read(void *opaque, hwaddr addr, unsigned _size) {
    QcomClk *p = opaque;

    switch (addr) {
        case CLK_PLL0_MODE:
            return p->pll0_mode;
        case CLK_PLL0_LMN:
            return p->pll0_lmn;
        case CLK_PLL1_MODE:
            return p->pll1_mode;
        case CLK_PLL1_LMN:
            return p->pll1_lmn;
        case CLK_ANALOG_CLK_0:
            return p->analog_clk_0;
        case CLK_ANALOG_CLK_1:
            return p->analog_clk_1;
        case CLK_ARM_CLK_MN:
            return p->arm_clk_mn;
        case CLK_ARM_CLK_DIV:
            return p->arm_clk_div;
        case CLK_HCLK_DIV:
            return p->hclk_div;
        case CLK_MDSP_CLK_MN:
            return p->mdsp_clk_mn;
        case CLK_MDSP_CLK_DIV:
            return p->mdsp_clk_div;
        case CLK_ADSP_CLK_MN:
            return p->adsp_clk_mn;
        case CLK_ADSP_CLK_DIV:
            return p->adsp_clk_div;
        case CLK_MSM_CLK_ENA0:
            return p->msm_clk_ena0;
        case CLK_CLK_EN2:
            return p->clk_en2;
        case CLK_UNK108:
            return p->unk108;
        case CLK_GPS_CLK_STATUS:
            return (p->msm_clk_ena0 & CLK_MSM_CLK_ENA0_GPS_0) ? 0 : CLK_GPS_CLK_STATUS_STOPPED;
        case CLK_GSM_CLK_0:
            return p->gsm_clk_0;
        case CLK_GSM_CLK_1:
            return p->gsm_clk_1;
        case CLK_PCM_CLK_CTL:
            return p->pcm_clk_ctl;
        case CLK_UART_CLK_SEL:
            return p->uart_clk_sel;
        case CLK_HKADC_CLK_CTL:
            return p->hkadc_clk_ctl;
        default:
            return 0;
    }
}

static void clk_io_write(void *opaque, hwaddr addr, uint64_t value, unsigned _size) {
    QcomClk *p = opaque;

    switch (addr) {
        case CLK_PLL0_MODE:
            p->pll0_mode = value;
            clk_update_clocks(p);
            break;
        case CLK_PLL0_LMN:
            p->pll0_lmn = value;
            clk_update_clocks(p);
            break;
        case CLK_PLL1_MODE:
            p->pll1_mode = value;
            clk_update_clocks(p);
            break;
        case CLK_PLL1_LMN:
            p->pll1_lmn = value;
            clk_update_clocks(p);
            break;
        case CLK_ANALOG_CLK_0:
            p->analog_clk_0 = value;
            break;
        case CLK_ANALOG_CLK_1:
            p->analog_clk_1 = value;
            break;
        case CLK_ARM_CLK_MN:
            p->arm_clk_mn = value;
            break;
        case CLK_ARM_CLK_DIV:
            p->arm_clk_div = value;
            break;
        case CLK_ARM_CLK_OFF:
            clk_write_arm_clk_off(p, value);
            break;
        case CLK_ARM_CLK_APPLY:
            if (value & CLK_ARM_CLK_APPLY_APPLY)
                clk_apply_arm_clk(p);
            break;
        case CLK_HCLK_DIV:
            p->hclk_div = value;
            clk_update_clocks(p);
            break;
        case CLK_MDSP_CLK_MN:
            p->mdsp_clk_mn = value;
            break;
        case CLK_MDSP_CLK_DIV:
            p->mdsp_clk_div = value;
            break;
        case CLK_MDSP_CLK_APPLY:
            if (value & CLK_MDSP_CLK_APPLY_APPLY)
                clk_apply_mdsp_clk(p);
            break;
        case CLK_ADSP_CLK_MN:
            p->adsp_clk_mn = value;
            break;
        case CLK_ADSP_CLK_DIV:
            p->adsp_clk_div = value;
            break;
        case CLK_ADSP_CLK_APPLY:
            if (value & CLK_ADSP_CLK_APPLY_APPLY)
                clk_apply_adsp_clk(p);
            break;
        case CLK_MSM_CLK_ENA0:
            p->msm_clk_ena0 = value;
            clk_update_clocks(p);
            break;
        case CLK_CLK_EN2:
            p->clk_en2 = value;
            break;
        case CLK_UNK108:
            p->unk108 = value;
            break;
        case CLK_GSM_CLK_0:
            p->gsm_clk_0 = value;
            clk_update_clocks(p);
            break;
        case CLK_GSM_CLK_1:
            p->gsm_clk_1 = value;
            clk_update_clocks(p);
            break;
        case CLK_PCM_CLK_CTL:
            p->pcm_clk_ctl = value;
            break;
        case CLK_UART_CLK_SEL:
            p->uart_clk_sel = value;
            clk_update_clocks(p);
            break;
        case CLK_HKADC_CLK_CTL:
            p->hkadc_clk_ctl = value;
            clk_update_clocks(p);
            break;
        default:
            break;
    }
}

static const MemoryRegionOps clk_io_ops = {
    .read = clk_io_read,
    .write = clk_io_write,
    .endianness = DEVICE_LITTLE_ENDIAN,
    .valid = {
        .min_access_size = 1,
        .max_access_size = 4,
    },
};

static void clk_tcxo_update(void *opaque, ClockEvent _event) {
    clk_update_clocks(opaque);
}

static void clk_init(Object *obj) {
    QcomClk *p = QCOM_CLK(obj);
    DeviceState *dev = DEVICE(obj);

    memory_region_init_io(&p->mmio, obj, &clk_io_ops, p, TYPE_QCOM_CLK, CLK_IO_SIZE);
    sysbus_init_mmio(SYS_BUS_DEVICE(obj), &p->mmio);
    p->tcxo = qdev_init_clock_in(dev, "TCXO", clk_tcxo_update, p, ClockUpdate);
    p->mclk = qdev_init_clock_out(dev, "MCLK");
    p->hclk = qdev_init_clock_out(dev, "HCLK");
    p->uart_clk = qdev_init_clock_out(dev, "UART_CLK");
    p->sbi_clk = qdev_init_clock_out(dev, "SBI_CLK");
    p->hkadc_clk = qdev_init_clock_out(dev, "HKADC_CLK");
    p->gsm_clk = qdev_init_clock_out(dev, "GSM_CLK");
    p->chipx8 = qdev_init_clock_out(dev, "CHIPX8");
    p->mdsp_clk = qdev_init_clock_out(dev, "MDSP_CLK");
    p->adsp_clk = qdev_init_clock_out(dev, "ADSP_CLK");
}

static void clk_realize(DeviceState *dev, Error **_errp) {
    QcomClk *p = QCOM_CLK(dev);

    debug_channel_init_device_regs(&p->dbg, dev, &qcom_clk_debug_regs);
    debug_channel_attach_mr(&p->dbg, &p->mmio, 0);
}

static void clk_reset(DeviceState *dev) {
    QcomClk *p = QCOM_CLK(dev);

    p->pll0_mode = 0;
    p->pll0_lmn = 0;
    p->pll1_mode = 0;
    p->pll1_lmn = 0;
    p->analog_clk_0 = 0;
    p->analog_clk_1 = 0;
    p->arm_clk_mn = 0;
    p->arm_clk_div = 0;
    p->is_arm_clk_off_armed = false;
    p->hclk_div = 0;
    p->mdsp_clk_mn = 0;
    p->mdsp_clk_div = 0;
    p->applied_mdsp_clk_mn = 0;
    p->applied_mdsp_clk_div = 0;
    p->adsp_clk_mn = 0;
    p->adsp_clk_div = 0;
    p->applied_adsp_clk_mn = 0;
    p->applied_adsp_clk_div = 0;
    p->msm_clk_ena0 = 0;
    p->clk_en2 = 0;
    p->unk108 = 0;
    p->gsm_clk_0 = 0;
    p->gsm_clk_1 = 0;
    p->pcm_clk_ctl = 0;
    p->uart_clk_sel = 0;
    p->hkadc_clk_ctl = 0;
    clk_apply_arm_clk(p);
}

static const Property clk_properties[] = {
    DEFINE_PROP_LINK("cpu", QcomClk, cpu, TYPE_CPU, CPUState *),
};

static void clk_class_init(ObjectClass *klass, const void *_data) {
    DeviceClass *dc = DEVICE_CLASS(klass);

    device_class_set_props(dc, clk_properties);
    dc->realize = clk_realize;
    device_class_set_legacy_reset(dc, clk_reset);
}

static const TypeInfo clk_types[] = {
    {
        .name = TYPE_QCOM_CLK,
        .parent = TYPE_SYS_BUS_DEVICE,
        .instance_size = sizeof(QcomClk),
        .instance_init = clk_init,
        .class_init = clk_class_init,
    },
};

DEFINE_TYPES(clk_types)
