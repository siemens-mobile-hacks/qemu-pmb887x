/* SPDX-License-Identifier: GPL-2.0-or-later */
#include "qemu/osdep.h"
#include "qemu/units.h"
#include "hw/core/irq.h"
#include "hw/core/memory-bus.h"
#include "hw/core/qdev-properties.h"
#include "hw/core/sysbus.h"
#include "system/debug-channel.h"

#include "regs.h"

#define TYPE_PL172_MPMC "pl172-mpmc"
OBJECT_DECLARE_SIMPLE_TYPE(Pl172Mpmc, PL172_MPMC)

#define MPMC_STATIC_SELECTS     4
#define MPMC_DYNAMIC_SELECTS    4
#define MPMC_SELECTS            (MPMC_STATIC_SELECTS + MPMC_DYNAMIC_SELECTS)
#define MPMC_SELECT_STEP        0x20
#define MPMC_WINDOW_SIZE        (256 * MiB)
#define MPMC_MAX_PIECES         128
#define MPMC_CONTROL_LINES      4
#define MPMC_ADDRESS_LINES      28
#define MPMC_DATA_LINES         32
#define MPMC_PCELL_ID           0xB105F00D
#define MPMC_PORTS              4
#define MPMC_BUFFERS            4

/* DDI 0215E section 2.10.1: the reset memory map shows chip select 1 in the windows of chip selects 0 and 4. */
#define MPMC_MIRRORED_SELECT    1
#define MPMC_MIRRORS_MASK       (BIT(0) | BIT(4))

typedef struct MpmcSelect MpmcSelect;
typedef struct MpmcAddressMapping MpmcAddressMapping;

struct MpmcSelect {
    Pl172Mpmc *mpmc;
    MemoryBusWindow device;
    MemoryRegion window;
    MemoryRegion memory;
    MemoryRegion error;
    MemoryRegion command;
    MemoryRegion unmapped;
    MemoryRegion *pieces;
    int pieces_count;
};

struct MpmcAddressMapping {
    MemoryBusSdram sdram;
    int data_lines_count;
    int column_shift;
    int row_shift;
    int bank_shift;
};

struct Pl172Mpmc {
    SysBusDevice parent_obj;
    MemoryRegion mmio;
    DebugChannel dbg;
    MemoryBus *bus;
    MpmcSelect selects[MPMC_SELECTS];
    uint32_t peripheral_id;

    qemu_irq srefack_line;
    qemu_irq write_enable_line;
    qemu_irq output_enable_line;
    qemu_irq row_strobe_line;
    qemu_irq column_strobe_line;
    qemu_irq clock_lines[MPMC_CONTROL_LINES];
    qemu_irq clock_enable_lines[MPMC_CONTROL_LINES];
    qemu_irq data_mask_lines[MPMC_CONTROL_LINES];
    qemu_irq byte_select_lines[MPMC_CONTROL_LINES];
    qemu_irq select_lines[MPMC_SELECTS];
    qemu_irq address_lines[MPMC_ADDRESS_LINES];
    qemu_irq data_lines[MPMC_DATA_LINES];

    bool srefreq_level;
    uint32_t control;
    uint32_t config;
    uint32_t dynamic_control;
    uint32_t dynamic_refresh;
    uint32_t dynamic_read_config;
    uint32_t dynamic_rp;
    uint32_t dynamic_ras;
    uint32_t dynamic_srex;
    uint32_t dynamic_apr;
    uint32_t dynamic_dal;
    uint32_t dynamic_wr;
    uint32_t dynamic_rc;
    uint32_t dynamic_rfc;
    uint32_t dynamic_xsr;
    uint32_t dynamic_rrd;
    uint32_t dynamic_mrd;
    uint32_t static_extended_wait;
    uint32_t dynamic_config[MPMC_DYNAMIC_SELECTS];
    uint32_t dynamic_ras_cas[MPMC_DYNAMIC_SELECTS];
    uint32_t static_config[MPMC_STATIC_SELECTS];
    uint32_t static_wait_wen[MPMC_STATIC_SELECTS];
    uint32_t static_wait_oen[MPMC_STATIC_SELECTS];
    uint32_t static_wait_rd[MPMC_STATIC_SELECTS];
    uint32_t static_wait_page[MPMC_STATIC_SELECTS];
    uint32_t static_wait_wr[MPMC_STATIC_SELECTS];
    uint32_t static_wait_turn[MPMC_STATIC_SELECTS];
    uint32_t itcr;
    uint32_t itip;
    uint32_t itop;
};

static bool mpmc_is_dynamic(int select) {
    return select >= MPMC_STATIC_SELECTS;
}

static uint32_t mpmc_get_select_config(Pl172Mpmc *p, int select) {
    return mpmc_is_dynamic(select) ? p->dynamic_config[select - MPMC_STATIC_SELECTS] : p->static_config[select];
}

static int mpmc_get_source_select(Pl172Mpmc *p, int select) {
    bool is_mirrored = p->control & MPMC_CONTROL_ADDRESS_MIRROR;

    return is_mirrored && (MPMC_MIRRORS_MASK & BIT(select)) ? MPMC_MIRRORED_SELECT : select;
}

static bool mpmc_is_self_refresh(Pl172Mpmc *p) {
    bool srefreq = p->itcr & MPMC_ITCR_T ? p->itip & MPMC_ITIP_SREFREQ : p->srefreq_level;

    return srefreq || (p->dynamic_control & MPMC_DYNAMIC_CONTROL_SR);
}

/* DDI 0215E table 3-22 */
static bool mpmc_decode_address_mapping(uint32_t config, MpmcAddressMapping *mapping) {
    static const struct {
        uint8_t bank_bits;
        uint8_t row_bits[3];
        uint8_t column_bits[3];
    } devices[] = {
        { 1, { 11, 11, 0 }, { 9, 8, 0 } },
        { 2, { 12, 12, 11 }, { 9, 8, 8 } },
        { 2, { 12, 12, 12 }, { 10, 9, 8 } },
        { 2, { 13, 13, 13 }, { 10, 9, 8 } },
        { 2, { 13, 13, 0 }, { 11, 10, 0 } },
    };
    uint32_t am = (config & MPMC_DYNAMIC_CONFIG_AM) >> MPMC_DYNAMIC_CONFIG_AM_SHIFT;
    uint32_t width = extract32(am, 0, 2);
    uint32_t size = extract32(am, 2, 3);
    bool is_bank_first = extract32(am, 5, 1);
    bool is_32bit = config & MPMC_DYNAMIC_CONFIG_AM14;

    if (size >= ARRAY_SIZE(devices) || width >= ARRAY_SIZE(devices[0].row_bits) || !devices[size].row_bits[width])
        return false;
    if (width == 2 && !is_32bit)
        return false;

    mapping->data_lines_count = is_32bit ? 32 : 16;
    mapping->sdram = (MemoryBusSdram) {
        .bank_bits = devices[size].bank_bits,
        .row_bits = devices[size].row_bits[width],
        .column_bits = devices[size].column_bits[width],
    };
    mapping->column_shift = is_32bit ? 2 : 1;
    int upper_shift = mapping->column_shift + mapping->sdram.column_bits;
    mapping->row_shift = is_bank_first ? upper_shift : upper_shift + mapping->sdram.bank_bits;
    mapping->bank_shift = is_bank_first ? upper_shift + mapping->sdram.row_bits : upper_shift;
    return true;
}

/* The bits of the window address that reach the device. The SDRAM ignores row and column bits it does not have. */
static uint32_t mpmc_get_address_mask(Pl172Mpmc *p, int select) {
    const MemoryBusWindow *device = &p->selects[select].device;
    const MemoryBusSdram *sdram = device->sdram;
    MpmcAddressMapping mapping;

    if (!device->region)
        return 0;
    if (!mpmc_is_dynamic(select))
        return MIN(pow2floor(device->size), MPMC_WINDOW_SIZE) - 1;
    if (!sdram || !mpmc_decode_address_mapping(mpmc_get_select_config(p, select), &mapping))
        return 0;
    if (mapping.data_lines_count != device->data_lines_count)
        return 0;

    return MAKE_64BIT_MASK(0, mapping.column_shift) |
        MAKE_64BIT_MASK(mapping.column_shift, MIN(mapping.sdram.column_bits, sdram->column_bits)) |
        MAKE_64BIT_MASK(mapping.row_shift, MIN(mapping.sdram.row_bits, sdram->row_bits)) |
        MAKE_64BIT_MASK(mapping.bank_shift, MIN(mapping.sdram.bank_bits, sdram->bank_bits));
}

static hwaddr mpmc_get_device_offset(uint32_t address, uint32_t mask) {
    hwaddr offset = 0;
    int offset_bit = 0;

    for (int i = 0; i < MPMC_ADDRESS_LINES; i++) {
        if (mask & BIT(i))
            offset |= (hwaddr) extract32(address, i, 1) << offset_bit++;
    }
    return offset;
}

static void mpmc_unmap_device(MpmcSelect *s) {
    for (int i = 0; i < s->pieces_count; i++) {
        memory_region_del_subregion(&s->memory, &s->pieces[i]);
        object_unparent(OBJECT(&s->pieces[i]));
    }
    g_clear_pointer(&s->pieces, g_free);
    s->pieces_count = 0;
}

static void mpmc_map_device(Pl172Mpmc *p, int select) {
    MpmcSelect *s = &p->selects[select];
    int source = mpmc_get_source_select(p, select);
    const MemoryBusWindow *device = &p->selects[source].device;
    uint32_t mask = mpmc_get_address_mask(p, source);
    uint32_t protect = mpmc_is_dynamic(source) ? MPMC_DYNAMIC_CONFIG_PROTECT : MPMC_STATIC_CONFIG_PROTECT;
    bool is_protected = mpmc_get_select_config(p, source) & protect;

    uint64_t piece_size = 1ULL << ctz32(~mask);
    uint64_t count = mask ? MPMC_WINDOW_SIZE / piece_size : 0;

    if (count > MPMC_MAX_PIECES)
        DEBUG_UNIMP(&p->dbg, "CS%d: only the first %d repetitions are mapped\n", select, MPMC_MAX_PIECES);

    memory_region_transaction_begin();
    mpmc_unmap_device(s);
    s->pieces_count = MIN(count, MPMC_MAX_PIECES);
    s->pieces = g_new0(MemoryRegion, s->pieces_count);
    for (int i = 0; i < s->pieces_count; i++) {
        hwaddr address = i * piece_size;
        hwaddr offset = device->offset + mpmc_get_device_offset(address, mask);
        MemoryRegion *piece = &s->pieces[i];

        memory_region_init_alias(piece, OBJECT(p), "device[*]", device->region, offset, piece_size);
        memory_region_add_subregion(&s->memory, address, piece);
    }
    memory_region_set_discard_writes(&s->memory, is_protected);
    memory_region_transaction_commit();
}

static void mpmc_map_devices(Pl172Mpmc *p, uint32_t selects) {
    memory_region_transaction_begin();
    for (int i = 0; i < MPMC_SELECTS; i++) {
        if (selects & BIT(i))
            mpmc_map_device(p, i);
    }
    memory_region_transaction_commit();
}

static void mpmc_map_select(Pl172Mpmc *p, int select) {
    mpmc_map_devices(p, select == MPMC_MIRRORED_SELECT ? BIT(select) | MPMC_MIRRORS_MASK : BIT(select));
}

static void mpmc_set_window(DeviceState *dev, int select, const MemoryBusWindow *window) {
    Pl172Mpmc *p = PL172_MPMC(dev);

    p->selects[select].device = *window;
    mpmc_map_select(p, select);
}

static void mpmc_update_access(Pl172Mpmc *p) {
    uint32_t control = p->control;
    uint32_t command = p->dynamic_control & MPMC_DYNAMIC_CONTROL_INITIALIZATION;
    bool is_running = (control & MPMC_CONTROL_ENABLE) && !(control & MPMC_CONTROL_LOW_POWER);
    bool is_self_refresh = mpmc_is_self_refresh(p);

    memory_region_transaction_begin();
    for (int i = 0; i < MPMC_SELECTS; i++) {
        bool is_dynamic = mpmc_is_dynamic(mpmc_get_source_select(p, i));

        memory_region_set_enabled(&p->selects[i].error, !is_running || (is_dynamic && is_self_refresh));
        memory_region_set_enabled(&p->selects[i].command,
            is_dynamic && command != MPMC_DYNAMIC_CONTROL_INITIALIZATION_NORMAL);
    }
    memory_region_transaction_commit();
}

static uint32_t mpmc_get_status(Pl172Mpmc *p) {
    return mpmc_is_self_refresh(p) ? MPMC_STATUS_SREFACK | MPMC_STATUS_BUSY : 0;
}

static uint32_t mpmc_get_itip(Pl172Mpmc *p) {
    if (p->itcr & MPMC_ITCR_T)
        return p->itip;
    return p->srefreq_level ? MPMC_ITIP_SREFREQ : 0;
}

static uint32_t mpmc_get_itop(Pl172Mpmc *p) {
    uint32_t value = 0;

    if (p->itcr & MPMC_ITCR_T)
        return p->itop;
    if (mpmc_is_self_refresh(p))
        value |= MPMC_ITOP_SREFACK;
    if (p->dynamic_control & MPMC_DYNAMIC_CONTROL_RPVHHOUT)
        value |= MPMC_ITOP_RPVHHOUT;
    return value;
}

static void mpmc_update_power_state(Pl172Mpmc *p) {
    bool is_clock_enabled = (p->dynamic_control & MPMC_DYNAMIC_CONTROL_CE) && !mpmc_is_self_refresh(p);

    mpmc_update_access(p);
    for (int i = 0; i < MPMC_CONTROL_LINES; i++)
        qemu_set_irq(p->clock_enable_lines[i], is_clock_enabled);
    qemu_set_irq(p->srefack_line, (mpmc_get_itop(p) & MPMC_ITOP_SREFACK) != 0);
}

static void mpmc_write_control(Pl172Mpmc *p, uint32_t value) {
    uint32_t changed = p->control ^ value;

    p->control = value;
    memory_region_transaction_begin();
    if (changed & MPMC_CONTROL_ADDRESS_MIRROR)
        mpmc_map_devices(p, MPMC_MIRRORS_MASK);
    mpmc_update_access(p);
    memory_region_transaction_commit();
}

static void mpmc_write_dynamic_config(Pl172Mpmc *p, int index, uint32_t value) {
    int select = MPMC_STATIC_SELECTS + index;
    uint32_t mapping = MPMC_DYNAMIC_CONFIG_AM | MPMC_DYNAMIC_CONFIG_AM14 | MPMC_DYNAMIC_CONFIG_PROTECT;
    uint32_t changed = p->dynamic_config[index] ^ value;

    p->dynamic_config[index] = value;
    if (!(changed & mapping))
        return;
    if (p->selects[select].device.region && !mpmc_get_address_mask(p, select))
        DEBUG_GUEST_ERROR(&p->dbg, "CS%d: the address mapping does not fit the device\n", select);
    mpmc_map_select(p, select);
}

static void mpmc_write_static_config(Pl172Mpmc *p, int index, uint32_t value) {
    uint32_t changed = p->static_config[index] ^ value;

    p->static_config[index] = value;
    if (changed & MPMC_STATIC_CONFIG_PROTECT)
        mpmc_map_select(p, index);
}

static uint64_t mpmc_io_read(void *opaque, hwaddr haddr, unsigned _size) {
    Pl172Mpmc *p = opaque;

    uint64_t value = 0;
    switch (haddr) {
        case MPMC_CONTROL:
            value = p->control;
            break;

        case MPMC_STATUS:
            value = mpmc_get_status(p);
            break;

        case MPMC_CONFIG:
            value = p->config;
            break;

        case MPMC_DYNAMIC_CONTROL:
            value = p->dynamic_control;
            break;

        case MPMC_DYNAMIC_REFRESH:
            value = p->dynamic_refresh;
            break;

        case MPMC_DYNAMIC_READ_CONFIG:
            value = p->dynamic_read_config;
            break;

        case MPMC_DYNAMIC_RP:
            value = p->dynamic_rp;
            break;

        case MPMC_DYNAMIC_RAS:
            value = p->dynamic_ras;
            break;

        case MPMC_DYNAMIC_SREX:
            value = p->dynamic_srex;
            break;

        case MPMC_DYNAMIC_APR:
            value = p->dynamic_apr;
            break;

        case MPMC_DYNAMIC_DAL:
            value = p->dynamic_dal;
            break;

        case MPMC_DYNAMIC_WR:
            value = p->dynamic_wr;
            break;

        case MPMC_DYNAMIC_RC:
            value = p->dynamic_rc;
            break;

        case MPMC_DYNAMIC_RFC:
            value = p->dynamic_rfc;
            break;

        case MPMC_DYNAMIC_XSR:
            value = p->dynamic_xsr;
            break;

        case MPMC_DYNAMIC_RRD:
            value = p->dynamic_rrd;
            break;

        case MPMC_DYNAMIC_MRD:
            value = p->dynamic_mrd;
            break;

        case MPMC_STATIC_EXTENDED_WAIT:
            value = p->static_extended_wait;
            break;

        case MPMC_DYNAMIC_CONFIG0:
        case MPMC_DYNAMIC_CONFIG1:
        case MPMC_DYNAMIC_CONFIG2:
        case MPMC_DYNAMIC_CONFIG3:
            value = p->dynamic_config[(haddr - MPMC_DYNAMIC_CONFIG0) / MPMC_SELECT_STEP];
            break;

        case MPMC_DYNAMIC_RAS_CAS0:
        case MPMC_DYNAMIC_RAS_CAS1:
        case MPMC_DYNAMIC_RAS_CAS2:
        case MPMC_DYNAMIC_RAS_CAS3:
            value = p->dynamic_ras_cas[(haddr - MPMC_DYNAMIC_RAS_CAS0) / MPMC_SELECT_STEP];
            break;

        case MPMC_STATIC_CONFIG0:
        case MPMC_STATIC_CONFIG1:
        case MPMC_STATIC_CONFIG2:
        case MPMC_STATIC_CONFIG3:
            value = p->static_config[(haddr - MPMC_STATIC_CONFIG0) / MPMC_SELECT_STEP];
            break;

        case MPMC_STATIC_WAIT_WEN0:
        case MPMC_STATIC_WAIT_WEN1:
        case MPMC_STATIC_WAIT_WEN2:
        case MPMC_STATIC_WAIT_WEN3:
            value = p->static_wait_wen[(haddr - MPMC_STATIC_WAIT_WEN0) / MPMC_SELECT_STEP];
            break;

        case MPMC_STATIC_WAIT_OEN0:
        case MPMC_STATIC_WAIT_OEN1:
        case MPMC_STATIC_WAIT_OEN2:
        case MPMC_STATIC_WAIT_OEN3:
            value = p->static_wait_oen[(haddr - MPMC_STATIC_WAIT_OEN0) / MPMC_SELECT_STEP];
            break;

        case MPMC_STATIC_WAIT_RD0:
        case MPMC_STATIC_WAIT_RD1:
        case MPMC_STATIC_WAIT_RD2:
        case MPMC_STATIC_WAIT_RD3:
            value = p->static_wait_rd[(haddr - MPMC_STATIC_WAIT_RD0) / MPMC_SELECT_STEP];
            break;

        case MPMC_STATIC_WAIT_PAGE0:
        case MPMC_STATIC_WAIT_PAGE1:
        case MPMC_STATIC_WAIT_PAGE2:
        case MPMC_STATIC_WAIT_PAGE3:
            value = p->static_wait_page[(haddr - MPMC_STATIC_WAIT_PAGE0) / MPMC_SELECT_STEP];
            break;

        case MPMC_STATIC_WAIT_WR0:
        case MPMC_STATIC_WAIT_WR1:
        case MPMC_STATIC_WAIT_WR2:
        case MPMC_STATIC_WAIT_WR3:
            value = p->static_wait_wr[(haddr - MPMC_STATIC_WAIT_WR0) / MPMC_SELECT_STEP];
            break;

        case MPMC_STATIC_WAIT_TURN0:
        case MPMC_STATIC_WAIT_TURN1:
        case MPMC_STATIC_WAIT_TURN2:
        case MPMC_STATIC_WAIT_TURN3:
            value = p->static_wait_turn[(haddr - MPMC_STATIC_WAIT_TURN0) / MPMC_SELECT_STEP];
            break;

        case MPMC_ITCR:
            value = p->itcr;
            break;

        case MPMC_ITIP:
            value = mpmc_get_itip(p);
            break;

        case MPMC_ITOP:
            value = mpmc_get_itop(p);
            break;

        case MPMC_PERIPH_ID4:
            value = ((MPMC_BUFFERS - 1) << MPMC_PERIPH_ID4_BUFFERS_SHIFT) | (MPMC_PORTS - 1);
            break;

        case MPMC_PERIPH_ID5 ... MPMC_PERIPH_ID7:
            value = 0;
            break;

        case MPMC_PERIPH_ID0 ... MPMC_PERIPH_ID3:
            value = extract32(p->peripheral_id, (haddr - MPMC_PERIPH_ID0) * 2, 8);
            break;

        case MPMC_PCELL_ID0 ... MPMC_PCELL_ID3:
            value = extract32(MPMC_PCELL_ID, (haddr - MPMC_PCELL_ID0) * 2, 8);
            break;

        default:
            DEBUG_GUEST_ERROR(&p->dbg, "unknown reg read: %02"PRIX64"\n", haddr);
            break;
    }

    return value;
}

static void mpmc_io_write(void *opaque, hwaddr haddr, uint64_t value, unsigned _size) {
    Pl172Mpmc *p = opaque;

    switch (haddr) {
        case MPMC_CONTROL:
            mpmc_write_control(p, value);
            break;

        case MPMC_CONFIG:
            p->config = value;
            break;

        case MPMC_DYNAMIC_CONTROL:
            p->dynamic_control = value;
            mpmc_update_power_state(p);
            break;

        case MPMC_DYNAMIC_REFRESH:
            p->dynamic_refresh = value;
            break;

        case MPMC_DYNAMIC_READ_CONFIG:
            p->dynamic_read_config = value;
            break;

        case MPMC_DYNAMIC_RP:
            p->dynamic_rp = value;
            break;

        case MPMC_DYNAMIC_RAS:
            p->dynamic_ras = value;
            break;

        case MPMC_DYNAMIC_SREX:
            p->dynamic_srex = value;
            break;

        case MPMC_DYNAMIC_APR:
            p->dynamic_apr = value;
            break;

        case MPMC_DYNAMIC_DAL:
            p->dynamic_dal = value;
            break;

        case MPMC_DYNAMIC_WR:
            p->dynamic_wr = value;
            break;

        case MPMC_DYNAMIC_RC:
            p->dynamic_rc = value;
            break;

        case MPMC_DYNAMIC_RFC:
            p->dynamic_rfc = value;
            break;

        case MPMC_DYNAMIC_XSR:
            p->dynamic_xsr = value;
            break;

        case MPMC_DYNAMIC_RRD:
            p->dynamic_rrd = value;
            break;

        case MPMC_DYNAMIC_MRD:
            p->dynamic_mrd = value;
            break;

        case MPMC_STATIC_EXTENDED_WAIT:
            p->static_extended_wait = value;
            break;

        case MPMC_DYNAMIC_CONFIG0:
        case MPMC_DYNAMIC_CONFIG1:
        case MPMC_DYNAMIC_CONFIG2:
        case MPMC_DYNAMIC_CONFIG3:
            mpmc_write_dynamic_config(p, (haddr - MPMC_DYNAMIC_CONFIG0) / MPMC_SELECT_STEP, value);
            break;

        case MPMC_DYNAMIC_RAS_CAS0:
        case MPMC_DYNAMIC_RAS_CAS1:
        case MPMC_DYNAMIC_RAS_CAS2:
        case MPMC_DYNAMIC_RAS_CAS3:
            p->dynamic_ras_cas[(haddr - MPMC_DYNAMIC_RAS_CAS0) / MPMC_SELECT_STEP] = value;
            break;

        case MPMC_STATIC_CONFIG0:
        case MPMC_STATIC_CONFIG1:
        case MPMC_STATIC_CONFIG2:
        case MPMC_STATIC_CONFIG3:
            mpmc_write_static_config(p, (haddr - MPMC_STATIC_CONFIG0) / MPMC_SELECT_STEP, value);
            break;

        case MPMC_STATIC_WAIT_WEN0:
        case MPMC_STATIC_WAIT_WEN1:
        case MPMC_STATIC_WAIT_WEN2:
        case MPMC_STATIC_WAIT_WEN3:
            p->static_wait_wen[(haddr - MPMC_STATIC_WAIT_WEN0) / MPMC_SELECT_STEP] = value;
            break;

        case MPMC_STATIC_WAIT_OEN0:
        case MPMC_STATIC_WAIT_OEN1:
        case MPMC_STATIC_WAIT_OEN2:
        case MPMC_STATIC_WAIT_OEN3:
            p->static_wait_oen[(haddr - MPMC_STATIC_WAIT_OEN0) / MPMC_SELECT_STEP] = value;
            break;

        case MPMC_STATIC_WAIT_RD0:
        case MPMC_STATIC_WAIT_RD1:
        case MPMC_STATIC_WAIT_RD2:
        case MPMC_STATIC_WAIT_RD3:
            p->static_wait_rd[(haddr - MPMC_STATIC_WAIT_RD0) / MPMC_SELECT_STEP] = value;
            break;

        case MPMC_STATIC_WAIT_PAGE0:
        case MPMC_STATIC_WAIT_PAGE1:
        case MPMC_STATIC_WAIT_PAGE2:
        case MPMC_STATIC_WAIT_PAGE3:
            p->static_wait_page[(haddr - MPMC_STATIC_WAIT_PAGE0) / MPMC_SELECT_STEP] = value;
            break;

        case MPMC_STATIC_WAIT_WR0:
        case MPMC_STATIC_WAIT_WR1:
        case MPMC_STATIC_WAIT_WR2:
        case MPMC_STATIC_WAIT_WR3:
            p->static_wait_wr[(haddr - MPMC_STATIC_WAIT_WR0) / MPMC_SELECT_STEP] = value;
            break;

        case MPMC_STATIC_WAIT_TURN0:
        case MPMC_STATIC_WAIT_TURN1:
        case MPMC_STATIC_WAIT_TURN2:
        case MPMC_STATIC_WAIT_TURN3:
            p->static_wait_turn[(haddr - MPMC_STATIC_WAIT_TURN0) / MPMC_SELECT_STEP] = value;
            break;

        case MPMC_ITCR:
            p->itcr = value;
            mpmc_update_power_state(p);
            break;

        case MPMC_ITIP:
            if (p->itcr & MPMC_ITCR_T) {
                p->itip = value;
                mpmc_update_power_state(p);
            }
            break;

        case MPMC_ITOP:
            if (p->itcr & MPMC_ITCR_T) {
                p->itop = value;
                mpmc_update_power_state(p);
            }
            break;

        default:
            DEBUG_GUEST_ERROR(&p->dbg, "unknown reg write: %02"PRIX64" = %08"PRIX64"\n", haddr, value);
            break;
    }
}

/* DDI 0215E section 2.1.1: a register access of another size than a word gets an error response. */
static const MemoryRegionOps mpmc_io_ops = {
    .read = mpmc_io_read,
    .write = mpmc_io_write,
    .endianness = DEVICE_NATIVE_ENDIAN,
    .valid = {
        .min_access_size = 4,
        .max_access_size = 4,
    },
};

static MemTxResult mpmc_error_read(
    void *_opaque,
    hwaddr _addr,
    uint64_t *value,
    unsigned _size,
    MemTxAttrs _attrs
) {
    *value = 0;
    return MEMTX_ERROR;
}

static MemTxResult mpmc_error_write(
    void *_opaque,
    hwaddr _addr,
    uint64_t _value,
    unsigned _size,
    MemTxAttrs _attrs
) {
    return MEMTX_ERROR;
}

static const MemoryRegionOps mpmc_error_ops = {
    .read_with_attrs = mpmc_error_read,
    .write_with_attrs = mpmc_error_write,
    .endianness = DEVICE_NATIVE_ENDIAN,
    .valid = {
        .min_access_size = 1,
        .max_access_size = 4,
    },
};

/* In the MODE state a read loads the mode register of a bank with the row address. */
static uint64_t mpmc_command_read(void *opaque, hwaddr addr, unsigned _size) {
    MpmcSelect *s = opaque;
    Pl172Mpmc *p = s->mpmc;
    int select = s - p->selects;
    uint32_t command = p->dynamic_control & MPMC_DYNAMIC_CONTROL_INITIALIZATION;
    MpmcAddressMapping mapping;

    if (command != MPMC_DYNAMIC_CONTROL_INITIALIZATION_MODE)
        return 0;
    if (mpmc_decode_address_mapping(mpmc_get_select_config(p, select), &mapping)) {
        uint32_t bank = extract32(addr, mapping.bank_shift, mapping.sdram.bank_bits);
        uint32_t mode = extract32(addr, mapping.row_shift, mapping.sdram.row_bits);

        DEBUG_LOG(&p->dbg, "CS%d: mode register %u = 0x%04X\n", select, bank, mode);
    }
    return 0;
}

static void mpmc_command_write(void *_opaque, hwaddr _addr, uint64_t _value, unsigned _size) {
}

static const MemoryRegionOps mpmc_command_ops = {
    .read = mpmc_command_read,
    .write = mpmc_command_write,
    .endianness = DEVICE_NATIVE_ENDIAN,
    .valid = {
        .min_access_size = 1,
        .max_access_size = 4,
    },
};

static uint64_t mpmc_unmapped_read(void *opaque, hwaddr haddr, unsigned size) {
    MpmcSelect *s = opaque;
    int select = s - s->mpmc->selects;

    DEBUG_LOG(&s->mpmc->dbg, "read[%u] undefined memory at CS%d + %08"PRIX64"\n", size, select, haddr);
    return MAKE_64BIT_MASK(0, size * 8);
}

static void mpmc_unmapped_write(void *opaque, hwaddr haddr, uint64_t value, unsigned size) {
    MpmcSelect *s = opaque;
    int select = s - s->mpmc->selects;

    DEBUG_LOG(&s->mpmc->dbg, "write[%u] undefined memory at CS%d + %08"PRIX64": %08"PRIX64"\n",
        size, select, haddr, value);
}

static const MemoryRegionOps mpmc_unmapped_ops = {
    .read = mpmc_unmapped_read,
    .write = mpmc_unmapped_write,
    .endianness = DEVICE_NATIVE_ENDIAN,
    .valid = {
        .min_access_size = 1,
        .max_access_size = 4,
    },
};

static void mpmc_handle_srefreq(void *opaque, int _n, int level) {
    Pl172Mpmc *p = opaque;

    p->srefreq_level = level;
    mpmc_update_power_state(p);
}

static void mpmc_handle_data_line(void *_opaque, int _n, int _level) {
}

static void mpmc_init_output_lines(DeviceState *dev, qemu_irq *lines, const char *prefix, int count) {
    for (int i = 0; i < count; i++) {
        g_autofree char *name = g_strdup_printf("%s%d", prefix, i);
        qdev_init_gpio_out_named(dev, &lines[i], name, 1);
    }
}

static void mpmc_init_bus(Pl172Mpmc *p) {
    static const char *const select_lines[MPMC_SELECTS] = {
        "STCSOUT0", "STCSOUT1", "STCSOUT2", "STCSOUT3", "DYCSOUT0", "DYCSOUT1", "DYCSOUT2", "DYCSOUT3",
    };
    static const char *const data_lines[MPMC_DATA_LINES] = {
        "DATA0", "DATA1", "DATA2", "DATA3", "DATA4", "DATA5", "DATA6", "DATA7",
        "DATA8", "DATA9", "DATA10", "DATA11", "DATA12", "DATA13", "DATA14", "DATA15",
        "DATA16", "DATA17", "DATA18", "DATA19", "DATA20", "DATA21", "DATA22", "DATA23",
        "DATA24", "DATA25", "DATA26", "DATA27", "DATA28", "DATA29", "DATA30", "DATA31",
    };
    static const char *const address_lines[MPMC_ADDRESS_LINES] = {
        "ADDROUT0", "ADDROUT1", "ADDROUT2", "ADDROUT3", "ADDROUT4", "ADDROUT5", "ADDROUT6",
        "ADDROUT7", "ADDROUT8", "ADDROUT9", "ADDROUT10", "ADDROUT11", "ADDROUT12", "ADDROUT13",
        "ADDROUT14", "ADDROUT15", "ADDROUT16", "ADDROUT17", "ADDROUT18", "ADDROUT19", "ADDROUT20",
        "ADDROUT21", "ADDROUT22", "ADDROUT23", "ADDROUT24", "ADDROUT25", "ADDROUT26", "ADDROUT27",
    };
    const MemoryBusPins pins = {
        .write_enable = "WEOUT",
        .output_enable = "OEOUT",
        .data_lines = data_lines,
        .data_lines_count = MPMC_DATA_LINES,
        .address_lines = address_lines,
        .address_lines_count = MPMC_ADDRESS_LINES,
    };
    DeviceState *dev = DEVICE(p);

    qdev_init_gpio_out_named(dev, &p->write_enable_line, "WEOUT", 1);
    qdev_init_gpio_out_named(dev, &p->output_enable_line, "OEOUT", 1);
    qdev_init_gpio_out_named(dev, &p->row_strobe_line, "RASOUT", 1);
    qdev_init_gpio_out_named(dev, &p->column_strobe_line, "CASOUT", 1);
    mpmc_init_output_lines(dev, p->clock_lines, "CLKOUT", MPMC_CONTROL_LINES);
    mpmc_init_output_lines(dev, p->clock_enable_lines, "CKEOUT", MPMC_CONTROL_LINES);
    mpmc_init_output_lines(dev, p->data_mask_lines, "DQMOUT", MPMC_CONTROL_LINES);
    mpmc_init_output_lines(dev, p->byte_select_lines, "BLSOUT", MPMC_CONTROL_LINES);
    mpmc_init_output_lines(dev, p->select_lines, "STCSOUT", MPMC_STATIC_SELECTS);
    mpmc_init_output_lines(dev, p->select_lines + MPMC_STATIC_SELECTS, "DYCSOUT", MPMC_DYNAMIC_SELECTS);
    mpmc_init_output_lines(dev, p->address_lines, "ADDROUT", MPMC_ADDRESS_LINES);
    for (int i = 0; i < MPMC_DATA_LINES; i++) {
        qdev_init_gpio_in_named(dev, mpmc_handle_data_line, data_lines[i], 1);
        qdev_init_gpio_out_named(dev, &p->data_lines[i], data_lines[i], 1);
    }
    p->bus = memory_bus_new(dev, "MEMORY", &pins);
    memory_bus_set_select_lines(p->bus, select_lines, MPMC_SELECTS, mpmc_set_window);
}

static void mpmc_init_select(Pl172Mpmc *p, int select) {
    MpmcSelect *s = &p->selects[select];
    Object *obj = OBJECT(p);

    s->mpmc = p;
    memory_region_init(&s->window, obj, "window[*]", MPMC_WINDOW_SIZE);
    memory_region_init(&s->memory, obj, "memory[*]", MPMC_WINDOW_SIZE);
    memory_region_init_io(&s->error, obj, &mpmc_error_ops, s, "error[*]", MPMC_WINDOW_SIZE);
    memory_region_init_io(&s->command, obj, &mpmc_command_ops, s, "command[*]", MPMC_WINDOW_SIZE);
    memory_region_init_io(&s->unmapped, obj, &mpmc_unmapped_ops, s, "unmapped[*]", MPMC_WINDOW_SIZE);
    memory_region_add_subregion(&s->window, 0, &s->memory);
    memory_region_add_subregion_overlap(&s->window, 0, &s->error, 2);
    memory_region_add_subregion_overlap(&s->window, 0, &s->command, 1);
    memory_region_add_subregion_overlap(&s->window, 0, &s->unmapped, -1);
    sysbus_init_mmio(SYS_BUS_DEVICE(p), &s->window);
}

/* Memory region 0 has the registers, region 1 + n is the memory of chip select n. */
static void mpmc_init(Object *obj) {
    Pl172Mpmc *p = PL172_MPMC(obj);
    DeviceState *dev = DEVICE(obj);

    memory_region_init_io(&p->mmio, obj, &mpmc_io_ops, p, TYPE_PL172_MPMC, MPMC_IO_SIZE);
    sysbus_init_mmio(SYS_BUS_DEVICE(obj), &p->mmio);
    for (int i = 0; i < MPMC_SELECTS; i++)
        mpmc_init_select(p, i);
    qdev_init_gpio_in_named(dev, mpmc_handle_srefreq, "SREFREQ", 1);
    qdev_init_gpio_out_named(dev, &p->srefack_line, "SREFACK", 1);
    mpmc_init_bus(p);
}

static void mpmc_finalize(Object *obj) {
    Pl172Mpmc *p = PL172_MPMC(obj);

    for (int i = 0; i < MPMC_SELECTS; i++)
        g_free(p->selects[i].pieces);
}

static void mpmc_realize(DeviceState *dev, Error **_errp) {
    Pl172Mpmc *p = PL172_MPMC(dev);

    debug_channel_init_device_regs(&p->dbg, dev, &pl172_mpmc_debug_regs);
    debug_channel_attach_mr(&p->dbg, &p->mmio, 0);
    for (int i = 0; i < MPMC_SELECTS; i++) {
        debug_channel_attach_mr(&p->dbg, &p->selects[i].error, MPMC_IO_SIZE);
        debug_channel_attach_mr(&p->dbg, &p->selects[i].command, MPMC_IO_SIZE);
    }
}

/* DDI 0215E tables 3-1 and A-7, the values after nPOR. */
static void mpmc_reset(DeviceState *dev) {
    Pl172Mpmc *p = PL172_MPMC(dev);

    p->control = MPMC_CONTROL_ENABLE | MPMC_CONTROL_ADDRESS_MIRROR;
    p->config = 0;
    p->dynamic_control = MPMC_DYNAMIC_CONTROL_CS | MPMC_DYNAMIC_CONTROL_SR;
    p->dynamic_refresh = 0;
    p->dynamic_read_config = 0;
    p->dynamic_rp = MPMC_DYNAMIC_RP_TRP;
    p->dynamic_ras = MPMC_DYNAMIC_RAS_TRAS;
    p->dynamic_srex = MPMC_DYNAMIC_SREX_TSREX;
    p->dynamic_apr = MPMC_DYNAMIC_APR_TAPR;
    p->dynamic_dal = MPMC_DYNAMIC_DAL_TDAL;
    p->dynamic_wr = MPMC_DYNAMIC_WR_TWR;
    p->dynamic_rc = MPMC_DYNAMIC_RC_TRC;
    p->dynamic_rfc = MPMC_DYNAMIC_RFC_TRFC;
    p->dynamic_xsr = MPMC_DYNAMIC_XSR_TXSR;
    p->dynamic_rrd = MPMC_DYNAMIC_RRD_TRRD;
    p->dynamic_mrd = MPMC_DYNAMIC_MRD_TMRD;
    p->static_extended_wait = 0;
    for (int i = 0; i < MPMC_DYNAMIC_SELECTS; i++) {
        p->dynamic_config[i] = 0;
        p->dynamic_ras_cas[i] = MPMC_DYNAMIC_RAS_CAS_RAS | MPMC_DYNAMIC_RAS_CAS_CAS;
    }
    for (int i = 0; i < MPMC_STATIC_SELECTS; i++) {
        p->static_config[i] = 0;
        p->static_wait_wen[i] = 0;
        p->static_wait_oen[i] = 0;
        p->static_wait_rd[i] = MPMC_STATIC_WAIT_RD_WAITRD;
        p->static_wait_page[i] = MPMC_STATIC_WAIT_PAGE_WAITPAGE;
        p->static_wait_wr[i] = MPMC_STATIC_WAIT_WR_WAITWR;
        p->static_wait_turn[i] = MPMC_STATIC_WAIT_TURN_WAITTURN;
    }
    p->itcr = 0;
    p->itip = 0;
    p->itop = 0;

    for (int i = 0; i < MPMC_SELECTS; i++)
        qemu_irq_raise(p->select_lines[i]);
    for (int i = 0; i < MPMC_CONTROL_LINES; i++) {
        qemu_irq_raise(p->data_mask_lines[i]);
        qemu_irq_raise(p->byte_select_lines[i]);
    }
    qemu_irq_raise(p->row_strobe_line);
    qemu_irq_raise(p->column_strobe_line);
    qemu_irq_raise(p->write_enable_line);
    qemu_irq_raise(p->output_enable_line);

    memory_region_transaction_begin();
    mpmc_map_devices(p, MAKE_64BIT_MASK(0, MPMC_SELECTS));
    mpmc_update_power_state(p);
    memory_region_transaction_commit();
}

static const Property mpmc_properties[] = {
    DEFINE_PROP_UINT32("peripheral-id", Pl172Mpmc, peripheral_id, 0),
};

static void mpmc_class_init(ObjectClass *klass, const void *_data) {
    DeviceClass *dc = DEVICE_CLASS(klass);

    device_class_set_props(dc, mpmc_properties);
    device_class_set_legacy_reset(dc, mpmc_reset);
    dc->realize = mpmc_realize;
}

static const TypeInfo mpmc_types[] = {
    {
        .name = TYPE_PL172_MPMC,
        .parent = TYPE_SYS_BUS_DEVICE,
        .instance_size = sizeof(Pl172Mpmc),
        .instance_init = mpmc_init,
        .instance_finalize = mpmc_finalize,
        .class_init = mpmc_class_init,
    },
};

DEFINE_TYPES(mpmc_types)
