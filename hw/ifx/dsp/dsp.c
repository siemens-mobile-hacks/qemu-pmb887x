/* SPDX-License-Identifier: GPL-2.0-or-later */
#include "qemu/osdep.h"
#include "hw/core/sysbus.h"
#include "system/memory.h"
#include "hw/core/cpu.h"
#include "qapi/error.h"
#include "qemu/timer.h"
#include "hw/core/qdev-properties.h"
#include "hw/core/qdev-clock.h"
#include "hw/audio/audio-input.h"
#include "hw/audio/audio-line.h"
#include "hw/audio/i2s.h"
#include "hw/ssi/ssi.h"
#include "system/runstate.h"
#include "system/debug-channel.h"

#include "hw/ifx/dsp/runtime.h"

#include "regs.h"
#include "dsp-rom.h"
#include "hw/ifx/dsp.h"
#include "hw/ifx/dsp/config.h"
#include "hw/ifx/dsp/peripheral/internal.h"
#include "hw/ifx/mod.h"
#include "hw/gsm/iq-bus.h"

#define DSP_BOOT_DATA_OFFSET    2
#define DSP_RUNTIME_PIPE_OFFSET 5
#define DSP_RUNTIME_PIPE_STRIDE 0x1C
#define DSP_OUTPUT_COUNT    3
#define DSP_SYNC_PERIOD_NS  (100 * SCALE_US)
#define DSP_RESET_START_CYCLES  512
#define DSP_RUN_CYCLES      16384
OBJECT_DECLARE_SIMPLE_TYPE(IfxDsp, IFX_DSP)

#define DSP_ID_BASE 0xF022C000

enum {
    DSP_BOOT_PLOAD,
    DSP_BOOT_DLOAD,
    DSP_BOOT_BRANCH,
    DSP_BOOT_PREAD,
    DSP_BOOT_DREAD,
};

typedef struct DspEvents DspEvents;

struct DspEvents {
    uint16_t interrupts;
    uint16_t output_events;
    uint16_t outputs;
};

struct IfxDsp {
    SysBusDevice parent_obj;
    MemoryRegion mmio;
    MemoryRegion regs;
    MemoryRegion ram;
    DebugChannel dbg;
    uint32_t module_id;
    uint32_t rom_version;
    uint16_t default_rom_version;
    uint16_t hardware_version;
    const IfxDspConfig *config;
    bool trace_boot_mode;
    IfxClc clc;
    DspRuntime *runtime;
    CPUState *cpu;
    QEMUTimer *sync_timer;
    VMChangeStateEntry *vmstate;
    uint64_t pending_cycles;
    uint64_t cycle_debt;
    uint64_t cycle_remainder;
    int64_t sync_time_ns;
    int64_t sync_deadline_ns;
    int64_t transmit_until_ns;
    uint32_t clock_hz;
    uint16_t comm_status;
    uint16_t comm_pending;
    Clock *gsm_clock;
    Clock *ms_clock;
    bool vm_running;
    bool comm_transition_pending;
    bool sync_queued;
    bool syncing;
    uint16_t mcu_events;
    qemu_irq *mcu_event_irqs;
    qemu_irq mcu_interrupts[IFX_DSP_MCU_INT_COUNT];
    qemu_irq outputs[DSP_OUTPUT_COUNT];
    qemu_irq i2s1_outputs[IFX_DSP_I2S_OUTPUT_COUNT];
    qemu_irq i2s2_outputs[IFX_DSP_I2S_OUTPUT_COUNT];
    qemu_irq active_output;
    DspI2sPort i2s1;
    DspI2sPort i2s2;
    IQBus *iq_rx_bus;
    AudioLineBus *afe_ep_bus;
    AudioLineBus *afe_eppa_bus;
    AudioInputBus *afe_mic1_bus;
    AudioInputBus *afe_mic2_bus;
    SSIBus *ssc_bus;
};

static void dsp_clock_update(void *opaque);

static bool dsp_mcu_interface_is_enabled(IfxDsp *p) {
    return ifx_clc_is_enabled(&p->clc) && ifx_clc_get_rmc(&p->clc) != 0;
}

static void dsp_update_active_output(IfxDsp *p) {
    bool active = dsp_runtime_is_running(p->runtime) && !dsp_runtime_is_idle(p->runtime);

    qemu_set_irq(p->active_output, active);
}

static void dsp_schedule_sync(IfxDsp *p);

/* The MCU sees the interrupts of a slice after it, together with the state they announce. */
static void dsp_latch_mcu_event(void *opaque, int id, int level) {
    IfxDsp *p = opaque;

    if (level)
        p->mcu_events |= BIT(id);
}

static void dsp_take_events(IfxDsp *p, DspEvents *events) {
    events->interrupts = p->mcu_events;
    p->mcu_events = 0;
    events->output_events = dsp_runtime_take_output_events(p->runtime);
    events->outputs = dsp_runtime_get_outputs(p->runtime);
}

static void dsp_publish_events(IfxDsp *p, const DspEvents *events) {
    uint16_t interrupts = (events->interrupts & MAKE_64BIT_MASK(0, IFX_DSP_MCU_INT_COUNT));

    for (size_t i = 0; i < ARRAY_SIZE(p->mcu_interrupts); i++)
        if ((interrupts & BIT(i)) != 0)
            qemu_irq_pulse(p->mcu_interrupts[i]);

    for (size_t i = 0; i < ARRAY_SIZE(p->outputs); i++)
        if ((events->output_events & BIT(i)) != 0)
            qemu_set_irq(p->outputs[i], (events->outputs & BIT(i)) != 0);
}

static void dsp_account_time(IfxDsp *p) {
    int64_t now = qemu_clock_get_ns(QEMU_CLOCK_VIRTUAL);
    uint64_t elapsed = MAX(now - p->sync_time_ns, 0);
    uint64_t scaled_cycles = elapsed * p->clock_hz + p->cycle_remainder;
    uint64_t elapsed_cycles = scaled_cycles / NANOSECONDS_PER_SECOND;

    p->sync_time_ns = now;
    if (p->cycle_debt >= elapsed_cycles) {
        p->cycle_debt -= elapsed_cycles;
    } else {
        p->pending_cycles += elapsed_cycles - p->cycle_debt;
        p->cycle_debt = 0;
    }
    p->cycle_remainder = scaled_cycles % NANOSECONDS_PER_SECOND;
}

static int64_t dsp_get_position_ns(IfxDsp *p) {
    int64_t now = qemu_clock_get_ns(QEMU_CLOCK_VIRTUAL);

    if (p->clock_hz == 0)
        return now;
    return now - muldiv64(p->pending_cycles, NANOSECONDS_PER_SECOND, p->clock_hz) +
        muldiv64(p->cycle_debt, NANOSECONDS_PER_SECOND, p->clock_hz);
}

static void dsp_sync(IfxDsp *p) {
    DspEvents events = {};

    dsp_account_time(p);
    if (!p->vm_running || p->clock_hz == 0)
        return;

    size_t remaining_cycles = p->pending_cycles;
    size_t peripheral_cycles = 0;

    p->pending_cycles = 0;
    /*
     * Account every elapsed cycle in peripherals, but do not let a
     * polling program monopolize the main loop while catching up.
     * The core gets a complete maximum-frequency sync slice. Independent
     * peripherals can advance in bulk without making it carry their backlog.
     */
    bool core_catchup = dsp_runtime_needs_core_catchup(p->runtime);

    if (remaining_cycles > DSP_RUN_CYCLES) {
        if (core_catchup) {
            p->pending_cycles += remaining_cycles - DSP_RUN_CYCLES;
        } else {
            peripheral_cycles = remaining_cycles - DSP_RUN_CYCLES;
        }
        remaining_cycles = DSP_RUN_CYCLES;
    }
    if (peripheral_cycles != 0)
        dsp_runtime_advance_idle(p->runtime, peripheral_cycles);
    p->syncing = true;
    while (remaining_cycles != 0 && dsp_runtime_is_running(p->runtime)) {
        if (dsp_runtime_is_idle(p->runtime)) {
            remaining_cycles -= dsp_runtime_advance_idle_until_event(p->runtime, remaining_cycles);
            continue;
        }

        bool deferred;
        size_t executed = dsp_runtime_run(p->runtime, remaining_cycles, &deferred);

        if (executed > remaining_cycles) {
            p->cycle_debt += executed - remaining_cycles;
            remaining_cycles = 0;
        } else {
            remaining_cycles -= executed;
        }
        if (executed == 0 && !deferred && dsp_runtime_is_idle(p->runtime))
            continue;
        if (executed == 0 || deferred || p->comm_transition_pending) {
            p->pending_cycles += remaining_cycles;
            remaining_cycles = 0;
            break;
        }
    }
    dsp_runtime_advance_idle(p->runtime, remaining_cycles);
    p->syncing = false;
    dsp_runtime_commit_transmit(p->runtime, p->transmit_until_ns);

    p->comm_status = dsp_runtime_get_comm(p->runtime);
    dsp_update_active_output(p);
    dsp_take_events(p, &events);
    dsp_publish_events(p, &events);
}

static void dsp_sync_on_cpu(CPUState *_cpu, run_on_cpu_data data) {
    IfxDsp *p = data.host_ptr;

    p->sync_queued = false;
    if (!p->comm_transition_pending)
        dsp_sync(p);
}

static void dsp_schedule_sync(IfxDsp *p) {
    if (!p->vm_running || p->clock_hz == 0 || p->syncing || p->sync_queued)
        return;

    p->sync_queued = true;
    async_run_on_cpu(p->cpu, dsp_sync_on_cpu, RUN_ON_CPU_HOST_PTR(p));
}

static void dsp_sync_access(IfxDsp *p) {
    if (current_cpu == p->cpu) {
        dsp_sync(p);
    } else {
        dsp_schedule_sync(p);
    }
}

static void dsp_sync_ram_access(IfxDsp *p) {
    p->comm_transition_pending = false;
    dsp_account_time(p);
    if (p->pending_cycles != 0)
        dsp_sync_access(p);
}

static void dsp_arm_sync_timer(IfxDsp *p) {
    p->sync_deadline_ns = qemu_clock_get_ns(QEMU_CLOCK_VIRTUAL) + DSP_SYNC_PERIOD_NS;
    timer_mod(p->sync_timer, p->sync_deadline_ns);
}

static void dsp_sync_timer(void *opaque) {
    IfxDsp *p = opaque;

    /*
     * Timers run in deadline order, so every TPU event before this deadline,
     * including a CODON edge that starts the modulator, has been applied.
     */
    p->transmit_until_ns = p->sync_deadline_ns;
    p->comm_transition_pending = false;
    dsp_sync_access(p);
    if (p->vm_running && p->clock_hz != 0)
        dsp_arm_sync_timer(p);
}

static void dsp_update_timer(IfxDsp *p) {
    if (p->vm_running && p->clock_hz != 0) {
        dsp_arm_sync_timer(p);
    } else {
        timer_del(p->sync_timer);
    }
}

static void dsp_clock_update(void *opaque) {
    IfxDsp *p = opaque;
    uint32_t clock_hz = ifx_clc_get_input_hz(&p->clc);

    if (!dsp_mcu_interface_is_enabled(p) && dsp_runtime_is_idle(p->runtime))
        clock_hz = 0;
    if (clock_hz != p->clock_hz) {
        p->comm_transition_pending = false;
        dsp_sync(p);
    }
    p->clock_hz = clock_hz;
    dsp_runtime_set_clock_hz(p->runtime, p->clock_hz, dsp_get_position_ns(p));
    dsp_runtime_set_clock_divider(p->runtime, 1);
    dsp_update_active_output(p);
    dsp_update_timer(p);
    dsp_schedule_sync(p);
}

static void dsp_ms_clock_update(void *opaque, ClockEvent _event) {
    IfxDsp *p = opaque;
    if (p->runtime == NULL)
        return;
    dsp_account_time(p);
    dsp_runtime_set_ms_clock_hz(p->runtime, clock_get_hz(p->ms_clock));
    dsp_schedule_sync(p);
}

static void dsp_vm_state_change(void *opaque, bool running, RunState _state) {
    IfxDsp *p = opaque;

    dsp_account_time(p);
    p->vm_running = running;
    dsp_update_timer(p);
    dsp_schedule_sync(p);
}

static void dsp_notify_activity(void *opaque) {
    IfxDsp *p = opaque;

    dsp_runtime_wake(p->runtime);
    dsp_update_active_output(p);
    dsp_schedule_sync(p);
}

static void dsp_notify_comm(void *opaque, uint16_t flags, bool set) {
    IfxDsp *p = opaque;
    DEBUG_LOG(&p->dbg, "comm: flags=%04X set=%u pc=%05X time=%" PRId64 "\n", flags, set,
        dsp_runtime_get_pc(p->runtime), qemu_clock_get_ns(QEMU_CLOCK_VIRTUAL));

    if (set) {
        p->comm_status |= flags;
    } else {
        p->comm_status &= (uint16_t) ~flags;
        p->comm_pending &= (uint16_t) ~flags;
    }
    p->comm_transition_pending = true;
    dsp_runtime_request_reschedule(p->runtime);
    if (p->vm_running && p->clock_hz != 0)
        dsp_arm_sync_timer(p);
}

static void dsp_reset_internal_state(IfxDsp *p) {
    dsp_runtime_reset(p->runtime);
    p->mcu_events = 0;
    p->comm_status = 0;
    p->comm_pending = 0;
    p->comm_transition_pending = false;
    p->pending_cycles = 0;
    p->cycle_debt = 0;
    p->cycle_remainder = 0;
    p->sync_time_ns = qemu_clock_get_ns(QEMU_CLOCK_VIRTUAL);
    dsp_runtime_set_position(p->runtime, p->sync_time_ns);
    for (size_t i = 0; i < ARRAY_SIZE(p->outputs); i++)
        qemu_irq_lower(p->outputs[i]);
    dsp_update_active_output(p);
    p->trace_boot_mode = true;
}

static void dsp_reset_input(void *opaque, int _id, int level) {
    IfxDsp *p = opaque;

    if (!level)
        return;

    dsp_reset_internal_state(p);
    if (p->vm_running && p->clock_hz != 0) {
        /* Let the reset vector start before the MCU resumes. */
        p->pending_cycles = DSP_RESET_START_CYCLES;
        dsp_runtime_set_position(p->runtime, dsp_get_position_ns(p));
        dsp_sync(p);
    } else {
        dsp_schedule_sync(p);
    }
}

static const char *dsp_boot_command_name(uint16_t command) {
    switch (command) {
        case DSP_BOOT_PLOAD:
            return "PLOAD";
        case DSP_BOOT_DLOAD:
            return "DLOAD";
        case DSP_BOOT_BRANCH:
            return "BRANCH";
        case DSP_BOOT_PREAD:
            return "PREAD";
        case DSP_BOOT_DREAD:
            return "DREAD";
        default:
            return "UNKNOWN";
    }
}

static void dsp_trace_command(IfxDsp *p, size_t pipe) {
    if (p->trace_boot_mode) {
        uint16_t command = dsp_runtime_shared_read(p->runtime, DSP_BOOT_DATA_OFFSET);
        uint16_t address = dsp_runtime_shared_read(p->runtime, DSP_BOOT_DATA_OFFSET + 1);
        uint16_t words = 0;

        if (command != DSP_BOOT_BRANCH)
            words = dsp_runtime_shared_read(p->runtime, DSP_BOOT_DATA_OFFSET + 2);

        DEBUG_LOG(&p->dbg, "boot command: %s(%u) address=%04X words=%u\n", dsp_boot_command_name(command), command, address, words);

        if (command == DSP_BOOT_BRANCH)
            p->trace_boot_mode = false;
        return;
    }

    uint16_t offset = DSP_RUNTIME_PIPE_OFFSET + pipe * DSP_RUNTIME_PIPE_STRIDE;
    uint16_t command = dsp_runtime_shared_read(p->runtime, offset);
    g_autoptr(GString) args = g_string_new("");
    for (uint16_t i = 1; i < DSP_RUNTIME_PIPE_STRIDE; i++)
        g_string_append_printf(args, " %04X", dsp_runtime_shared_read(p->runtime, offset + i));

    DEBUG_LOG(&p->dbg, "runtime command: pipe=%zu command=%u (0x%04X) args:%s\n", pipe, command, command, args->str);
}

static void dsp_interrupt_input(void *opaque, int id, int level) {
    IfxDsp *p = opaque;

    if (!level)
        return;

    if (debug_channel_is_enabled(&p->dbg, DEBUG_CH_LOG))
        dsp_trace_command(p, id);

    dsp_runtime_set_request(p->runtime, id, true);
    p->comm_transition_pending = false;
    dsp_update_active_output(p);
    dsp_schedule_sync(p);
}

static void dsp_set_input(IfxDsp *p, size_t index, int level) {
    p->comm_transition_pending = false;
    dsp_runtime_set_input(p->runtime, index, level != 0);
    dsp_schedule_sync(p);
}

static void dsp_input0(void *opaque, int _id, int level) {
    dsp_set_input(opaque, 0, level);
}

static void dsp_input1(void *opaque, int _id, int level) {
    dsp_set_input(opaque, 1, level);
}

void ifx_dsp_set_gsm_signal(
    DeviceState *dev,
    IfxDspGsmSignal signal,
    bool level,
    int64_t timestamp_ns
) {
    IfxDsp *p = IFX_DSP(dev);

    p->comm_transition_pending = false;
    dsp_sync_access(p);
    dsp_runtime_set_gsm_signal(p->runtime, signal, level, timestamp_ns);
    dsp_schedule_sync(p);
}

static void dsp_gsm_input(void *opaque, int signal, int level) {
    ifx_dsp_set_gsm_signal(DEVICE(opaque), signal, level != 0,
        qemu_clock_get_ns(QEMU_CLOCK_VIRTUAL));
}

static void dsp_i2s_input(void *_opaque, int _signal, int _level) {
    /* The GPIOs describe pin state; audio frames use the I2S bus. */
}

static uint64_t dsp_io_read(void *opaque, hwaddr haddr, unsigned size) {
    IfxDsp *p = opaque;
    uint64_t value = 0;
    bool observe_comm_transition = haddr == DSP_COM_STATUS && p->comm_transition_pending;

    if (!observe_comm_transition) {
        p->comm_transition_pending = false;
        dsp_sync_access(p);
    }

    switch (haddr) {
        case DSP_CLC:
            value = ifx_clc_get(&p->clc);
            break;

        case DSP_ID:
            value = p->module_id;
            break;

        case DSP_COM_STATUS:
            value = p->comm_status;
            if (observe_comm_transition) {
                p->comm_transition_pending = false;
                dsp_schedule_sync(p);
            }
            break;

        case DSP_COM_SET:
        case DSP_COM_CLEAR:
        case DSP_SEM_SET:
        case DSP_SEM_CLEAR:
            break;

        case DSP_SEM_STATUS:
            value = dsp_runtime_get_mcu_semaphores(p->runtime);
            break;

        default:
            DEBUG_GUEST_ERROR(&p->dbg, "unknown reg read: %02"PRIX64"\n", haddr);
            break;
    }

    return value;
}

static void dsp_io_write(void *opaque, hwaddr haddr, uint64_t value, unsigned size) {
    IfxDsp *p = opaque;

    p->comm_transition_pending = false;
    dsp_sync_access(p);

    switch (haddr) {
        case DSP_CLC:
            ifx_clc_set(&p->clc, value);
            break;

        case DSP_COM_SET:
            dsp_runtime_set_comm(p->runtime, (value & DSP_COM_SET_FLAGS));
            p->comm_status |= (value & DSP_COM_SET_FLAGS);
            p->comm_pending |= (value & DSP_COM_SET_FLAGS);
            break;

        case DSP_COM_CLEAR:
            dsp_runtime_clear_comm(p->runtime, (value & DSP_COM_CLEAR_FLAGS));
            p->comm_status &= (uint16_t) ~(value & DSP_COM_CLEAR_FLAGS);
            p->comm_pending &= (uint16_t) ~(value & DSP_COM_CLEAR_FLAGS);
            break;

        case DSP_SEM_SET:
            dsp_runtime_request_mcu_semaphores(p->runtime, (value & DSP_SEM_SET_FLAGS));
            break;

        case DSP_SEM_CLEAR:
            dsp_runtime_release_mcu_semaphores(p->runtime, (value & DSP_SEM_CLEAR_FLAGS));
            break;

        default:
            DEBUG_GUEST_ERROR(&p->dbg, "unknown reg write: %02"PRIX64" = %08"PRIX64"\n", haddr, value);
            break;
    }

    dsp_schedule_sync(p);
}

static const MemoryRegionOps io_ops = {
    .read           = dsp_io_read,
    .write          = dsp_io_write,
    .endianness     = DEVICE_NATIVE_ENDIAN,
    .valid          = {
        .min_access_size    = 4,
        .max_access_size    = 4,
    },
};

static uint64_t dsp_ram_read(void *opaque, hwaddr haddr, unsigned size) {
    IfxDsp *p = opaque;

    dsp_sync_ram_access(p);
    return dsp_runtime_shared_read_bytes(p->runtime, haddr, size);
}

static void dsp_ram_write(void *opaque, hwaddr haddr, uint64_t value, unsigned size) {
    IfxDsp *p = opaque;

    dsp_sync_ram_access(p);
    dsp_runtime_shared_write_bytes(p->runtime, haddr, value, size);
}

static const MemoryRegionOps ram_io_ops = {
    .read           = dsp_ram_read,
    .write          = dsp_ram_write,
    .endianness     = DEVICE_LITTLE_ENDIAN,
    .valid          = {
        .min_access_size    = 1,
        .max_access_size    = 4,
        .unaligned      = true,
    },
    .impl           = {
        .min_access_size    = 1,
        .max_access_size    = 4,
        .unaligned      = true,
    },
};

static void dsp_add_i2s_pin_groups(DeviceState *dev, DspI2sPort *port, const char *tx, const char *rx) {
    const char *tx_lines[I2S_PINS] = { [I2S_PIN_DATA_OUT] = tx };
    const char *rx_lines[I2S_PINS] = { [I2S_PIN_DATA_IN] = rx };
    pin_group_add_bus(dev, tx, &i2s_pin_protocol, tx_lines, BUS(port->tx_bus));
    pin_group_add_bus(dev, rx, &i2s_pin_protocol, rx_lines, BUS(port->rx_bus));
}

static void dsp_init(Object *obj) {
    IfxDsp *p = IFX_DSP(obj);

    ifx_clc_init(&p->clc, DEVICE(obj));
    ifx_clc_set_callback(&p->clc, dsp_clock_update, p);
    p->ssc_bus = ssi_create_bus(DEVICE(obj), "SSC");
    p->i2s1.tx_bus = i2s_tx_bus_init(DEVICE(obj), "I2S1_TX");
    p->i2s1.rx_bus = i2s_rx_bus_init(DEVICE(obj), "I2S1_RX");
    p->i2s2.tx_bus = i2s_tx_bus_init(DEVICE(obj), "I2S2_TX");
    p->i2s2.rx_bus = i2s_rx_bus_init(DEVICE(obj), "I2S2_RX");
    dsp_add_i2s_pin_groups(DEVICE(obj), &p->i2s1, "I2S1_TX", "I2S1_RX");
    dsp_add_i2s_pin_groups(DEVICE(obj), &p->i2s2, "I2S2_TX", "I2S2_RX");
    p->iq_rx_bus = IQ_BUS(qbus_new(TYPE_IQ_BUS, DEVICE(obj), "IQ_RX"));
    iq_bus_add_pins(p->iq_rx_bus, "BB_I", "BB_IX", "BB_Q", "BB_QX");
    p->afe_ep_bus = audio_line_bus_init(DEVICE(obj), "AFE_EP");
    p->afe_eppa_bus = audio_line_bus_init(DEVICE(obj), "AFE_EPPA");
    p->afe_mic1_bus = audio_input_bus_init(DEVICE(obj), "AFE_MIC1");
    p->afe_mic2_bus = audio_input_bus_init(DEVICE(obj), "AFE_MIC2");
    audio_line_bus_add_pins(p->afe_ep_bus, "EP_P1", "EP_N1");
    audio_line_bus_add_pins(p->afe_eppa_bus, "EP_PA1", "EP_PA2");
    audio_input_bus_add_pins(p->afe_mic1_bus, "MICP1", "MICN1");
    audio_input_bus_add_pins(p->afe_mic2_bus, "MICP2", "MICN2");
    memory_region_init(&p->mmio, obj, "ifx-dsp", DSP_IO_SIZE);
    memory_region_init_io(&p->regs, obj, &io_ops, p, "ifx-dsp-regs", DSP_RAM0);
    memory_region_add_subregion(&p->mmio, 0, &p->regs);
    sysbus_init_mmio(SYS_BUS_DEVICE(obj), &p->mmio);
    qdev_init_gpio_in_named(DEVICE(obj), dsp_reset_input, "MODULE_RESET", 1);
    qdev_init_gpio_in_named(DEVICE(obj), dsp_interrupt_input, "INT", IFX_DSP_INT_COUNT);
    qdev_init_gpio_out_named(DEVICE(obj), p->mcu_interrupts, "TOMCU", ARRAY_SIZE(p->mcu_interrupts));
    qdev_init_gpio_in_named(DEVICE(obj), dsp_input0, "DSPIN0", 1);
    qdev_init_gpio_in_named(DEVICE(obj), dsp_input1, "DSPIN1", 1);
    qdev_init_gpio_in_named(DEVICE(obj), dsp_gsm_input, "GSM", IFX_DSP_GSM_SIGNAL_COUNT);
    qdev_init_gpio_in_named(DEVICE(obj), dsp_i2s_input, "I2S1_RX", 1);
    qdev_init_gpio_in_named(DEVICE(obj), dsp_i2s_input, "I2S1_WA0", 1);
    qdev_init_gpio_in_named(DEVICE(obj), dsp_i2s_input, "I2S2_RX", 1);
    p->gsm_clock = qdev_init_clock_in(DEVICE(obj), "GSM_CLOCK", NULL, p, 0);
    p->ms_clock = qdev_init_clock_in(DEVICE(obj), "MS_CLOCK", dsp_ms_clock_update, p, ClockUpdate);
    qdev_init_gpio_out_named(DEVICE(obj), &p->outputs[0], "DSPOUT0", 1);
    qdev_init_gpio_out_named(DEVICE(obj), &p->outputs[1], "DSPOUT1", 1);
    qdev_init_gpio_out_named(DEVICE(obj), &p->outputs[2], "DSPOUT2", 1);
    qdev_init_gpio_out_named(DEVICE(obj), &p->i2s1_outputs[IFX_DSP_I2S_OUTPUT_CLK0], "I2S1_CLK0", 1);
    qdev_init_gpio_out_named(DEVICE(obj), &p->i2s1_outputs[IFX_DSP_I2S_OUTPUT_TX], "I2S1_TX", 1);
    qdev_init_gpio_out_named(DEVICE(obj), &p->i2s1_outputs[IFX_DSP_I2S_OUTPUT_WA0], "I2S1_WA0", 1);
    qdev_init_gpio_out_named(DEVICE(obj), &p->i2s2_outputs[IFX_DSP_I2S_OUTPUT_CLK0], "I2S2_CLK0", 1);
    qdev_init_gpio_out_named(DEVICE(obj), &p->i2s2_outputs[IFX_DSP_I2S_OUTPUT_TX], "I2S2_TX", 1);
    qdev_init_gpio_out_named(DEVICE(obj), &p->i2s2_outputs[IFX_DSP_I2S_OUTPUT_WA0], "I2S2_WA0", 1);
    qdev_init_gpio_out_named(DEVICE(obj), &p->i2s2_outputs[IFX_DSP_I2S_OUTPUT_CLK1], "I2S2_CLK1", 1);
    qdev_init_gpio_out_named(DEVICE(obj), &p->i2s2_outputs[IFX_DSP_I2S_OUTPUT_WA1], "I2S2_WA1", 1);
    qdev_init_gpio_out_named(DEVICE(obj), &p->active_output, "ACTIVE", 1);
}

static void dsp_reset(DeviceState *dev) {
    IfxDsp *p = IFX_DSP(dev);

    ifx_clc_set(&p->clc, MOD_CLC_DISR);
    p->clock_hz = 0;
    dsp_runtime_set_clock_hz(p->runtime, 0, qemu_clock_get_ns(QEMU_CLOCK_VIRTUAL));
    dsp_update_active_output(p);
    dsp_update_timer(p);
    dsp_reset_internal_state(p);
}

static const Property dsp_properties[] = {
    DEFINE_PROP_UINT32("module-id", IfxDsp, module_id, DSP_ID_BASE),
    DEFINE_PROP_UINT32("rom-version", IfxDsp, rom_version, 0),
    DEFINE_PROP_UINT16("hardware-version", IfxDsp, hardware_version, 0),
    DEFINE_PROP_UINT16("default-rom-version", IfxDsp, default_rom_version, 0),
    DEFINE_PROP_LINK("cpu", IfxDsp, cpu, TYPE_CPU, CPUState *),
};

static void dsp_realize(DeviceState *dev, Error **errp) {
    IfxDsp *p = IFX_DSP(dev);
    const IfxDspConfig *config;
    const IfxDspRom *rom;
    size_t shared_ram_size;

    g_assert((p->module_id & ~MOD_ID_REV) == DSP_ID_BASE);
    ifx_mod_debug_init(&p->dbg, dev, &p->regs, &ifx_dsp_debug_regs);
    ifx_clc_guard_mmio(&p->clc, &p->dbg, &p->regs, 0);
    p->config = ifx_dsp_config_find(p->hardware_version);
    if (p->config == NULL) {
        error_setg(errp, "DSP hardware version %04X is not supported", p->hardware_version);
        return;
    }
    if (p->cpu == NULL) {
        error_setg(errp, "DSP CPU link is not set");
        return;
    }

    config = p->config;

    shared_ram_size = config->shared_size * sizeof(uint16_t);
    memory_region_init_io(&p->ram, OBJECT(dev), &ram_io_ops, p, "ifx-dsp-ram", shared_ram_size);
    memory_region_add_subregion(&p->mmio, DSP_RAM0, &p->ram);
    debug_channel_attach_mr(&p->dbg, &p->ram, DSP_RAM_BASE);
    ifx_clc_guard_extra_mmio(&p->clc, &p->dbg, &p->ram, 0);
    if (p->rom_version == 0)
        p->rom_version = p->default_rom_version;

    rom = ifx_dsp_rom_find(p->rom_version);
    if (rom == NULL) {
        error_setg(errp, "DSP MASK ROM version %04X is not embedded", p->rom_version);
        return;
    }

    p->mcu_event_irqs = qemu_allocate_irqs(dsp_latch_mcu_event, p, IFX_DSP_MCU_INT_COUNT);

    const DspPorts ports = {
        .i2s = {
            {
                .tx_bus = p->i2s1.tx_bus,
                .rx_bus = p->i2s1.rx_bus,
            },
            {
                .tx_bus = p->i2s2.tx_bus,
                .rx_bus = p->i2s2.rx_bus,
            },
        },
        .afe_ep = p->afe_ep_bus,
        .afe_eppa = p->afe_eppa_bus,
        .afe_mic1 = p->afe_mic1_bus,
        .afe_mic2 = p->afe_mic2_bus,
        .iq = p->iq_rx_bus,
        .ssc = p->ssc_bus,
        .mcu_irqs = p->mcu_event_irqs,
    };
    p->runtime = dsp_runtime_create(OBJECT(dev), p->cpu, config, rom->program_rom, rom->data_rom,
        p, dsp_notify_activity, dsp_notify_comm, &ports, &p->dbg, errp);
    if (p->runtime == NULL) {
        qemu_free_irqs(p->mcu_event_irqs, IFX_DSP_MCU_INT_COUNT);
        return;
    }

    dsp_runtime_set_ms_clock_hz(p->runtime, clock_get_hz(p->ms_clock));
    p->sync_timer = timer_new_ns(QEMU_CLOCK_VIRTUAL, dsp_sync_timer, p);
    p->sync_time_ns = qemu_clock_get_ns(QEMU_CLOCK_VIRTUAL);

    p->vmstate = qdev_add_vm_change_state_handler(dev, dsp_vm_state_change, NULL, p);
    ifx_clc_set(&p->clc, MOD_CLC_DISR);
    dsp_reset_internal_state(p);
    DEBUG_LOG(&p->dbg, "core initialized: dsp=%s id=%08X rom_version=%04X\n", config->name, p->module_id, p->rom_version);
}

static void dsp_unrealize(DeviceState *dev) {
    IfxDsp *p = IFX_DSP(dev);

    qemu_del_vm_change_state_handler(p->vmstate);
    p->vmstate = NULL;
    timer_del(p->sync_timer);
    run_on_cpu(p->cpu, dsp_sync_on_cpu, RUN_ON_CPU_HOST_PTR(p));
    timer_free(p->sync_timer);
    p->sync_timer = NULL;

    dsp_runtime_destroy(p->runtime);
    p->runtime = NULL;
    qemu_free_irqs(p->mcu_event_irqs, IFX_DSP_MCU_INT_COUNT);
}

static void dsp_class_init(ObjectClass *klass, const void *_data) {
    DeviceClass *dc = DEVICE_CLASS(klass);

    device_class_set_props(dc, dsp_properties);
    device_class_set_legacy_reset(dc, dsp_reset);
    dc->realize = dsp_realize;
    dc->unrealize = dsp_unrealize;
}

static const TypeInfo dsp_info = {
    .name           = TYPE_IFX_DSP,
    .parent         = TYPE_SYS_BUS_DEVICE,
    .instance_size  = sizeof(struct IfxDsp),
    .instance_init  = dsp_init,
    .class_init     = dsp_class_init,
};

static void dsp_register_types(void) {
    type_register_static(&dsp_info);
}
type_init(dsp_register_types)
