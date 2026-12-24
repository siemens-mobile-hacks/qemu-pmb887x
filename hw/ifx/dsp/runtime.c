/* SPDX-License-Identifier: GPL-2.0-or-later */
#include "qemu/osdep.h"
#include "qemu/atomic.h"
#include "qemu/bitops.h"
#include "qemu/bswap.h"
#include "hw/ifx/dsp/peripheral/internal.h"
#include "hw/ifx/dsp/runtime.h"
#include "target/teak/cpu.h"

#define DSP_SLICE_CYCLES    4096
#define DSP_BRANCH_ALWAYS_WORD  0x4180U
#define DSP_PROGRAM_ROM_ENTRY_OFFSET    2

struct DspRuntime {
    const IfxDspConfig *config;
    DebugChannel dbg;
    const uint8_t *data_rom;
    void *device_opaque;
    void (*notify_activity)(void *opaque);
    void (*notify_comm)(void *opaque, uint16_t flags, bool set);
    int64_t (*get_time_ns)(void *opaque);
    TeakCPU *cpu;
    DspBus *bus;
    uint16_t *data;
    uint16_t *data_banks;
    const IfxDspPeripheralConfig *modulator;
    uint16_t modulator_ram_stored_bits;
    size_t active_program_bank;
    size_t active_data_bank;
    bool idle;
    bool halted;
    bool core_disabled;
    bool reschedule;
    uint32_t clock_divider;
};

static uint16_t dsp_runtime_read_u16(const uint8_t *data) {
    return (data[0] | ((uint16_t) data[1] << 8));
}

static void dsp_runtime_load_words(uint16_t *destination, const uint8_t *source, size_t words) {
    for (size_t i = 0; i < words; i++)
        qatomic_set(&destination[i], dsp_runtime_read_u16(source + i * sizeof(uint16_t)));
}

void dsp_runtime_wake(DspRuntime *runtime) {
    qatomic_set(&runtime->idle, false);
}

static void dsp_runtime_kick(DspRuntime *runtime) {
    dsp_runtime_wake(runtime);
    qatomic_set(&runtime->reschedule, true);
    teak_cpu_request_exit(runtime->cpu);
}

void dsp_runtime_request_reschedule(DspRuntime *runtime) {
    dsp_runtime_kick(runtime);
}

static void dsp_runtime_map_program_bank(DspRuntime *runtime, size_t bank) {
    const IfxDspConfig *config = runtime->config;

    if (runtime->active_program_bank == bank)
        return;

    if (bank >= config->program_bank_count) {
        DEBUG_LOG(&runtime->dbg, "unknown program ROM bank: dsp=%s bank=%zu count=%zu\n", config->name, bank, config->program_bank_count);
        return;
    }

    teak_cpu_set_program_bank(runtime->cpu, bank);
    runtime->active_program_bank = bank;
}

static const uint16_t *dsp_runtime_data_bank(const DspRuntime *runtime, size_t bank) {
    const IfxDspConfig *config = runtime->config;
    return runtime->data_banks + bank * (config->shared_base - config->data_bank_base);
}

static bool dsp_runtime_is_data_bank(const DspRuntime *runtime, uint16_t address) {
    const IfxDspConfig *config = runtime->config;
    return address >= config->data_bank_base && address < config->shared_base;
}

static uint16_t dsp_runtime_data_bank_read(const DspRuntime *runtime, uint16_t address) {
    const uint16_t *bank = dsp_runtime_data_bank(runtime, runtime->active_data_bank);
    return bank[address - runtime->config->data_bank_base];
}

static void dsp_runtime_map_data_bank(DspRuntime *runtime, size_t bank) {
    const IfxDspConfig *config = runtime->config;
    size_t bank_words = config->shared_base - config->data_bank_base;

    if (runtime->active_data_bank == bank)
        return;

    if (bank >= config->data_bank_count) {
        DEBUG_LOG(&runtime->dbg, "unknown data ROM bank: dsp=%s bank=%zu count=%zu\n", config->name, bank, config->data_bank_count);
        return;
    }

    teak_cpu_map_data_read(runtime->cpu, config->data_bank_base, bank_words, dsp_runtime_data_bank(runtime, bank));
    runtime->active_data_bank = bank;
}

static void dsp_runtime_set_page(void *opaque, uint16_t page) {
    DspRuntime *runtime = opaque;
    const IfxDspConfig *config = runtime->config;
    uint16_t program_page_mask = (config->page_field_mask << config->program_page_shift);
    uint16_t page_mask = (program_page_mask | config->page_field_mask);

    if ((page & ~page_mask) != 0)
        DEBUG_LOG(&runtime->dbg, "unknown DSP page bits: dsp=%s value=%04X unknown=%04X\n", config->name, page, (page & ~page_mask));

    dsp_runtime_map_program_bank(runtime, (page >> config->program_page_shift) & config->page_field_mask);
    dsp_runtime_map_data_bank(runtime, (page & config->page_field_mask));
}

static void dsp_runtime_set_core_disabled(void *opaque, bool disabled) {
    DspRuntime *runtime = opaque;

    qatomic_set(&runtime->core_disabled, disabled);
    if (disabled)
        teak_cpu_request_exit(runtime->cpu);
}

static void dsp_runtime_set_interrupt_lines(void *opaque, uint8_t lines) {
    DspRuntime *runtime = opaque;

    teak_cpu_set_interrupt_lines(runtime->cpu, lines);
    if (lines != 0) {
        dsp_runtime_wake(runtime);
        runtime->notify_activity(runtime->device_opaque);
    }
}

static void dsp_runtime_comm_changed(void *opaque, uint16_t flags, bool set) {
    DspRuntime *runtime = opaque;

    runtime->notify_comm(runtime->device_opaque, flags, set);
    dsp_runtime_kick(runtime);
}

static void dsp_runtime_events_changed(void *opaque) {
    DspRuntime *runtime = opaque;
    teak_cpu_request_exit(runtime->cpu);
}

static int64_t dsp_runtime_get_time_ns(void *opaque) {
    DspRuntime *runtime = opaque;
    return runtime->get_time_ns(runtime->device_opaque);
}

static bool dsp_runtime_is_mmio(const DspRuntime *runtime, uint16_t address) {
    return address >= runtime->config->mmio_base && address - runtime->config->mmio_base < runtime->config->mmio_size;
}

static void dsp_runtime_advance_cycles(void *opaque, size_t cycles) {
    DspRuntime *runtime = opaque;
    dsp_bus_advance(runtime->bus, cycles * runtime->clock_divider);
}

static uint16_t dsp_runtime_data_read(void *opaque, uint32_t address) {
    DspRuntime *runtime = opaque;
    uint16_t data_address = (uint16_t) address;

    if (dsp_runtime_is_mmio(runtime, data_address))
        return dsp_bus_read_at(runtime->bus, data_address, runtime->cpu->env.state.trace_pc);
    if (dsp_runtime_is_data_bank(runtime, data_address))
        return dsp_runtime_data_bank_read(runtime, data_address);
    if (data_address >= runtime->config->shared_base)
        return qatomic_read(&runtime->data[data_address]);
    return runtime->data[data_address];
}

static void dsp_runtime_data_write(void *opaque, uint32_t address, uint16_t value) {
    DspRuntime *runtime = opaque;
    uint16_t data_address = (uint16_t) address;

    if (dsp_runtime_is_mmio(runtime, data_address)) {
        dsp_bus_write_at(runtime->bus, data_address, value, runtime->cpu->env.state.trace_pc);
        return;
    }
    if (runtime->modulator != NULL &&
        (uint16_t) (data_address - runtime->modulator->ram_base) < runtime->modulator->ram_size)
        value &= runtime->modulator_ram_stored_bits;
    if (data_address >= runtime->config->shared_base) {
        uint16_t offset = data_address - runtime->config->shared_base;
        qatomic_set(&runtime->data[data_address], value);
        DEBUG_LOG(&runtime->dbg, "shared write: address=%04X offset=%04X value=%04X pc=%05X\n", data_address,
            offset, value, runtime->cpu->env.state.trace_pc);
        return;
    }

    if (data_address < runtime->config->data_rom_base)
        runtime->data[data_address] = value;
}

static uint16_t dsp_runtime_bus_data_read(void *opaque, uint16_t address) {
    DspRuntime *runtime = opaque;
    if (dsp_runtime_is_data_bank(runtime, address))
        return dsp_runtime_data_bank_read(runtime, address);
    return qatomic_read(&runtime->data[address]);
}

static void dsp_runtime_bus_data_write(void *opaque, uint16_t address, uint16_t value) {
    DspRuntime *runtime = opaque;
    qatomic_set(&runtime->data[address], value);
}

static uint16_t dsp_runtime_external_read(void *opaque, uint32_t index) {
    DspRuntime *runtime = opaque;
    return dsp_bus_external_read(runtime->bus, index);
}

static void dsp_runtime_external_write(void *opaque, uint32_t index, uint16_t value) {
    DspRuntime *runtime = opaque;
    dsp_bus_external_write(runtime->bus, index, value);
}

static void dsp_runtime_map_data(DspRuntime *runtime) {
    const IfxDspConfig *config = runtime->config;
    uint32_t high_base = config->mmio_base + config->mmio_size;
    uint32_t high_words = IFX_DSP_ADDRESS_SPACE_WORDS - high_base;

    teak_cpu_map_data_read(runtime->cpu, 0, config->shared_base, runtime->data);
    teak_cpu_map_data_read(runtime->cpu, high_base, high_words, runtime->data + high_base);
    teak_cpu_map_data_write(runtime->cpu, 0, config->data_rom_base, runtime->data);
    teak_cpu_map_data_write(runtime->cpu, high_base, high_words, runtime->data + high_base);
}

static void dsp_runtime_load_program(DspRuntime *runtime, const uint8_t *program_rom) {
    const IfxDspConfig *config = runtime->config;
    size_t fixed_words = config->program_bank_base - config->program_rom_base;
    size_t bank_words = IFX_DSP_ADDRESS_SPACE_WORDS - config->program_bank_base;
    size_t rom_words = fixed_words + config->program_bank_count * bank_words;
    uint8_t *program = runtime->cpu->env.program;

    /* P:0000 is the reset vector (TeakLite 4.41, 3.6.1); hardware holds a br to the ROM entry. */
    stw_le_p(program, DSP_BRANCH_ALWAYS_WORD);
    stw_le_p(program + sizeof(uint16_t), config->program_rom_base + DSP_PROGRAM_ROM_ENTRY_OFFSET);
    memcpy(program + config->program_rom_base * sizeof(uint16_t), program_rom, rom_words * sizeof(uint16_t));
}

DspRuntime *dsp_runtime_create(
    Object *parent,
    CPUState *runner,
    const IfxDspConfig *config,
    const uint8_t *program_rom,
    const uint8_t *data_rom,
    void *device_opaque,
    void (*notify_activity)(void *opaque),
    void (*notify_comm)(void *opaque, uint16_t flags, bool set),
    int64_t (*get_time_ns)(void *opaque),
    uint32_t (*ssc_transfer)(void *opaque, uint32_t value),
    const DspPorts *ports,
    const DebugChannel *dbg,
    Error **errp
) {
    DspRuntime *runtime;
    TeakMemory memory;
    DspHost host;
    size_t fixed_data_words = config->data_bank_base - config->data_rom_base;
    size_t data_bank_words = config->shared_base - config->data_bank_base;

    runtime = g_new0(DspRuntime, 1);
    debug_channel_init_child(&runtime->dbg, dbg, "TCG");
    runtime->config = config;
    runtime->data_rom = data_rom;
    runtime->device_opaque = device_opaque;
    runtime->notify_activity = notify_activity;
    runtime->notify_comm = notify_comm;
    runtime->get_time_ns = get_time_ns;
    runtime->data = g_new0(uint16_t, IFX_DSP_ADDRESS_SPACE_WORDS);
    runtime->data_banks = g_new(uint16_t, config->data_bank_count * data_bank_words);
    for (size_t bank = 0; bank < config->data_bank_count; bank++) {
        const uint8_t *bank_data = data_rom + (fixed_data_words + bank * data_bank_words) * sizeof(uint16_t);

        dsp_runtime_load_words(runtime->data_banks + bank * data_bank_words, bank_data, data_bank_words);
    }
    runtime->active_program_bank = SIZE_MAX;
    runtime->active_data_bank = SIZE_MAX;
    runtime->clock_divider = 1;
    for (size_t i = 0; i < config->peripheral_count; i++) {
        if (config->peripherals[i].type == IFX_DSP_PERIPHERAL_MODULATOR)
            runtime->modulator = &config->peripherals[i];
    }
    runtime->modulator_ram_stored_bits = modulator_ram_stored_bits(config->hardware_version);

    memory = (TeakMemory) {
        .program_rom_base = config->program_rom_base,
        .program_bank_base = config->program_bank_base,
        .program_bank_count = config->program_bank_count,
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

    runtime->cpu = teak_cpu_create(parent, runner, &memory, errp);
    if (runtime->cpu == NULL) {
        dsp_runtime_destroy(runtime);
        return NULL;
    }
    dsp_runtime_load_program(runtime, program_rom);
    dsp_runtime_map_data(runtime);

    host = (DspHost) {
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

    dsp_runtime_reset(runtime);
    return runtime;
}

void dsp_runtime_set_clock_hz(DspRuntime *runtime, uint32_t frequency_hz) {
    dsp_bus_set_clock_hz(runtime->bus, frequency_hz);
}

void dsp_runtime_set_ms_clock_hz(DspRuntime *runtime, uint32_t frequency_hz) {
    dsp_bus_set_ms_clock_hz(runtime->bus, frequency_hz);
}

void dsp_runtime_destroy(DspRuntime *runtime) {
    if (runtime == NULL)
        return;

    if (runtime->bus != NULL)
        dsp_bus_destroy(runtime->bus);
    g_free(runtime->data_banks);
    g_free(runtime->data);
    debug_channel_cleanup(&runtime->dbg);
    g_free(runtime);
}

void dsp_runtime_reset(DspRuntime *runtime) {
    const IfxDspConfig *config = runtime->config;
    size_t data_fixed_words = config->data_bank_base - config->data_rom_base;

    dsp_runtime_load_words(runtime->data + config->data_rom_base, runtime->data_rom, data_fixed_words);

    dsp_bus_reset(runtime->bus);
    teak_cpu_reset(runtime->cpu, config->program_rom_base + DSP_PROGRAM_ROM_ENTRY_OFFSET);

    qatomic_set(&runtime->reschedule, false);
    qatomic_set(&runtime->idle, false);
    qatomic_set(&runtime->core_disabled, false);
    runtime->halted = false;
}

static size_t dsp_runtime_get_event_cycles(const DspRuntime *runtime) {
    return MAX(dsp_bus_get_cycles_until_event(runtime->bus) / runtime->clock_divider, (size_t) 1);
}

static void dsp_runtime_log_stop(DspRuntime *runtime) {
    const CPUTeakState *env = &runtime->cpu->env;
    const TeakState *state = &env->state;
    uint8_t slot = teak_block_repeat_slot(state->bcn);

    DEBUG_LOG(&runtime->dbg, "native execution stopped: dsp=%s pc=%04X opcode=%04X error=%u lp=%u bcn=%u\n",
        runtime->config->name, env->translation_error_address, teak_program_read(env, env->translation_error_address),
        env->translation_error, state->lp, state->bcn);
    if (state->lp)
        DEBUG_LOG(&runtime->dbg, "active block repeat: slot=%u start=%04X end=%04X lc=%04X\n", slot,
            state->block_repeat_start[slot], state->block_repeat_end[slot], state->block_repeat_lc[slot]);
}

static bool dsp_runtime_wait_core_enable(DspRuntime *runtime) {
    if (!qatomic_read(&runtime->core_disabled))
        return true;

    dsp_bus_advance(runtime->bus, 0);
    if (dsp_bus_get_irq_lines(runtime->bus) == 0) {
        qatomic_set(&runtime->idle, true);
        return false;
    }
    qatomic_set(&runtime->core_disabled, false);
    return true;
}

size_t dsp_runtime_run(DspRuntime *runtime, size_t max_cycles, bool *deferred) {
    size_t slices = 0;
    size_t cycles = 0;

    *deferred = false;
    qatomic_set(&runtime->idle, false);

    while (cycles < max_cycles && !runtime->halted) {
        size_t event_cycles = dsp_runtime_get_event_cycles(runtime);
        size_t slice_cycles = MIN(MIN(max_cycles - cycles, (size_t) DSP_SLICE_CYCLES), event_cycles);
        uint32_t executed;

        if (!dsp_runtime_wait_core_enable(runtime))
            break;

        TeakStop stop = teak_cpu_run(runtime->cpu, slice_cycles, &executed);
        cycles += executed;
        slices++;
        if (stop == TEAK_STOP_RETRY) {
            *deferred = true;
            break;
        }
        if (stop == TEAK_STOP_INVALID) {
            dsp_runtime_log_stop(runtime);
            runtime->halted = true;
            break;
        }
        if (qatomic_xchg(&runtime->reschedule, false))
            break;
    }

    if (slices != 0)
        DEBUG_LOG(&runtime->dbg, "slices=%zu cycles=%zu run=%u idle=%u pc=%04X\n", slices, cycles, !runtime->halted,
            qatomic_read(&runtime->idle), runtime->cpu->env.state.pc);
    return cycles;
}

size_t dsp_runtime_advance_idle_until_event(DspRuntime *runtime, size_t max_cycles) {
    size_t cycles = MIN(max_cycles, dsp_runtime_get_event_cycles(runtime));

    dsp_bus_advance_idle(runtime->bus, cycles * runtime->clock_divider);
    return cycles;
}

void dsp_runtime_advance_idle(DspRuntime *runtime, size_t cycles) {
    if (cycles != 0)
        dsp_bus_advance_idle(runtime->bus, cycles * runtime->clock_divider);
}

void dsp_runtime_set_clock_divider(DspRuntime *runtime, uint32_t divider) {
    g_assert(divider != 0);
    runtime->clock_divider = divider;
}

void dsp_runtime_update_time(DspRuntime *runtime) {
    dsp_bus_update_time(runtime->bus);
}

bool dsp_runtime_is_running(const DspRuntime *runtime) {
    return !runtime->halted;
}

bool dsp_runtime_is_idle(const DspRuntime *runtime) {
    return qatomic_read(&runtime->idle);
}

bool dsp_runtime_needs_core_catchup(const DspRuntime *runtime) {
    return dsp_bus_needs_core_catchup(runtime->bus);
}

uint16_t dsp_runtime_shared_read(DspRuntime *runtime, uint16_t offset) {
    g_assert(offset < runtime->config->shared_size);
    return qatomic_read(&runtime->data[runtime->config->shared_base + offset]);
}

void dsp_runtime_shared_write(DspRuntime *runtime, uint16_t offset, uint16_t value) {
    g_assert(offset < runtime->config->shared_size);
    qatomic_set(&runtime->data[runtime->config->shared_base + offset], value);
}

uint64_t dsp_runtime_shared_read_bytes(DspRuntime *runtime, size_t offset, size_t size) {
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

void dsp_runtime_shared_write_bytes(DspRuntime *runtime, size_t offset, uint64_t value, size_t size) {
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

void dsp_runtime_set_request(DspRuntime *runtime, size_t index, bool level) {
    if (!level)
        return;

    dsp_bus_set_request(runtime->bus, index, level);
    dsp_runtime_wake(runtime);
}

void dsp_runtime_set_input(DspRuntime *runtime, size_t index, bool level) {
    dsp_bus_set_input(runtime->bus, index, level);
}

void dsp_runtime_set_iq_bus(DspRuntime *runtime, IQBus *iq_bus) {
    dsp_bus_set_iq_bus(runtime->bus, iq_bus);
}

void dsp_runtime_commit_transmit(DspRuntime *runtime, int64_t idle_until_ns) {
    dsp_bus_commit_transmit(runtime->bus, idle_until_ns);
}

void dsp_runtime_set_gsm_signal(
    DspRuntime *runtime,
    IfxDspGsmSignal signal,
    bool level,
    int64_t timestamp_ns
) {
    dsp_bus_set_gsm_signal(runtime->bus, signal, level, timestamp_ns);

    dsp_runtime_wake(runtime);
    runtime->notify_activity(runtime->device_opaque);
}

uint16_t dsp_runtime_get_outputs(DspRuntime *runtime) {
    return dsp_bus_get_outputs(runtime->bus);
}

uint32_t dsp_runtime_get_pc(const DspRuntime *runtime) {
    return runtime->cpu->env.state.pc;
}

uint16_t dsp_runtime_take_output_events(DspRuntime *runtime) {
    return dsp_bus_take_output_events(runtime->bus);
}

uint16_t dsp_runtime_get_comm(DspRuntime *runtime) {
    return dsp_bus_get_comm(runtime->bus);
}

void dsp_runtime_set_comm(DspRuntime *runtime, uint16_t value) {
    dsp_bus_set_comm(runtime->bus, value);

    dsp_runtime_wake(runtime);
}

void dsp_runtime_clear_comm(DspRuntime *runtime, uint16_t value) {
    dsp_bus_clear_comm(runtime->bus, value);

    dsp_runtime_wake(runtime);
}

uint16_t dsp_runtime_take_comm_clear(DspRuntime *runtime) {
    return dsp_bus_take_comm_clear(runtime->bus);
}

uint16_t dsp_runtime_take_mcu_irqs(DspRuntime *runtime) {
    return dsp_bus_take_mcu_irqs(runtime->bus);
}

uint16_t dsp_runtime_get_mcu_semaphores(DspRuntime *runtime) {
    return dsp_bus_get_mcu_semaphores(runtime->bus);
}

void dsp_runtime_request_mcu_semaphores(DspRuntime *runtime, uint16_t value) {
    dsp_bus_request_mcu_semaphores(runtime->bus, value);

    dsp_runtime_wake(runtime);
}

void dsp_runtime_release_mcu_semaphores(DspRuntime *runtime, uint16_t value) {
    dsp_bus_release_mcu_semaphores(runtime->bus, value);

    dsp_runtime_wake(runtime);
}
