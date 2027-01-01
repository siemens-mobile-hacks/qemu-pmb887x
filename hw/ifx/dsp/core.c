/* SPDX-License-Identifier: GPL-2.0-or-later */
#include "qemu/osdep.h"
#include "qemu/atomic.h"
#include "qemu/bitops.h"
#include "qemu/bswap.h"
#include "hw/core/irq.h"
#include "hw/ifx/dsp/peripheral/internal.h"
#include "hw/ifx/dsp/core.h"
#include "target/teak/cpu.h"

#define DSP_SLICE_CYCLES    4096
#define DSP_BRANCH_ALWAYS_WORD  0x4180U
#define DSP_PROGRAM_ROM_ENTRY_OFFSET    2
#define DSP_MAX_NARROW_RAM_COUNT    2
#define DSP_CORE_INTERRUPT_COUNT    3
#define DSP_WORD_BITS   16

typedef struct DspNarrowRam DspNarrowRam;

/* A RAM of a peripheral that stores only some bits of a word. */
struct DspNarrowRam {
    uint16_t base;
    uint16_t size;
    uint16_t stored_bits;
};

struct IfxDspCore {
    const IfxDspConfig *config;
    DebugChannel dbg;
    const uint8_t *data_rom;
    void *device_opaque;
    void (*notify_activity)(void *opaque);
    void (*notify_comm)(void *opaque, uint16_t flags, bool set);
    TeakCPU *cpu;
    DspBus *bus;
    DeviceState *mcs;
    uint16_t *data;
    uint16_t *data_banks;
    DspNarrowRam narrow_rams[DSP_MAX_NARROW_RAM_COUNT];
    size_t narrow_ram_count;
    size_t active_program_bank;
    size_t active_data_bank;
    bool idle;
    bool halted;
    bool core_disabled;
    bool reschedule;
    uint32_t clock_divider;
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

static void dsp_core_kick(IfxDspCore *core) {
    dsp_core_wake(core);
    qatomic_set(&core->reschedule, true);
    teak_cpu_request_exit(core->cpu);
}

void dsp_core_request_reschedule(IfxDspCore *core) {
    dsp_core_kick(core);
}

static void dsp_core_map_program_bank(IfxDspCore *core, size_t bank) {
    const IfxDspConfig *config = core->config;

    if (core->active_program_bank == bank)
        return;

    if (bank >= config->program_bank_count) {
        DEBUG_LOG(&core->dbg, "unknown program ROM bank: dsp=%s bank=%zu count=%zu\n", config->name, bank, config->program_bank_count);
        return;
    }

    teak_cpu_set_program_bank(core->cpu, bank);
    core->active_program_bank = bank;
}

static const uint16_t *dsp_core_data_bank(const IfxDspCore *core, size_t bank) {
    const IfxDspConfig *config = core->config;
    return core->data_banks + bank * config->data_bank_size;
}

static bool dsp_core_is_data_bank(const IfxDspCore *core, uint16_t address) {
    const IfxDspConfig *config = core->config;
    return address >= config->data_bank_base && address - config->data_bank_base < config->data_bank_size;
}

static uint16_t dsp_core_data_bank_read(const IfxDspCore *core, uint16_t address) {
    const uint16_t *bank = dsp_core_data_bank(core, core->active_data_bank);
    return bank[address - core->config->data_bank_base];
}

static void dsp_core_map_data_bank(IfxDspCore *core, size_t bank) {
    const IfxDspConfig *config = core->config;

    if (core->active_data_bank == bank)
        return;

    if (bank >= config->data_bank_count) {
        DEBUG_LOG(&core->dbg, "unknown data ROM bank: dsp=%s bank=%zu count=%zu\n", config->name, bank, config->data_bank_count);
        return;
    }

    teak_cpu_map_data_read(core->cpu, config->data_bank_base, config->data_bank_size,
        dsp_core_data_bank(core, bank));
    core->active_data_bank = bank;
}

void dsp_core_set_page(IfxDspCore *core, uint16_t page) {
    const IfxDspConfig *config = core->config;
    uint16_t program_page_mask = (config->page_field_mask << config->program_page_shift);
    uint16_t page_mask = (program_page_mask | config->page_field_mask);

    if ((page & ~page_mask) != 0)
        DEBUG_LOG(&core->dbg, "unknown DSP page bits: dsp=%s value=%04X unknown=%04X\n", config->name, page, (page & ~page_mask));

    dsp_core_map_program_bank(core, (page >> config->program_page_shift) & config->page_field_mask);
    dsp_core_map_data_bank(core, (page & config->page_field_mask));
}

void dsp_core_set_core_disabled(IfxDspCore *core, bool disabled) {
    qatomic_set(&core->core_disabled, disabled);
    if (disabled)
        teak_cpu_request_exit(core->cpu);
}

static void dsp_core_handle_interrupt(void *opaque, int line, int level) {
    IfxDspCore *core = opaque;

    teak_cpu_set_interrupt_lines(core->cpu, deposit32(core->cpu->env.state.interrupt_lines, line, 1, level));
    if (level) {
        dsp_core_wake(core);
        core->notify_activity(core->device_opaque);
    }
}

void dsp_core_notify_comm(IfxDspCore *core, uint16_t flags, bool set) {
    core->notify_comm(core->device_opaque, flags, set);
    dsp_core_kick(core);
}

void dsp_core_request_exit(IfxDspCore *core) {
    teak_cpu_request_exit(core->cpu);
}

uint32_t dsp_core_get_trace_pc(const IfxDspCore *core) {
    return core->cpu->env.state.trace_pc;
}

static bool dsp_core_is_mmio(const IfxDspCore *core, uint16_t address) {
    return address >= core->config->mmio_base && address - core->config->mmio_base < core->config->mmio_size;
}

static void dsp_core_advance_cycles(void *opaque, size_t cycles) {
    IfxDspCore *core = opaque;
    dsp_bus_advance(core->bus, cycles * core->clock_divider);
}

static uint16_t dsp_core_data_read(void *opaque, uint32_t address) {
    IfxDspCore *core = opaque;
    uint16_t data_address = (uint16_t) address;

    if (dsp_core_is_mmio(core, data_address))
        return dsp_bus_read(core->bus, data_address);
    if (dsp_core_is_data_bank(core, data_address))
        return dsp_core_data_bank_read(core, data_address);
    if (data_address >= core->config->shared_base)
        return qatomic_read(&core->data[data_address]);
    return core->data[data_address];
}

static void dsp_core_data_write(void *opaque, uint32_t address, uint16_t value) {
    IfxDspCore *core = opaque;
    uint16_t data_address = (uint16_t) address;

    if (dsp_core_is_mmio(core, data_address)) {
        dsp_bus_write(core->bus, data_address, value);
        return;
    }
    for (size_t i = 0; i < core->narrow_ram_count; i++) {
        const DspNarrowRam *ram = &core->narrow_rams[i];

        if ((uint16_t) (data_address - ram->base) < ram->size)
            value &= ram->stored_bits;
    }
    if (data_address >= core->config->shared_base) {
        uint16_t offset = data_address - core->config->shared_base;
        qatomic_set(&core->data[data_address], value);
        DEBUG_LOG(&core->dbg, "shared write: address=%04X offset=%04X value=%04X pc=%05X\n", data_address,
            offset, value, core->cpu->env.state.trace_pc);
        return;
    }

    if (data_address < core->config->data_rom_base)
        core->data[data_address] = value;
}

uint16_t dsp_core_ram_read(IfxDspCore *core, uint16_t address) {
    if (dsp_core_is_data_bank(core, address))
        return dsp_core_data_bank_read(core, address);
    return qatomic_read(&core->data[address]);
}

void dsp_core_ram_write(IfxDspCore *core, uint16_t address, uint16_t value) {
    qatomic_set(&core->data[address], value);
}

static uint16_t dsp_core_external_read(void *opaque, uint32_t index) {
    IfxDspCore *core = opaque;
    return dsp_bus_external_read(core->bus, index);
}

static void dsp_core_external_write(void *opaque, uint32_t index, uint16_t value) {
    IfxDspCore *core = opaque;
    dsp_bus_external_write(core->bus, index, value);
}

static void dsp_core_map_data(IfxDspCore *core) {
    const IfxDspConfig *config = core->config;
    uint32_t high_base = config->mmio_base + config->mmio_size;
    uint32_t high_words = IFX_DSP_ADDRESS_SPACE_WORDS - high_base;

    teak_cpu_map_data_read(core->cpu, 0, config->shared_base, core->data);
    teak_cpu_map_data_read(core->cpu, high_base, high_words, core->data + high_base);
    teak_cpu_map_data_write(core->cpu, 0, config->data_rom_base, core->data);
    teak_cpu_map_data_write(core->cpu, high_base, high_words, core->data + high_base);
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

static void dsp_core_find_narrow_rams(IfxDspCore *core) {
    const IfxDspConfig *config = core->config;

    for (size_t i = 0; i < config->peripheral_count; i++) {
        const IfxDspPeripheralConfig *peripheral = &config->peripherals[i];

        if (peripheral->ram_size == 0 || peripheral->ram_bits == DSP_WORD_BITS)
            continue;
        g_assert(core->narrow_ram_count < ARRAY_SIZE(core->narrow_rams));
        core->narrow_rams[core->narrow_ram_count++] = (DspNarrowRam) {
            .base = peripheral->ram_base,
            .size = peripheral->ram_size,
            .stored_bits = MAKE_64BIT_MASK(0, peripheral->ram_bits),
        };
    }
}

IfxDspCore *dsp_core_create(
    Object *parent,
    CPUState *runner,
    const IfxDspConfig *config,
    const uint8_t *program_rom,
    const uint8_t *data_rom,
    void *device_opaque,
    void (*notify_activity)(void *opaque),
    void (*notify_comm)(void *opaque, uint16_t flags, bool set),
    IfxDspExt *ext,
    const DebugChannel *dbg,
    Error **errp
) {
    IfxDspCore *core;
    TeakMemory memory;
    size_t fixed_data_words = config->data_bank_base - config->data_rom_base;
    size_t data_bank_words = config->data_bank_size;

    core = g_new0(IfxDspCore, 1);
    debug_channel_init_child(&core->dbg, dbg, "TCG");
    core->config = config;
    core->data_rom = data_rom;
    core->device_opaque = device_opaque;
    core->notify_activity = notify_activity;
    core->notify_comm = notify_comm;
    core->data = g_new0(uint16_t, IFX_DSP_ADDRESS_SPACE_WORDS);
    core->data_banks = g_new(uint16_t, config->data_bank_count * data_bank_words);
    for (size_t bank = 0; bank < config->data_bank_count; bank++) {
        const uint8_t *bank_data = data_rom + (fixed_data_words + bank * data_bank_words) * sizeof(uint16_t);

        dsp_core_load_words(core->data_banks + bank * data_bank_words, bank_data, data_bank_words);
    }
    core->active_program_bank = SIZE_MAX;
    core->active_data_bank = SIZE_MAX;
    core->clock_divider = 1;
    dsp_core_find_narrow_rams(core);

    memory = (TeakMemory) {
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
    dsp_core_set_wait_cycles(&memory, config);

    core->cpu = teak_cpu_create(parent, runner, &memory, errp);
    if (core->cpu == NULL) {
        dsp_core_destroy(core);
        return NULL;
    }
    dsp_core_load_program(core, program_rom);
    dsp_core_map_data(core);

    qdev_init_gpio_in_named_with_opaque(DEVICE(core->cpu), dsp_core_handle_interrupt, core, "INT",
        DSP_CORE_INTERRUPT_COUNT);
    core->bus = dsp_bus_create(config, parent, core, ext, DEVICE(core->cpu), dbg);
    core->mcs = dsp_bus_get_device(core->bus, "MCS");
    g_assert(core->mcs != NULL);

    dsp_core_reset(core);
    return core;
}

void dsp_core_set_position(IfxDspCore *core, int64_t position_ns) {
    dsp_bus_set_position(core->bus, position_ns);
}

void dsp_core_set_clocks(IfxDspCore *core, const DspClocks *clocks, int64_t position_ns) {
    dsp_bus_set_clocks(core->bus, clocks, position_ns);
}

void dsp_core_destroy(IfxDspCore *core) {
    if (core == NULL)
        return;

    if (core->bus != NULL)
        dsp_bus_destroy(core->bus);
    g_free(core->data_banks);
    g_free(core->data);
    debug_channel_cleanup(&core->dbg);
    g_free(core);
}

void dsp_core_reset(IfxDspCore *core) {
    const IfxDspConfig *config = core->config;
    size_t data_fixed_words = config->data_bank_base - config->data_rom_base;

    dsp_core_load_words(core->data + config->data_rom_base, core->data_rom, data_fixed_words);

    dsp_bus_reset(core->bus);
    teak_cpu_reset(core->cpu, config->program_rom_base + DSP_PROGRAM_ROM_ENTRY_OFFSET);

    qatomic_set(&core->reschedule, false);
    qatomic_set(&core->idle, false);
    qatomic_set(&core->core_disabled, false);
    core->halted = false;
}

static size_t dsp_core_get_event_cycles(const IfxDspCore *core) {
    return MAX(dsp_bus_get_cycles_until_event(core->bus) / core->clock_divider, (size_t) 1);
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

    dsp_bus_advance(core->bus, 0);
    if (core->cpu->env.state.interrupt_lines == 0) {
        qatomic_set(&core->idle, true);
        return false;
    }
    qatomic_set(&core->core_disabled, false);
    return true;
}

size_t dsp_core_run(IfxDspCore *core, size_t max_cycles, bool *deferred) {
    size_t slices = 0;
    size_t cycles = 0;

    *deferred = false;
    qatomic_set(&core->idle, false);

    while (cycles < max_cycles && !core->halted) {
        size_t event_cycles = dsp_core_get_event_cycles(core);
        size_t slice_cycles = MIN(MIN(max_cycles - cycles, (size_t) DSP_SLICE_CYCLES), event_cycles);
        uint32_t executed;

        if (!dsp_core_wait_core_enable(core))
            break;

        TeakStop stop = teak_cpu_run(core->cpu, slice_cycles, &executed);
        cycles += executed;
        slices++;
        if (stop == TEAK_STOP_RETRY) {
            *deferred = true;
            break;
        }
        if (stop == TEAK_STOP_INVALID) {
            dsp_core_log_stop(core);
            core->halted = true;
            break;
        }
        if (qatomic_xchg(&core->reschedule, false))
            break;
    }

    if (slices != 0)
        DEBUG_LOG(&core->dbg, "slices=%zu cycles=%zu run=%u idle=%u pc=%04X\n", slices, cycles, !core->halted,
            qatomic_read(&core->idle), core->cpu->env.state.pc);
    return cycles;
}

size_t dsp_core_advance_idle_until_event(IfxDspCore *core, size_t max_cycles) {
    size_t cycles = MIN(max_cycles, dsp_core_get_event_cycles(core));

    dsp_bus_advance(core->bus, cycles * core->clock_divider);
    return cycles;
}

void dsp_core_advance_idle(IfxDspCore *core, size_t cycles) {
    if (cycles != 0)
        dsp_bus_advance(core->bus, cycles * core->clock_divider);
}

void dsp_core_set_clock_divider(IfxDspCore *core, uint32_t divider) {
    g_assert(divider != 0);
    core->clock_divider = divider;
}

bool dsp_core_is_running(const IfxDspCore *core) {
    return !core->halted;
}

bool dsp_core_is_idle(const IfxDspCore *core) {
    return qatomic_read(&core->idle);
}

bool dsp_core_needs_core_catchup(const IfxDspCore *core) {
    return dsp_bus_needs_core_catchup(core->bus);
}

uint16_t dsp_core_shared_read(IfxDspCore *core, uint16_t offset) {
    g_assert(offset < core->config->shared_size);
    return qatomic_read(&core->data[core->config->shared_base + offset]);
}

void dsp_core_shared_write(IfxDspCore *core, uint16_t offset, uint16_t value) {
    g_assert(offset < core->config->shared_size);
    qatomic_set(&core->data[core->config->shared_base + offset], value);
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
        uint16_t *word = &core->data[core->config->shared_base + word_offset];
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

void dsp_core_commit(IfxDspCore *core, int64_t idle_until_ns) {
    dsp_bus_commit(core->bus, idle_until_ns);
}

uint32_t dsp_core_get_pc(const IfxDspCore *core) {
    return core->cpu->env.state.pc;
}

uint16_t dsp_core_get_comm(IfxDspCore *core) {
    return mcs_get_flags(core->mcs);
}

void dsp_core_set_comm(IfxDspCore *core, uint16_t value) {
    mcs_set_flags(core->mcs, value);

    dsp_core_wake(core);
}

void dsp_core_clear_comm(IfxDspCore *core, uint16_t value) {
    mcs_clear_flags(core->mcs, value);

    dsp_core_wake(core);
}

uint16_t dsp_core_take_comm_clear(IfxDspCore *core) {
    return mcs_take_clear(core->mcs);
}

uint16_t dsp_core_get_mcu_semaphores(IfxDspCore *core) {
    return mcs_get_mcu_semaphore_status(core->mcs);
}

void dsp_core_request_mcu_semaphores(IfxDspCore *core, uint16_t value) {
    mcs_request_mcu_semaphores(core->mcs, value);

    dsp_core_wake(core);
}

void dsp_core_release_mcu_semaphores(IfxDspCore *core, uint16_t value) {
    mcs_release_mcu_semaphores(core->mcs, value);

    dsp_core_wake(core);
}
