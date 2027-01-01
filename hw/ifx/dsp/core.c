/* SPDX-License-Identifier: GPL-2.0-or-later */
#include "qemu/osdep.h"
#include "qemu/atomic.h"
#include "qemu/bitops.h"
#include "qemu/bswap.h"
#include "qapi/error.h"
#include "hw/ifx/dsp/core.h"
#include "target/teak/cpu.h"

#define DSP_SLICE_CYCLES    4096
#define DSP_BRANCH_ALWAYS_WORD  0x4180U
#define DSP_PROGRAM_ROM_ENTRY_OFFSET    2
#define DSP_CORE_INTERRUPT_COUNT    3
#define DSP_CORE_PAGE_BITS  2
#define DSP_CORE_EXTERNAL_COUNT 4
#define DSP_MAX_DATA_SECTION_COUNT  64

typedef struct DspDataSection DspDataSection;
typedef struct DspExternalRegister DspExternalRegister;

/* A part of the data space in one region. The RAM pointers start at the base; without one, mr is called. */
struct DspDataSection {
    MemoryRegion *mr;
    hwaddr mr_offset;
    uint32_t base;
    uint32_t size;
    uint16_t *read_ram;
    uint16_t *write_ram;
};

struct DspExternalRegister {
    MemoryRegion *mr;
    hwaddr offset;
};

struct IfxDspCore {
    DeviceState parent_obj;
    const IfxDspConfig *config;
    DebugChannel dbg;
    DspTime *time;
    /* The cycles until the end of the run. The last instruction can go beyond it, the peripherals stop there. */
    size_t run_cycles;
    TeakCPU *cpu;
    MemoryRegion data_space;
    AddressSpace data_as;
    MemoryRegion x_ram;
    MemoryRegion y_ram;
    MemoryRegion shared_ram;
    MemoryRegion data_rom;
    MemoryRegion data_rom_banks;
    MemoryRegion data_rom_window;
    uint16_t *shared_words;
    DspExternalRegister external[DSP_CORE_EXTERNAL_COUNT];
    DspDataSection data_sections[DSP_MAX_DATA_SECTION_COUNT];
    size_t data_section_count;
    uint8_t data_section_map[IFX_DSP_ADDRESS_SPACE_WORDS];
    uint8_t program_page;
    uint8_t data_page;
    bool idle;
    bool halted;
    bool core_disabled;
};

static uint16_t dsp_core_read_u16(const uint8_t *data) {
    return (data[0] | ((uint16_t) data[1] << 8));
}

static void dsp_core_load_words(uint16_t *destination, const uint8_t *source, size_t words) {
    for (size_t i = 0; i < words; i++)
        qatomic_set(&destination[i], dsp_core_read_u16(source + i * sizeof(uint16_t)));
}

void dsp_core_wake(IfxDspCore *core) {
    qatomic_set(&core->idle, false);
}

static DspDataSection *dsp_core_find_data_section(IfxDspCore *core, uint16_t address) {
    return &core->data_sections[core->data_section_map[address]];
}

static void dsp_core_map_data_pages(IfxDspCore *core, const DspDataSection *section) {
    uint32_t first = ROUND_UP(section->base, TEAK_DATA_PAGE_WORDS);
    uint32_t end = ROUND_DOWN(section->base + section->size, TEAK_DATA_PAGE_WORDS);
    uint32_t offset = first - section->base;

    if (first >= end || core->cpu->env.memory.wait_cycles[section->base / TEAK_WAIT_PAGE_WORDS] != 0)
        return;
    if (section->read_ram != NULL)
        teak_cpu_map_data_read(core->cpu, first, end - first, section->read_ram + offset);
    if (section->write_ram != NULL)
        teak_cpu_map_data_write(core->cpu, first, end - first, section->write_ram + offset);
}

static void dsp_core_handle_program_page(void *opaque, int bit, int level) {
    IfxDspCore *core = opaque;
    uint8_t page = deposit32(core->program_page, bit, 1, level != 0);

    if (page == core->program_page)
        return;
    core->program_page = page;
    teak_cpu_set_program_bank(core->cpu, page);
}

/* The bank changes too often to rebuild the memory map, so the section gets the words of the new one. */
static void dsp_core_handle_data_page(void *opaque, int bit, int level) {
    IfxDspCore *core = opaque;
    const IfxDspConfig *config = core->config;
    uint8_t page = deposit32(core->data_page, bit, 1, level != 0);

    if (page == core->data_page)
        return;
    g_assert(page < config->data_bank_count);
    core->data_page = page;

    DspDataSection *section = dsp_core_find_data_section(core, config->data_bank_base);
    uint16_t *banks = memory_region_get_ram_ptr(&core->data_rom_banks);

    section->read_ram = banks + page * config->data_bank_size;
    dsp_core_map_data_pages(core, section);
}

static void dsp_core_handle_disable(void *opaque, int _n, int level) {
    IfxDspCore *core = opaque;

    if (!level)
        return;
    qatomic_set(&core->core_disabled, true);
    teak_cpu_request_exit(core->cpu);
}

static void dsp_core_handle_interrupt(void *opaque, int line, int level) {
    IfxDspCore *core = opaque;

    teak_cpu_set_interrupt_lines(core->cpu, deposit32(core->cpu->env.state.interrupt_lines, line, 1, level != 0));
    if (level)
        dsp_core_wake(core);
}

static void dsp_core_stop(void *opaque) {
    IfxDspCore *core = opaque;
    teak_cpu_request_exit(core->cpu);
}

static void dsp_core_advance_cycles(void *opaque, size_t cycles) {
    IfxDspCore *core = opaque;
    size_t time_cycles = MIN(cycles, core->run_cycles);

    core->run_cycles -= time_cycles;
    dsp_time_advance(core->time, time_cycles);
}

/* Programs poll registers, and the common dispatcher is measurably slower than a direct call. */
static uint16_t dsp_core_region_read(MemoryRegion *mr, hwaddr offset) {
    return mr->ops->read(mr->opaque, offset, sizeof(uint16_t));
}

static void dsp_core_region_write(MemoryRegion *mr, hwaddr offset, uint16_t value) {
    mr->ops->write(mr->opaque, offset, value, sizeof(uint16_t));
}

static uint16_t dsp_core_data_read(void *opaque, uint32_t address) {
    const DspDataSection *section = dsp_core_find_data_section(opaque, address);
    uint32_t offset = (uint16_t) address - section->base;

    if (section->read_ram != NULL)
        return qatomic_read(&section->read_ram[offset]);
    return dsp_core_region_read(section->mr, section->mr_offset + offset * sizeof(uint16_t));
}

static void dsp_core_data_write(void *opaque, uint32_t address, uint16_t value) {
    IfxDspCore *core = opaque;
    const DspDataSection *section = dsp_core_find_data_section(core, address);
    uint32_t offset = (uint16_t) address - section->base;

    if (memory_region_is_rom(section->mr))
        return;
    if (section->write_ram == NULL) {
        dsp_core_region_write(section->mr, section->mr_offset + offset * sizeof(uint16_t), value);
        return;
    }
    qatomic_set(&section->write_ram[offset], value);
    if (section->mr == &core->shared_ram)
        DEBUG_LOG(&core->dbg, "shared write: address=%04X offset=%04X value=%04X pc=%05X\n", (uint16_t) address, offset,
            value, core->cpu->env.state.trace_pc);
}

static uint16_t dsp_core_external_read(void *opaque, uint32_t index) {
    const DspExternalRegister *external = &((IfxDspCore *) opaque)->external[index];
    return external->mr != NULL ? dsp_core_region_read(external->mr, external->offset) : 0;
}

static void dsp_core_external_write(void *opaque, uint32_t index, uint16_t value) {
    const DspExternalRegister *external = &((IfxDspCore *) opaque)->external[index];

    if (external->mr != NULL)
        dsp_core_region_write(external->mr, external->offset, value);
}

static void dsp_core_load_program(IfxDspCore *core, const uint8_t *program_rom) {
    const IfxDspConfig *config = core->config;
    size_t fixed_words = config->program_bank_base - config->program_rom_base;
    size_t bank_words = IFX_DSP_ADDRESS_SPACE_WORDS - config->program_bank_base;
    size_t rom_words = fixed_words + config->program_bank_count * bank_words;
    uint8_t *program = core->cpu->env.program;

    /* P:0000 is the reset vector (TeakLite 4.41, 3.6.1); hardware holds a br to the ROM entry. */
    stw_le_p(program, DSP_BRANCH_ALWAYS_WORD);
    stw_le_p(program + sizeof(uint16_t), config->program_rom_base + DSP_PROGRAM_ROM_ENTRY_OFFSET);
    memcpy(program + config->program_rom_base * sizeof(uint16_t), program_rom, rom_words * sizeof(uint16_t));
}

static void dsp_core_set_wait_cycles(TeakMemory *memory, const IfxDspConfig *config) {
    for (size_t i = 0; i < config->wait_region_count; i++) {
        const IfxDspWaitRegion *region = &config->wait_regions[i];

        for (uint32_t offset = 0; offset < region->size; offset += TEAK_WAIT_PAGE_WORDS)
            memory->wait_cycles[(region->base + offset) / TEAK_WAIT_PAGE_WORDS] = region->cycles;
    }
}

static void dsp_core_init_ram(IfxDspCore *core, MemoryRegion *mr, const char *name, uint32_t base, uint32_t words) {
    memory_region_init_ram(mr, OBJECT(core), name, words * sizeof(uint16_t), &error_abort);
    memory_region_add_subregion(&core->data_space, base * sizeof(uint16_t), mr);
}

static void dsp_core_init_rom(
    IfxDspCore *core,
    MemoryRegion *mr,
    const char *name,
    const uint8_t *words,
    size_t word_count
) {
    memory_region_init_rom(mr, OBJECT(core), name, word_count * sizeof(uint16_t), &error_abort);
    dsp_core_load_words(memory_region_get_ram_ptr(mr), words, word_count);
}

static void dsp_core_init_data_rom(IfxDspCore *core, const uint8_t *data_rom) {
    const IfxDspConfig *config = core->config;
    size_t fixed_words = config->data_bank_base - config->data_rom_base;

    if (fixed_words != 0) {
        dsp_core_init_rom(core, &core->data_rom, "ifx-dsp-data-rom", data_rom, fixed_words);
        memory_region_add_subregion(&core->data_space, config->data_rom_base * sizeof(uint16_t), &core->data_rom);
    }
    dsp_core_init_rom(core, &core->data_rom_banks, "ifx-dsp-data-rom-banks", data_rom + fixed_words * sizeof(uint16_t),
        config->data_bank_count * config->data_bank_size);
    memory_region_init_alias(&core->data_rom_window, OBJECT(core), "ifx-dsp-data-rom-window", &core->data_rom_banks, 0,
        config->data_bank_size * sizeof(uint16_t));
    memory_region_add_subregion(&core->data_space, config->data_bank_base * sizeof(uint16_t),
        &core->data_rom_window);
}

static void dsp_core_init_data_space(IfxDspCore *core, const uint8_t *data_rom) {
    const IfxDspConfig *config = core->config;

    memory_region_init(&core->data_space, OBJECT(core), "ifx-dsp-data",
        IFX_DSP_ADDRESS_SPACE_WORDS * sizeof(uint16_t));
    address_space_init(&core->data_as, &core->data_space, "ifx-dsp-data");
    dsp_core_init_ram(core, &core->x_ram, "ifx-dsp-x-ram", 0, config->x_ram_size);
    object_property_add_const_link(OBJECT(core), "X_RAM", OBJECT(&core->x_ram));
    dsp_core_init_ram(core, &core->shared_ram, "ifx-dsp-shared-ram", config->shared_base, config->shared_size);
    dsp_core_init_ram(core, &core->y_ram, "ifx-dsp-y-ram", config->y_space_base,
        IFX_DSP_ADDRESS_SPACE_WORDS - config->y_space_base);
    dsp_core_init_data_rom(core, data_rom);
    core->shared_words = memory_region_get_ram_ptr(&core->shared_ram);
}

void dsp_core_map_region(IfxDspCore *core, uint16_t base, MemoryRegion *mr, int priority) {
    memory_region_add_subregion_overlap(&core->data_space, base * sizeof(uint16_t), mr, priority);
}

void dsp_core_map_external(IfxDspCore *core, size_t index, MemoryRegion *mr) {
    size_t count = memory_region_size(mr) / sizeof(uint16_t);

    g_assert(index + count <= ARRAY_SIZE(core->external));
    for (size_t i = 0; i < count; i++)
        core->external[index + i] = (DspExternalRegister) { mr, i * sizeof(uint16_t) };
}

static void dsp_core_add_data_section(IfxDspCore *core, uint32_t base, const MemoryRegionSection *region) {
    MemoryRegion *mr = region->mr;
    bool is_ram = memory_region_is_ram(mr);
    DspDataSection section = {
        .mr = mr,
        .mr_offset = region->offset_within_region,
        .base = base,
        .size = int128_get64(region->size) / sizeof(uint16_t),
    };

    g_assert(core->data_section_count < ARRAY_SIZE(core->data_sections));
    if (is_ram || memory_region_is_romd(mr)) {
        uint16_t *ram = memory_region_get_ram_ptr(mr) + region->offset_within_region;

        section.read_ram = ram;
        section.write_ram = is_ram && !memory_region_is_rom(mr) ? ram : NULL;
    }
    memset(&core->data_section_map[base], core->data_section_count, section.size);
    core->data_sections[core->data_section_count++] = section;
    dsp_core_map_data_pages(core, &section);
}

void dsp_core_finish_map(IfxDspCore *core) {
    uint32_t base = 0;

    while (base < IFX_DSP_ADDRESS_SPACE_WORDS) {
        uint32_t words = IFX_DSP_ADDRESS_SPACE_WORDS - base;
        MemoryRegionSection region =
            memory_region_find(&core->data_space, base * sizeof(uint16_t), words * sizeof(uint16_t));

        g_assert(region.mr != NULL && region.offset_within_address_space == base * sizeof(uint16_t));
        dsp_core_add_data_section(core, base, &region);
        base += int128_get64(region.size) / sizeof(uint16_t);
        memory_region_unref(region.mr);
    }
}

IfxDspCore *dsp_core_create(
    Object *parent,
    CPUState *runner,
    const IfxDspConfig *config,
    const IfxDspRom *rom,
    DspTime *time,
    const DebugChannel *dbg,
    Error **errp
) {
    IfxDspCore *core = IFX_DSP_CORE(qdev_new(TYPE_IFX_DSP_CORE));
    TeakMemory memory = {
        .program_rom_base = config->program_rom_base,
        .program_bank_base = config->program_bank_base,
        .program_bank_count = config->program_bank_count,
        .data = {
            .opaque = core,
            .read = dsp_core_data_read,
            .write = dsp_core_data_write,
        },
        .external = {
            .opaque = core,
            .read = dsp_core_external_read,
            .write = dsp_core_external_write,
        },
        .cycle_opaque = core,
        .advance_cycles = dsp_core_advance_cycles,
        .cycle_sensitive_base = config->mmio_base,
        .cycle_sensitive_size = config->mmio_size,
        .y_space_base = config->y_space_base,
    };

    object_property_add_child(parent, "core", OBJECT(core));
    object_unref(OBJECT(core));
    dsp_core_set_wait_cycles(&memory, config);
    core->config = config;
    core->time = time;
    core->cpu = teak_cpu_create(OBJECT(core), runner, &memory, errp);
    if (core->cpu == NULL) {
        object_unparent(OBJECT(core));
        return NULL;
    }

    debug_channel_init_child(&core->dbg, dbg, "TCG");
    dsp_core_load_program(core, rom->program_rom);
    dsp_core_init_data_space(core, rom->data_rom);
    dsp_time_attach_core(time, dsp_core_stop, core, &core->cpu->env.state.trace_pc);
    qdev_realize(DEVICE(core), NULL, &error_abort);
    return core;
}

static void dsp_core_unrealize(DeviceState *dev) {
    IfxDspCore *core = IFX_DSP_CORE(dev);

    address_space_destroy(&core->data_as);
    debug_channel_cleanup(&core->dbg);
}

static void dsp_core_reset(DeviceState *dev) {
    IfxDspCore *core = IFX_DSP_CORE(dev);

    teak_cpu_reset(core->cpu, core->config->program_rom_base + DSP_PROGRAM_ROM_ENTRY_OFFSET);
    qatomic_set(&core->idle, false);
    qatomic_set(&core->core_disabled, false);
    core->halted = false;
}

static size_t dsp_core_get_event_cycles(const IfxDspCore *core) {
    return MAX(dsp_time_get_cycles_until_event(core->time), (size_t) 1);
}

static void dsp_core_log_stop(IfxDspCore *core) {
    const CPUTeakState *env = &core->cpu->env;
    const TeakState *state = &env->state;
    uint8_t slot = teak_block_repeat_slot(state->bcn);

    DEBUG_LOG(&core->dbg, "native execution stopped: dsp=%s pc=%04X opcode=%04X error=%u lp=%u bcn=%u\n",
        core->config->name, env->translation_error_address, teak_program_read(env, env->translation_error_address),
        env->translation_error, state->lp, state->bcn);
    if (state->lp)
        DEBUG_LOG(&core->dbg, "active block repeat: slot=%u start=%04X end=%04X lc=%04X\n", slot,
            state->block_repeat_start[slot], state->block_repeat_end[slot], state->block_repeat_lc[slot]);
}

static bool dsp_core_wait_core_enable(IfxDspCore *core) {
    if (!qatomic_read(&core->core_disabled))
        return true;

    dsp_time_advance(core->time, 0);
    if (core->cpu->env.state.interrupt_lines == 0) {
        qatomic_set(&core->idle, true);
        return false;
    }
    qatomic_set(&core->core_disabled, false);
    return true;
}

size_t dsp_core_run(IfxDspCore *core, size_t max_cycles, bool exact, bool *deferred) {
    size_t slices = 0;
    size_t cycles = 0;

    *deferred = false;
    core->run_cycles = max_cycles;
    qatomic_set(&core->idle, false);

    while (cycles < max_cycles && !core->halted) {
        size_t event_cycles = dsp_core_get_event_cycles(core);
        size_t slice_cycles = MIN(MIN(max_cycles - cycles, (size_t) DSP_SLICE_CYCLES), event_cycles);
        uint32_t executed;

        if (!dsp_core_wait_core_enable(core))
            break;

        TeakStop stop = teak_cpu_run(core->cpu, slice_cycles, max_cycles - cycles, exact, &executed);
        cycles += executed;
        slices++;
        if (stop == TEAK_STOP_RETRY || stop == TEAK_STOP_LIMIT) {
            *deferred = true;
            break;
        }
        if (stop == TEAK_STOP_INVALID) {
            dsp_core_log_stop(core);
            core->halted = true;
            break;
        }
    }

    if (slices != 0)
        DEBUG_LOG(&core->dbg, "slices=%zu cycles=%zu run=%u idle=%u pc=%04X\n", slices, cycles, !core->halted,
            qatomic_read(&core->idle), core->cpu->env.state.pc);
    return cycles;
}

size_t dsp_core_advance_idle_until_event(IfxDspCore *core, size_t max_cycles) {
    size_t cycles = MIN(max_cycles, dsp_core_get_event_cycles(core));

    dsp_time_advance(core->time, cycles);
    return cycles;
}

void dsp_core_advance_idle(IfxDspCore *core, size_t cycles) {
    if (cycles != 0)
        dsp_time_advance(core->time, cycles);
}

bool dsp_core_is_running(const IfxDspCore *core) {
    return !core->halted;
}

bool dsp_core_is_idle(const IfxDspCore *core) {
    return qatomic_read(&core->idle);
}

uint16_t dsp_core_shared_read(IfxDspCore *core, uint16_t offset) {
    g_assert(offset < core->config->shared_size);
    return qatomic_read(&core->shared_words[offset]);
}

uint64_t dsp_core_shared_read_bytes(IfxDspCore *core, size_t offset, size_t size) {
    uint64_t value = 0;
    size_t value_shift = 0;

    g_assert(size <= sizeof(value));
    g_assert(offset + size <= core->config->shared_size * sizeof(uint16_t));

    while (size != 0) {
        size_t word_offset = offset / sizeof(uint16_t);
        size_t byte_offset = offset % sizeof(uint16_t);
        size_t bytes = MIN(size, sizeof(uint16_t) - byte_offset);
        uint16_t word = dsp_core_shared_read(core, word_offset);
        uint16_t mask = bytes == sizeof(uint16_t) ? UINT16_MAX : UINT8_MAX;

        value |= ((uint64_t) ((word >> (byte_offset * 8)) & mask) << value_shift);

        offset += bytes;
        size -= bytes;
        value_shift += bytes * 8;
    }
    return value;
}

void dsp_core_shared_write_bytes(IfxDspCore *core, size_t offset, uint64_t value, size_t size) {
    size_t value_shift = 0;

    g_assert(size <= sizeof(value));
    g_assert(offset + size <= core->config->shared_size * sizeof(uint16_t));

    while (size != 0) {
        size_t word_offset = offset / sizeof(uint16_t);
        size_t byte_offset = offset % sizeof(uint16_t);
        size_t bytes = MIN(size, sizeof(uint16_t) - byte_offset);
        uint16_t field_mask = bytes == sizeof(uint16_t) ? UINT16_MAX : UINT8_MAX;
        uint16_t mask = (field_mask << (byte_offset * 8));
        uint16_t field = (((uint16_t) (value >> value_shift) << (byte_offset * 8)) & mask);
        uint16_t *word = &core->shared_words[word_offset];
        uint16_t previous;
        uint16_t updated;

        do {
            previous = qatomic_read(word);
            updated = (previous & ~mask);
            updated |= field;
        } while (qatomic_cmpxchg(word, previous, updated) != previous);

        offset += bytes;
        size -= bytes;
        value_shift += bytes * 8;
    }
}

static void dsp_core_init(Object *obj) {
    qdev_init_gpio_in_named(DEVICE(obj), dsp_core_handle_interrupt, "INT", DSP_CORE_INTERRUPT_COUNT);
    qdev_init_gpio_in_named(DEVICE(obj), dsp_core_handle_disable, "DISABLE", 1);
    qdev_init_gpio_in_named(DEVICE(obj), dsp_core_handle_program_page, "PROGRAM_PAGE", DSP_CORE_PAGE_BITS);
    qdev_init_gpio_in_named(DEVICE(obj), dsp_core_handle_data_page, "DATA_PAGE", DSP_CORE_PAGE_BITS);
}

static void dsp_core_class_init(ObjectClass *klass, const void *_data) {
    DeviceClass *dc = DEVICE_CLASS(klass);

    dc->unrealize = dsp_core_unrealize;
    dc->user_creatable = false;
    device_class_set_legacy_reset(dc, dsp_core_reset);
}

static const TypeInfo dsp_core_info = {
    .name = TYPE_IFX_DSP_CORE,
    .parent = TYPE_DEVICE,
    .instance_size = sizeof(IfxDspCore),
    .instance_init = dsp_core_init,
    .class_init = dsp_core_class_init,
};

static void dsp_core_register_types(void) {
    type_register_static(&dsp_core_info);
}
type_init(dsp_core_register_types)
