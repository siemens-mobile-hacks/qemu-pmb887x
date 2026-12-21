#include "qemu/osdep.h"
#include "qemu/atomic.h"
#include "qemu/bitops.h"
#include "hw/arm/pmb887x/dsp/peripheral/internal.h"
#include "hw/arm/pmb887x/dsp/tcg.h"
#include "hw/arm/pmb887x/dsp/runtime.h"

#define DSP_SLICE_CYCLES    4096
#define DSP_RESET_VECTOR_WORDS  2
#define DSP_BRANCH_ALWAYS_WORD  0x4180U
#define DSP_PROGRAM_ROM_ENTRY_OFFSET    2

struct dsp_runtime_t {
    const pmb887x_dsp_config_t *config;
    DebugChannel dbg;
    const uint8_t *program_rom;
    const uint8_t *data_rom;
    void *device_opaque;
    void (*notify_activity)(void *opaque);
    void (*notify_comm)(void *opaque, uint16_t flags, bool set);
    int64_t (*get_time_ns)(void *opaque);
    teak_tcg_core_t core;
    dsp_bus_t *bus;
    uint16_t *program;
    uint16_t *data;
    uint16_t *data_banks;
    const pmb887x_dsp_peripheral_config_t *modulator;
    uint16_t modulator_ram_stored_bits;
    size_t active_program_bank;
    size_t active_data_bank;
    uint32_t program_generation;
    bool idle;
    bool halted;
    bool core_disabled;
    bool pram_cache_active;
    bool program_dirty;
    bool program_warming;
    bool mutable_program_started;
    bool program_start;
    bool reschedule;
    uint32_t program_start_pc;
    uint32_t clock_divider;
};

static uint16_t dsp_runtime_read_u16(const uint8_t *data) {
    return (data[0] | ((uint16_t) data[1] << 8));
}

static void dsp_runtime_load_words(uint16_t *destination, const uint8_t *source, size_t words) {
    for (size_t i = 0; i < words; i++)
        qatomic_set(&destination[i], dsp_runtime_read_u16(source + i * sizeof(uint16_t)));
}

void dsp_runtime_wake(dsp_runtime_t *runtime) {
    qatomic_set(&runtime->idle, false);
}

static void dsp_runtime_kick(dsp_runtime_t *runtime) {
    dsp_runtime_wake(runtime);
    qatomic_set(&runtime->reschedule, true);
    teak_tcg_request_exit(&runtime->core);
}

void dsp_runtime_request_reschedule(dsp_runtime_t *runtime) {
    dsp_runtime_kick(runtime);
}

static void dsp_runtime_update_program_context(dsp_runtime_t *runtime) {
    uint32_t bank = runtime->active_program_bank == SIZE_MAX ? 0 : runtime->active_program_bank;
    teak_tcg_set_program_context(&runtime->core,
        runtime->program_generation * runtime->config->program_bank_count + bank);
}

static void dsp_runtime_map_program_bank(dsp_runtime_t *runtime, size_t bank) {
    const pmb887x_dsp_config_t *config = runtime->config;

    if (runtime->active_program_bank == bank)
        return;

    if (bank >= config->program_bank_count) {
        DEBUG_LOG(&runtime->dbg, "unknown program ROM bank: cpu=%s bank=%zu count=%zu\n", config->name, bank, config->program_bank_count);
        return;
    }

    teak_tcg_request_exit(&runtime->core);
    runtime->active_program_bank = bank;
    dsp_runtime_update_program_context(runtime);
}

static const uint16_t *dsp_runtime_data_bank(const dsp_runtime_t *runtime, size_t bank) {
    const pmb887x_dsp_config_t *config = runtime->config;
    return runtime->data_banks + bank * (config->shared_base - config->data_bank_base);
}

static bool dsp_runtime_is_data_bank(const dsp_runtime_t *runtime, uint16_t address) {
    const pmb887x_dsp_config_t *config = runtime->config;
    return address >= config->data_bank_base && address < config->shared_base;
}

static uint16_t dsp_runtime_data_bank_read(const dsp_runtime_t *runtime, uint16_t address) {
    const uint16_t *bank = dsp_runtime_data_bank(runtime, runtime->active_data_bank);
    return bank[address - runtime->config->data_bank_base];
}

static void dsp_runtime_map_data_bank(dsp_runtime_t *runtime, size_t bank) {
    const pmb887x_dsp_config_t *config = runtime->config;
    size_t bank_words = config->shared_base - config->data_bank_base;

    if (runtime->active_data_bank == bank)
        return;

    if (bank >= config->data_bank_count) {
        DEBUG_LOG(&runtime->dbg, "unknown data ROM bank: cpu=%s bank=%zu count=%zu\n", config->name, bank, config->data_bank_count);
        return;
    }

    teak_data_map_read(&runtime->core, config->data_bank_base, bank_words, dsp_runtime_data_bank(runtime, bank));
    runtime->active_data_bank = bank;
}

static void dsp_runtime_set_page(void *opaque, uint16_t page) {
    dsp_runtime_t *runtime = opaque;
    const pmb887x_dsp_config_t *config = runtime->config;
    uint16_t program_page_mask = (config->page_field_mask << config->program_page_shift);
    uint16_t page_mask = (program_page_mask | config->page_field_mask);

    if ((page & ~page_mask) != 0)
        DEBUG_LOG(&runtime->dbg, "unknown DSP page bits: cpu=%s value=%04X unknown=%04X\n", config->name, page, (page & ~page_mask));

    dsp_runtime_map_program_bank(runtime, (page >> config->program_page_shift) & config->page_field_mask);
    dsp_runtime_map_data_bank(runtime, (page & config->page_field_mask));
}

static void dsp_runtime_set_core_disabled(void *opaque, bool disabled) {
    dsp_runtime_t *runtime = opaque;

    qatomic_set(&runtime->core_disabled, disabled);
    if (disabled)
        teak_tcg_request_exit(&runtime->core);
}

static void dsp_runtime_set_interrupt_lines(void *opaque, uint8_t lines) {
    dsp_runtime_t *runtime = opaque;

    teak_tcg_update_irq_lines(&runtime->core, lines);
    if (lines != 0) {
        dsp_runtime_wake(runtime);
        runtime->notify_activity(runtime->device_opaque);
    }
}

static void dsp_runtime_comm_changed(void *opaque, uint16_t flags, bool set) {
    dsp_runtime_t *runtime = opaque;

    runtime->notify_comm(runtime->device_opaque, flags, set);
    dsp_runtime_kick(runtime);
}

static void dsp_runtime_events_changed(void *opaque) {
    dsp_runtime_t *runtime = opaque;
    teak_tcg_request_exit(&runtime->core);
}

static int64_t dsp_runtime_get_time_ns(void *opaque) {
    dsp_runtime_t *runtime = opaque;
    return runtime->get_time_ns(runtime->device_opaque);
}

static uint16_t dsp_runtime_program_read(void *opaque, uint32_t address) {
    dsp_runtime_t *runtime = opaque;
    const pmb887x_dsp_config_t *config = runtime->config;

    if (address >= PMB887X_DSP_ADDRESS_SPACE_WORDS) {
        DEBUG_LOG(&runtime->dbg, "program read outside address space: address=%05X pc=%05X\n", address, runtime->core.state.pc);
        return UINT16_MAX;
    }
    if (address >= config->program_bank_base) {
        size_t fixed_words = config->program_bank_base - config->program_rom_base;
        size_t bank_words = PMB887X_DSP_ADDRESS_SPACE_WORDS - config->program_bank_base;
        size_t bank_offset = fixed_words + runtime->active_program_bank * bank_words;

        return dsp_runtime_read_u16(runtime->program_rom +
            (bank_offset + address - config->program_bank_base) * sizeof(uint16_t));
    }
    return qatomic_read(&runtime->program[address]);
}

static void dsp_runtime_program_write(void *opaque, uint32_t address, uint16_t value) {
    dsp_runtime_t *runtime = opaque;

    if (address >= PMB887X_DSP_ADDRESS_SPACE_WORDS) {
        DEBUG_LOG(&runtime->dbg, "program write outside address space: address=%05X value=%04X pc=%05X\n",
            address, value, runtime->core.state.pc);
        return;
    }
    if (address < DSP_RESET_VECTOR_WORDS)
        return;
    if (address >= runtime->config->program_rom_base)
        return;
    if (qatomic_read(&runtime->program[address]) == value)
        return;

    if (!qatomic_read(&runtime->program_warming))
        qatomic_set(&runtime->program_dirty, true);
    qatomic_set(&runtime->program[address], value);
    if (!qatomic_read(&runtime->pram_cache_active)) {
        runtime->program_generation++;
        dsp_runtime_update_program_context(runtime);
    }
    teak_tcg_request_exit(&runtime->core);
}

static bool dsp_runtime_program_should_invalidate(void *opaque, uint32_t address) {
    dsp_runtime_t *runtime = opaque;
    return address < runtime->config->program_rom_base && qatomic_read(&runtime->pram_cache_active);
}

static bool dsp_runtime_is_mmio(const dsp_runtime_t *runtime, uint16_t address) {
    return address >= runtime->config->mmio_base && address - runtime->config->mmio_base < runtime->config->mmio_size;
}

static void dsp_runtime_advance_cycles(void *opaque, size_t cycles) {
    dsp_runtime_t *runtime = opaque;
    dsp_bus_advance(runtime->bus, cycles * runtime->clock_divider);
}

static uint16_t dsp_runtime_data_read(void *opaque, uint32_t address) {
    dsp_runtime_t *runtime = opaque;
    uint16_t data_address = (uint16_t) address;

    if (dsp_runtime_is_mmio(runtime, data_address))
        return dsp_bus_read_at(runtime->bus, data_address, runtime->core.state.trace_pc);
    if (dsp_runtime_is_data_bank(runtime, data_address))
        return dsp_runtime_data_bank_read(runtime, data_address);
    if (data_address >= runtime->config->shared_base)
        return qatomic_read(&runtime->data[data_address]);
    return runtime->data[data_address];
}

static void dsp_runtime_data_write(void *opaque, uint32_t address, uint16_t value) {
    dsp_runtime_t *runtime = opaque;
    uint16_t data_address = (uint16_t) address;

    if (dsp_runtime_is_mmio(runtime, data_address)) {
        dsp_bus_write_at(runtime->bus, data_address, value, runtime->core.state.trace_pc);
        return;
    }
    if (runtime->modulator != NULL &&
        (uint16_t) (data_address - runtime->modulator->ram_base) < runtime->modulator->ram_size)
        value &= runtime->modulator_ram_stored_bits;
    if (data_address >= runtime->config->shared_base) {
        uint16_t offset = data_address - runtime->config->shared_base;
        qatomic_set(&runtime->data[data_address], value);
        DEBUG_LOG(&runtime->dbg, "shared write: address=%04X offset=%04X value=%04X pc=%05X\n", data_address,
            offset, value, runtime->core.state.trace_pc);
        return;
    }

    if (data_address < runtime->config->data_rom_base)
        runtime->data[data_address] = value;
}

static uint16_t dsp_runtime_bus_data_read(void *opaque, uint16_t address) {
    dsp_runtime_t *runtime = opaque;
    if (dsp_runtime_is_data_bank(runtime, address))
        return dsp_runtime_data_bank_read(runtime, address);
    return qatomic_read(&runtime->data[address]);
}

static void dsp_runtime_bus_data_write(void *opaque, uint16_t address, uint16_t value) {
    dsp_runtime_t *runtime = opaque;
    qatomic_set(&runtime->data[address], value);
}

static uint16_t dsp_runtime_external_read(void *opaque, uint32_t index) {
    dsp_runtime_t *runtime = opaque;
    return dsp_bus_external_read(runtime->bus, index);
}

static void dsp_runtime_external_write(void *opaque, uint32_t index, uint16_t value) {
    dsp_runtime_t *runtime = opaque;
    dsp_bus_external_write(runtime->bus, index, value);
}

static void dsp_runtime_map_data(dsp_runtime_t *runtime) {
    const pmb887x_dsp_config_t *config = runtime->config;
    uint32_t high_base = config->mmio_base + config->mmio_size;
    uint32_t high_words = PMB887X_DSP_ADDRESS_SPACE_WORDS - high_base;

    teak_data_map_read(&runtime->core, 0, config->shared_base, runtime->data);
    teak_data_map_read(&runtime->core, high_base, high_words, runtime->data + high_base);
    teak_data_map_write(&runtime->core, 0, config->data_rom_base, runtime->data);
    teak_data_map_write(&runtime->core, high_base, high_words, runtime->data + high_base);
}

dsp_runtime_t *dsp_runtime_create(
    const pmb887x_dsp_config_t *config,
    const uint8_t *program_rom,
    const uint8_t *data_rom,
    void *device_opaque,
    void (*notify_activity)(void *opaque),
    void (*notify_comm)(void *opaque, uint16_t flags, bool set),
    int64_t (*get_time_ns)(void *opaque),
    uint32_t (*ssc_transfer)(void *opaque, uint32_t value),
    const dsp_ports_t *ports,
    const DebugChannel *dbg
) {
    dsp_runtime_t *runtime;
    teak_memory_t memory;
    dsp_host_t host;
    size_t fixed_data_words = config->data_bank_base - config->data_rom_base;
    size_t data_bank_words = config->shared_base - config->data_bank_base;

    runtime = g_new0(dsp_runtime_t, 1);
    debug_channel_init_child(&runtime->dbg, dbg, "TCG");
    runtime->config = config;
    runtime->program_rom = program_rom;
    runtime->data_rom = data_rom;
    runtime->device_opaque = device_opaque;
    runtime->notify_activity = notify_activity;
    runtime->notify_comm = notify_comm;
    runtime->get_time_ns = get_time_ns;
    runtime->program = g_new0(uint16_t, PMB887X_DSP_ADDRESS_SPACE_WORDS);
    runtime->data = g_new0(uint16_t, PMB887X_DSP_ADDRESS_SPACE_WORDS);
    runtime->data_banks = g_new(uint16_t, config->data_bank_count * data_bank_words);
    for (size_t bank = 0; bank < config->data_bank_count; bank++) {
        const uint8_t *bank_data = data_rom + (fixed_data_words + bank * data_bank_words) * sizeof(uint16_t);

        dsp_runtime_load_words(runtime->data_banks + bank * data_bank_words, bank_data, data_bank_words);
    }
    runtime->active_program_bank = SIZE_MAX;
    runtime->active_data_bank = SIZE_MAX;
    runtime->clock_divider = 1;
    for (size_t i = 0; i < config->peripheral_count; i++) {
        if (config->peripherals[i].type == PMB887X_DSP_PERIPHERAL_MODULATOR)
            runtime->modulator = &config->peripherals[i];
    }
    runtime->modulator_ram_stored_bits = modulator_ram_stored_bits(config->hardware_version);

    host = (dsp_host_t) {
        .opaque = runtime,
        .ssc_opaque = device_opaque,
        .set_page = dsp_runtime_set_page,
        .set_core_disabled = dsp_runtime_set_core_disabled,
        .set_interrupt_lines = dsp_runtime_set_interrupt_lines,
        .comm_changed = dsp_runtime_comm_changed,
        .events_changed = dsp_runtime_events_changed,
        .get_time_ns = dsp_runtime_get_time_ns,
        .data_read = dsp_runtime_bus_data_read,
        .data_write = dsp_runtime_bus_data_write,
        .ssc_transfer = ssc_transfer,
    };
    runtime->bus = dsp_bus_create(config, &host, ports, dbg);

    memory = (teak_memory_t) {
        .program = {
            .opaque = runtime,
            .read = dsp_runtime_program_read,
            .write = dsp_runtime_program_write,
            .should_invalidate = dsp_runtime_program_should_invalidate,
        },
        .data = {
            .opaque = runtime,
            .read = dsp_runtime_data_read,
            .write = dsp_runtime_data_write,
        },
        .external = {
            .opaque = runtime,
            .read = dsp_runtime_external_read,
            .write = dsp_runtime_external_write,
        },
        .cycle_opaque = runtime,
        .advance_cycles = dsp_runtime_advance_cycles,
        .cycle_sensitive_base = config->mmio_base,
        .cycle_sensitive_size = config->mmio_size,
        .wait_state_base = config->shared_base,
        .wait_state_size = config->shared_size,
        .wait_state_cycles = 2,
        .y_space_base = config->y_space_base,
    };

    teak_tcg_init(&runtime->core, &memory);
    dsp_runtime_map_data(runtime);
    dsp_runtime_reset(runtime);
    return runtime;
}

void dsp_runtime_set_clock_hz(dsp_runtime_t *runtime, uint32_t frequency_hz) {
    dsp_bus_set_clock_hz(runtime->bus, frequency_hz);
}

void dsp_runtime_set_ms_clock_hz(dsp_runtime_t *runtime, uint32_t frequency_hz) {
    dsp_bus_set_ms_clock_hz(runtime->bus, frequency_hz);
}

void dsp_runtime_destroy(dsp_runtime_t *runtime) {
    if (runtime == NULL)
        return;

    dsp_bus_destroy(runtime->bus);
    g_free(runtime->data_banks);
    g_free(runtime->data);
    g_free(runtime->program);
    debug_channel_cleanup(&runtime->dbg);
    g_free(runtime);
}

void dsp_runtime_reset(dsp_runtime_t *runtime) {
    const pmb887x_dsp_config_t *config = runtime->config;
    size_t program_fixed_words = config->program_bank_base - config->program_rom_base;
    size_t data_fixed_words = config->data_bank_base - config->data_rom_base;
    uint16_t rom_entry = config->program_rom_base + DSP_PROGRAM_ROM_ENTRY_OFFSET;

    dsp_runtime_load_words(runtime->program + config->program_rom_base, runtime->program_rom, program_fixed_words);
    dsp_runtime_load_words(runtime->data + config->data_rom_base, runtime->data_rom, data_fixed_words);
    /* P:0000 is the reset vector (TeakLite 4.41, 3.6.1); hardware holds a br to the ROM entry and ignores writes. */
    qatomic_set(&runtime->program[0], DSP_BRANCH_ALWAYS_WORD);
    qatomic_set(&runtime->program[1], rom_entry);

    dsp_bus_reset(runtime->bus);
    teak_tcg_reset(&runtime->core, rom_entry);
    runtime->program_generation++;
    dsp_runtime_update_program_context(runtime);

    if (qatomic_xchg(&runtime->program_warming, false))
        qatomic_set(&runtime->program_dirty, true);
    qatomic_set(&runtime->mutable_program_started, false);
    qatomic_set(&runtime->program_start, false);
    qatomic_set(&runtime->reschedule, false);
    qatomic_set(&runtime->idle, false);
    qatomic_set(&runtime->core_disabled, false);
    runtime->halted = false;
}

static size_t dsp_runtime_get_event_cycles(const dsp_runtime_t *runtime) {
    return MAX(dsp_bus_get_cycles_until_event(runtime->bus) / runtime->clock_divider, (size_t) 1);
}

size_t dsp_runtime_run(dsp_runtime_t *runtime, size_t max_cycles, bool *deferred) {
    uint64_t cache_compiles = runtime->core.cache_compiles;
    uint64_t cache_decoded_hits = runtime->core.cache_decoded_hits;
    uint64_t cache_fast_hits = runtime->core.cache_fast_hits;
    uint64_t jit_entries = runtime->core.jit_entries;
    uint64_t chain_links = runtime->core.chain_links;
    uint64_t chain_interrupts = runtime->core.chain_interrupts;
    uint64_t chain_exit_stops = runtime->core.chain_exit_stops;
    uint64_t chain_budget_stops = runtime->core.chain_budget_stops;
    uint64_t chain_cache_stops = runtime->core.chain_cache_stops;
    size_t slices = 0;
    size_t cycles = 0;

    *deferred = false;
    runtime->core.chain_exit_pc = 0;
    qatomic_set(&runtime->idle, false);

    while (cycles < max_cycles && !runtime->halted) {
        uint8_t block_repeat_level;
        uint32_t block_pc;
        size_t remaining_cycles = max_cycles - cycles;
        size_t event_cycles = dsp_runtime_get_event_cycles(runtime);
        size_t slice_cycles = MIN(MIN(remaining_cycles, (size_t) DSP_SLICE_CYCLES), event_cycles);
        bool mutable_program = runtime->core.state.pc < runtime->config->program_rom_base;
        bool new_program_lifecycle = !qatomic_read(&runtime->mutable_program_started);
        bool program_changed = qatomic_read(&runtime->program_dirty);
        bool first_mutable_execution = mutable_program && (new_program_lifecycle || program_changed);

        if (first_mutable_execution) {
            qatomic_set(&runtime->program_start_pc, runtime->core.state.pc);
            qatomic_set(&runtime->program_start, true);
            qatomic_set(&runtime->program_dirty, false);
            qatomic_set(&runtime->program_warming, true);
            qatomic_set(&runtime->mutable_program_started, true);
            qatomic_set(&runtime->pram_cache_active, true);

            size_t precompiled = teak_tcg_precompile_entry(&runtime->core, runtime->core.state.pc);
            DEBUG_LOG(&runtime->dbg, "cold program precompile: pc=%05X blocks=%zu\n", runtime->core.state.pc, precompiled);
        }

        if (qatomic_read(&runtime->core_disabled)) {
            uint8_t active_lines;

            dsp_bus_advance(runtime->bus, 0);
            active_lines = dsp_bus_get_irq_lines(runtime->bus);
            if (active_lines == 0) {
                qatomic_set(&runtime->idle, true);
                break;
            }
            qatomic_set(&runtime->core_disabled, false);
        }

        qatomic_xchg(&runtime->core.state.interrupt_request, 0);
        teak_tcg_service_interrupt(&runtime->core);
        block_pc = runtime->core.state.pc;
        block_repeat_level = runtime->core.state.bcn;
        runtime->core.state.exit_reason = TEAK_EXIT_NONE;
        if (!teak_tcg_execute_slice(&runtime->core, slice_cycles)) {
            if (runtime->core.translation_error == TEAK_TRANSLATION_ERROR_RETRY) {
                *deferred = true;
                break;
            }

            teak_insn_t instruction;
            uint32_t pc = runtime->core.translation_error_address;
            uint16_t word = teak_program_read(&runtime->core, pc);
            bool decoded = teak_decode(&runtime->core, pc, &instruction);

            DEBUG_LOG(&runtime->dbg, "native execution stopped: cpu=%s pc=%05X opcode=%04X op=%u decoded=%u error=%u lp=%u bcn=%u\n",
                runtime->config->name, pc, word, instruction.opcode, decoded, runtime->core.translation_error,
                runtime->core.state.lp, runtime->core.state.bcn);
            if (runtime->core.state.lp) {
                uint8_t slot = teak_block_repeat_slot(runtime->core.state.bcn);
                DEBUG_LOG(&runtime->dbg, "active block repeat: slot=%u start=%04X end=%04X lc=%04X\n", slot,
                    runtime->core.state.block_repeat_start[slot], runtime->core.state.block_repeat_end[slot],
                    runtime->core.state.block_repeat_lc[slot]);
            }
            runtime->halted = true;
            break;
        }

        cycles += runtime->core.last_block_cycles;
        slices++;
        if (qatomic_xchg(&runtime->reschedule, false))
            break;

        if (runtime->core.state.bcn != block_repeat_level)
            DEBUG_LOG(&runtime->dbg, "block repeat nesting: pc=%05X next=%05X bcn=%u->%u lp=%u\n", block_pc,
                runtime->core.state.pc, block_repeat_level, runtime->core.state.bcn, runtime->core.state.lp);
    }

    if (slices != 0) {
        DEBUG_LOG(&runtime->dbg, "slices=%zu jit=%"PRIu64" cycles=%zu run=%u idle=%u pc=%04X\n", slices,
            runtime->core.jit_entries - jit_entries, cycles, !runtime->halted, qatomic_read(&runtime->idle),
            runtime->core.state.pc);
        DEBUG_LOG(&runtime->dbg, "cache=%"PRIu64"/%"PRIu64" compile=%"PRIu64" chain=%"PRIu64" irq=%"PRIu64
            " stop=%"PRIu64"/%"PRIu64"/%"PRIu64" exit_pc=%04X\n",
            runtime->core.cache_fast_hits - cache_fast_hits,
            runtime->core.cache_decoded_hits - cache_decoded_hits,
            runtime->core.cache_compiles - cache_compiles, runtime->core.chain_links - chain_links,
            runtime->core.chain_interrupts - chain_interrupts,
            runtime->core.chain_exit_stops - chain_exit_stops,
            runtime->core.chain_budget_stops - chain_budget_stops,
            runtime->core.chain_cache_stops - chain_cache_stops, runtime->core.chain_exit_pc);
    }
    return cycles;
}

size_t dsp_runtime_advance_idle_until_event(dsp_runtime_t *runtime, size_t max_cycles) {
    size_t cycles = MIN(max_cycles, dsp_runtime_get_event_cycles(runtime));

    dsp_bus_advance_idle(runtime->bus, cycles * runtime->clock_divider);
    return cycles;
}

void dsp_runtime_advance_idle(dsp_runtime_t *runtime, size_t cycles) {
    if (cycles != 0)
        dsp_bus_advance_idle(runtime->bus, cycles * runtime->clock_divider);
}

void dsp_runtime_set_clock_divider(dsp_runtime_t *runtime, uint32_t divider) {
    g_assert(divider != 0);
    runtime->clock_divider = divider;
}

void dsp_runtime_update_time(dsp_runtime_t *runtime) {
    dsp_bus_update_time(runtime->bus);
}

bool dsp_runtime_is_running(const dsp_runtime_t *runtime) {
    return !runtime->halted;
}

bool dsp_runtime_is_idle(const dsp_runtime_t *runtime) {
    return qatomic_read(&runtime->idle);
}

bool dsp_runtime_needs_core_catchup(const dsp_runtime_t *runtime) {
    return dsp_bus_needs_core_catchup(runtime->bus);
}

bool dsp_runtime_take_program_start(dsp_runtime_t *runtime, uint32_t *pc) {
    if (!qatomic_xchg(&runtime->program_start, false))
        return false;

    *pc = qatomic_read(&runtime->program_start_pc);
    return true;
}

bool dsp_runtime_is_program_warming(const dsp_runtime_t *runtime) {
    return qatomic_read(&runtime->program_warming);
}

void dsp_runtime_finish_program_warmup(dsp_runtime_t *runtime) {
    qatomic_set(&runtime->program_warming, false);
    qatomic_set(&runtime->program_start, false);
}

uint16_t dsp_runtime_shared_read(dsp_runtime_t *runtime, uint16_t offset) {
    g_assert(offset < runtime->config->shared_size);
    return qatomic_read(&runtime->data[runtime->config->shared_base + offset]);
}

void dsp_runtime_shared_write(dsp_runtime_t *runtime, uint16_t offset, uint16_t value) {
    g_assert(offset < runtime->config->shared_size);
    qatomic_set(&runtime->data[runtime->config->shared_base + offset], value);
}

uint64_t dsp_runtime_shared_read_bytes(dsp_runtime_t *runtime, size_t offset, size_t size) {
    uint64_t value = 0;
    size_t value_shift = 0;

    g_assert(size <= sizeof(value));
    g_assert(offset + size <= runtime->config->shared_size * sizeof(uint16_t));

    while (size != 0) {
        size_t word_offset = offset / sizeof(uint16_t);
        size_t byte_offset = offset % sizeof(uint16_t);
        size_t bytes = MIN(size, sizeof(uint16_t) - byte_offset);
        uint16_t word = dsp_runtime_shared_read(runtime, word_offset);
        uint16_t mask = bytes == sizeof(uint16_t) ? UINT16_MAX : UINT8_MAX;

        value |= ((uint64_t) ((word >> (byte_offset * 8)) & mask) << value_shift);

        offset += bytes;
        size -= bytes;
        value_shift += bytes * 8;
    }
    return value;
}

void dsp_runtime_shared_write_bytes(dsp_runtime_t *runtime, size_t offset, uint64_t value, size_t size) {
    size_t value_shift = 0;

    g_assert(size <= sizeof(value));
    g_assert(offset + size <= runtime->config->shared_size * sizeof(uint16_t));

    while (size != 0) {
        size_t word_offset = offset / sizeof(uint16_t);
        size_t byte_offset = offset % sizeof(uint16_t);
        size_t bytes = MIN(size, sizeof(uint16_t) - byte_offset);
        uint16_t field_mask = bytes == sizeof(uint16_t) ? UINT16_MAX : UINT8_MAX;
        uint16_t mask = (field_mask << (byte_offset * 8));
        uint16_t field = (((uint16_t) (value >> value_shift) << (byte_offset * 8)) & mask);
        uint16_t *word = &runtime->data[runtime->config->shared_base + word_offset];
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

void dsp_runtime_set_request(dsp_runtime_t *runtime, size_t index, bool level) {
    if (!level)
        return;

    dsp_bus_set_request(runtime->bus, index, level);
    dsp_runtime_wake(runtime);
}

void dsp_runtime_set_input(dsp_runtime_t *runtime, size_t index, bool level) {
    dsp_bus_set_input(runtime->bus, index, level);
}

void dsp_runtime_set_iq_bus(dsp_runtime_t *runtime, IQBus *iq_bus) {
    dsp_bus_set_iq_bus(runtime->bus, iq_bus);
}

void dsp_runtime_commit_transmit(dsp_runtime_t *runtime, int64_t idle_until_ns) {
    dsp_bus_commit_transmit(runtime->bus, idle_until_ns);
}

void dsp_runtime_set_gsm_signal(
    dsp_runtime_t *runtime,
    pmb887x_dsp_gsm_signal_t signal,
    bool level,
    int64_t timestamp_ns
) {
    dsp_bus_set_gsm_signal(runtime->bus, signal, level, timestamp_ns);

    dsp_runtime_wake(runtime);
    runtime->notify_activity(runtime->device_opaque);
}

uint16_t dsp_runtime_get_outputs(dsp_runtime_t *runtime) {
    return dsp_bus_get_outputs(runtime->bus);
}

uint32_t dsp_runtime_get_pc(const dsp_runtime_t *runtime) {
    return qatomic_read(&runtime->core.state.pc);
}

uint64_t dsp_runtime_get_cache_compiles(const dsp_runtime_t *runtime) {
    return qatomic_read(&runtime->core.cache_compiles);
}

uint16_t dsp_runtime_take_output_events(dsp_runtime_t *runtime) {
    return dsp_bus_take_output_events(runtime->bus);
}

uint16_t dsp_runtime_get_comm(dsp_runtime_t *runtime) {
    return dsp_bus_get_comm(runtime->bus);
}

void dsp_runtime_set_comm(dsp_runtime_t *runtime, uint16_t value) {
    dsp_bus_set_comm(runtime->bus, value);

    dsp_runtime_wake(runtime);
}

void dsp_runtime_clear_comm(dsp_runtime_t *runtime, uint16_t value) {
    dsp_bus_clear_comm(runtime->bus, value);

    dsp_runtime_wake(runtime);
}

uint16_t dsp_runtime_take_comm_clear(dsp_runtime_t *runtime) {
    return dsp_bus_take_comm_clear(runtime->bus);
}

uint16_t dsp_runtime_take_mcu_irqs(dsp_runtime_t *runtime) {
    return dsp_bus_take_mcu_irqs(runtime->bus);
}

uint16_t dsp_runtime_get_mcu_semaphores(dsp_runtime_t *runtime) {
    return dsp_bus_get_mcu_semaphores(runtime->bus);
}

void dsp_runtime_request_mcu_semaphores(dsp_runtime_t *runtime, uint16_t value) {
    dsp_bus_request_mcu_semaphores(runtime->bus, value);

    dsp_runtime_wake(runtime);
}

void dsp_runtime_release_mcu_semaphores(dsp_runtime_t *runtime, uint16_t value) {
    dsp_bus_release_mcu_semaphores(runtime->bus, value);

    dsp_runtime_wake(runtime);
}
