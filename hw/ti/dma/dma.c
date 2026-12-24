/* SPDX-License-Identifier: GPL-2.0-or-later */
#include "qemu/osdep.h"
#include "hw/core/irq.h"
#include "hw/core/qdev-properties.h"
#include "hw/core/sysbus.h"
#include "hw/ti/dma.h"
#include "hw/ti/tipb.h"
#include "qapi/error.h"
#include "qemu/bswap.h"
#include "system/address-spaces.h"
#include "system/debug-channel.h"

#include "regs.h"

#define DMA_IRQS 7
#define DMA_IRQ_LCD 6
#define DMA_LCD_FRAMES 2

/* SPRU674 Table 25: FRAME_MODE, FRAME_IT_IE, BUS_ERROR_IT_IE and LCD_SOURCE are read/write. */
#define DMA_LCD_CTRL_RW_BITS (DMA_LCD_CTRL_FRAME_MODE | DMA_LCD_CTRL_FRAME_IT_IE | DMA_LCD_CTRL_BUS_ERROR_IT_IE | \
    DMA_LCD_CTRL_LCD_SOURCE)

typedef struct DmaLcdFrame DmaLcdFrame;

struct DmaLcdFrame {
    uint32_t top;
    uint32_t bottom;
};

struct TiDma {
    SysBusDevice parent_obj;
    MemoryRegion mmio;
    DebugChannel dbg;
    TiTipbPort tipb;
    MemoryRegion *downstream;
    AddressSpace downstream_as;
    qemu_irq irqs[DMA_IRQS];

    uint16_t lcd_ctrl;
    DmaLcdFrame lcd_frames[DMA_LCD_FRAMES];
    uint32_t lcd_addr;
    int lcd_frame;
};

static void dma_lcd_update_irq(TiDma *p) {
    uint16_t ctrl = p->lcd_ctrl;
    bool is_frame_end = (ctrl & DMA_LCD_CTRL_FRAME_IT_IE) &&
        (ctrl & (DMA_LCD_CTRL_FRAME_1_IT_COND | DMA_LCD_CTRL_FRAME_2_IT_COND));
    bool is_bus_error = (ctrl & DMA_LCD_CTRL_BUS_ERROR_IT_IE) && (ctrl & DMA_LCD_CTRL_BUS_ERROR_IT_COND);

    qemu_set_irq(p->irqs[DMA_IRQ_LCD], is_frame_end || is_bus_error);
}

void ti_dma_lcd_start(TiDma *p) {
    p->lcd_frame = 0;
    p->lcd_addr = p->lcd_frames[0].top;
}

/* SPRU674 section 4.2.1: after the bottom address of a frame buffer, inclusive, the channel goes on at a top. */
static void dma_lcd_finish_frame(TiDma *p) {
    bool is_dual = p->lcd_ctrl & DMA_LCD_CTRL_FRAME_MODE;

    p->lcd_ctrl |= p->lcd_frame ? DMA_LCD_CTRL_FRAME_2_IT_COND : DMA_LCD_CTRL_FRAME_1_IT_COND;
    if (is_dual)
        p->lcd_frame ^= 1;
    p->lcd_addr = p->lcd_frames[p->lcd_frame].top;
    dma_lcd_update_irq(p);
}

void ti_dma_lcd_read(TiDma *p, uint16_t *data, size_t count) {
    while (count) {
        uint32_t bottom = p->lcd_frames[p->lcd_frame].bottom;
        size_t words = count;
        if (bottom >= p->lcd_addr)
            words = MIN(count, (bottom - p->lcd_addr) / 2 + 1);

        address_space_read(&p->downstream_as, p->lcd_addr, MEMTXATTRS_UNSPECIFIED, data, words * 2);
        for (size_t i = 0; i < words; i++)
            le16_to_cpus(&data[i]);
        data += words;
        count -= words;

        if (p->lcd_addr + (words - 1) * 2 == bottom) {
            dma_lcd_finish_frame(p);
        } else {
            p->lcd_addr += words * 2;
        }
    }
}

static uint64_t dma_io_read(void *opaque, hwaddr addr, unsigned _size) {
    TiDma *p = opaque;

    switch (addr) {
        case DMA_LCD_CTRL: {
            /* SPRU674 section 6 (DMA_LCD_CTRL): reading the register clears the condition bits. */
            uint16_t value = p->lcd_ctrl;
            p->lcd_ctrl &= DMA_LCD_CTRL_RW_BITS;
            dma_lcd_update_irq(p);
            return value;
        }
        case DMA_LCD_TOP_F1_L:
            return extract32(p->lcd_frames[0].top, 0, 16);
        case DMA_LCD_TOP_F1_U:
            return extract32(p->lcd_frames[0].top, 16, 16);
        case DMA_LCD_BOT_F1_L:
            return extract32(p->lcd_frames[0].bottom, 0, 16);
        case DMA_LCD_BOT_F1_U:
            return extract32(p->lcd_frames[0].bottom, 16, 16);
        case DMA_LCD_TOP_F2_L:
            return extract32(p->lcd_frames[1].top, 0, 16);
        case DMA_LCD_TOP_F2_U:
            return extract32(p->lcd_frames[1].top, 16, 16);
        case DMA_LCD_BOT_F2_L:
            return extract32(p->lcd_frames[1].bottom, 0, 16);
        case DMA_LCD_BOT_F2_U:
            return extract32(p->lcd_frames[1].bottom, 16, 16);
        default:
            return 0;
    }
}

/* SPRU674 Tables 26-33: bit 0 of the lower address words is fixed at 0. */
static void dma_io_write(void *opaque, hwaddr addr, uint64_t value, unsigned _size) {
    TiDma *p = opaque;

    switch (addr) {
        case DMA_LCD_CTRL:
            p->lcd_ctrl = (p->lcd_ctrl & ~DMA_LCD_CTRL_RW_BITS) | (value & DMA_LCD_CTRL_RW_BITS);
            dma_lcd_update_irq(p);
            break;
        case DMA_LCD_TOP_F1_L:
            p->lcd_frames[0].top = deposit32(p->lcd_frames[0].top, 0, 16, value & ~1);
            break;
        case DMA_LCD_TOP_F1_U:
            p->lcd_frames[0].top = deposit32(p->lcd_frames[0].top, 16, 16, value);
            break;
        case DMA_LCD_BOT_F1_L:
            p->lcd_frames[0].bottom = deposit32(p->lcd_frames[0].bottom, 0, 16, value & ~1);
            break;
        case DMA_LCD_BOT_F1_U:
            p->lcd_frames[0].bottom = deposit32(p->lcd_frames[0].bottom, 16, 16, value);
            break;
        case DMA_LCD_TOP_F2_L:
            p->lcd_frames[1].top = deposit32(p->lcd_frames[1].top, 0, 16, value & ~1);
            break;
        case DMA_LCD_TOP_F2_U:
            p->lcd_frames[1].top = deposit32(p->lcd_frames[1].top, 16, 16, value);
            break;
        case DMA_LCD_BOT_F2_L:
            p->lcd_frames[1].bottom = deposit32(p->lcd_frames[1].bottom, 0, 16, value & ~1);
            break;
        case DMA_LCD_BOT_F2_U:
            p->lcd_frames[1].bottom = deposit32(p->lcd_frames[1].bottom, 16, 16, value);
            break;
        default:
            break;
    }
}

static const MemoryRegionOps dma_io_ops = {
    .read = dma_io_read,
    .write = dma_io_write,
    .endianness = DEVICE_NATIVE_ENDIAN,
    .valid = {
        .min_access_size = 2,
        .max_access_size = 2,
    },
};

static void dma_init(Object *obj) {
    TiDma *p = TI_DMA(obj);

    memory_region_init_io(&p->mmio, obj, &dma_io_ops, p, TYPE_TI_DMA, DMA_IO_SIZE);
    ti_tipb_port_init(&p->tipb, &p->mmio, &p->dbg);
    ti_tipb_port_add_clock(&p->tipb, DEVICE(obj), "TIPB_CK");
    sysbus_init_mmio(SYS_BUS_DEVICE(obj), &p->mmio);
    for (int i = 0; i < DMA_IRQS; i++)
        sysbus_init_irq(SYS_BUS_DEVICE(obj), &p->irqs[i]);
}

static void dma_realize(DeviceState *dev, Error **errp) {
    TiDma *p = TI_DMA(dev);

    if (!p->downstream) {
        error_setg(errp, "ti-dma needs its downstream memory");
        return;
    }
    address_space_init(&p->downstream_as, p->downstream, "ti-dma");
    debug_channel_init_device_regs(&p->dbg, dev, &ti_dma_debug_regs);
    debug_channel_attach_mr(&p->dbg, &p->mmio, 0);
    ti_tipb_port_realize(&p->tipb);
}

/* SPRU674 Tables 25-33: DMA_LCD_CTRL resets to 0; the address registers are undefined. */
static void dma_reset_hold(Object *obj, ResetType _type) {
    TiDma *p = TI_DMA(obj);

    p->lcd_ctrl = 0;
    memset(p->lcd_frames, 0, sizeof(p->lcd_frames));
    p->lcd_addr = 0;
    p->lcd_frame = 0;
    dma_lcd_update_irq(p);
}

static const Property dma_props[] = {
    DEFINE_PROP_LINK("downstream", TiDma, downstream, TYPE_MEMORY_REGION, MemoryRegion *),
};

static void dma_class_init(ObjectClass *klass, const void *_data) {
    DeviceClass *dc = DEVICE_CLASS(klass);

    dc->realize = dma_realize;
    device_class_set_props(dc, dma_props);
    RESETTABLE_CLASS(klass)->phases.hold = dma_reset_hold;
}

static const TypeInfo dma_types[] = {
    {
        .name = TYPE_TI_DMA,
        .parent = TYPE_SYS_BUS_DEVICE,
        .instance_size = sizeof(TiDma),
        .instance_init = dma_init,
        .class_init = dma_class_init,
    },
};

DEFINE_TYPES(dma_types)
