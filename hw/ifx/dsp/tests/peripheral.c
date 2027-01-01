/* SPDX-License-Identifier: GPL-2.0-or-later */
#include "qemu/osdep.h"

#include "hw/ifx/dsp/peripheral/regs.h"
#include "hw/audio/audio-input.h"
#include "hw/audio/audio-line.h"
#include "hw/audio/i2s.h"
#include "hw/core/hw-error.h"
#include "hw/ifx/dsp/peripheral/internal.h"
#include "hw/ifx/dsp/core.h"
#include "hw/gsm/iq-bus.h"
#include "hw/ssi/ssi.h"
#include "monitor/hmp.h"
#include "qemu/bitops.h"
#include "qemu/debug-channel.h"
#include "qemu/module.h"
#include "qemu/timer.h"
#include "system/address-spaces.h"
#include "system/memory.h"

#define TYPE_TEST_DEVICE    "test-ifx-dsp-device"

#define TEST_INTERRUPT_BASE 0x1000
#define TEST_MCS_BASE       0x1020
#define TEST_DSP_BASE       0x1030
#define TEST_MODULATOR_BASE 0x1040
#define TEST_AFE_BASE       0x1050
#define TEST_UNKNOWN_BASE   0x1060
#define TEST_I2S_BASE       0x1070
#define TEST_I2S_TX_BASE    0x1080
#define TEST_TIMER1_BASE    0x1090
#define TEST_TIMER2_BASE    0x10A0
#define TEST_CORE_INTERRUPT_COUNT   3
#define TEST_PAGE_LINE_COUNT    4
#define TEST_AFE_DAC_RING_OFFSET    0x40
#define TEST_AFE_RAM_BASE   0x2000
#define TEST_I2S_RAM_BASE   0x2100
#define TEST_I2S_RX_RAM_BASE    (TEST_I2S_RAM_BASE + TEAK_I2S_RWADDR_RDADDR + 1U)
#define TEST_MODULATOR_RAM_BASE 0x2200
#define TEST_MAX_REGION_COUNT   16

typedef struct TestAudioLine {
    AudioLineFormat format;
    int gain_mb;
    size_t frame_count;
    int16_t last_sample;
} TestAudioLine;

/* A region that the peripherals mapped into the data space of the core. */
typedef struct TestRegion {
    uint32_t base;
    int priority;
    MemoryRegion *mr;
} TestRegion;

typedef struct TestHost TestHost;

/* Stands for every kind of bus outside of the DSP. */
typedef struct TestBus {
    BusState parent_obj;
    TestHost *host;
    TestAudioLine *line;
} TestBus;

/* The host-unit test replaces the core, external frontends and the memory tree, never DSP peripheral code. */
static TestAudioLine test_afe_ep_line;
static TestAudioLine test_afe_eppa_line;

void audio_line_start(AudioLineBus *bus, unsigned stream, const AudioLineFormat *format) {
    g_assert_cmpuint(stream, ==, 0);
    ((TestBus *) bus)->line->format = *format;
}

void audio_line_set_gain(AudioLineBus *bus, unsigned stream, int gain_mb) {
    g_assert_cmpuint(stream, ==, 0);
    ((TestBus *) bus)->line->gain_mb = gain_mb;
}

void audio_line_stop(AudioLineBus *bus, unsigned stream) {
    g_assert_cmpuint(stream, ==, 0);
    ((TestBus *) bus)->line->format = (AudioLineFormat) { };
}

void audio_line_write(AudioLineBus *bus, unsigned stream, const int16_t *frames, size_t frame_count) {
    TestAudioLine *line = ((TestBus *) bus)->line;

    g_assert_cmpuint(stream, ==, 0);
    g_assert_cmpuint(line->format.channels, !=, 0);
    line->frame_count += frame_count;
    line->last_sample = frames[frame_count * line->format.channels - 1];
}

void audio_input_start(AudioInputBus *_bus, uint32_t _sample_rate_hz) {
}

void audio_input_stop(AudioInputBus *_bus) {
}

void audio_input_read(AudioInputBus *_bus, int16_t *frames, size_t frame_count) {
    memset(frames, 0, frame_count * sizeof(*frames));
}

bool iq_bus_has_source(const IQBus *_bus) {
    return false;
}

IQSample iq_bus_read(IQBus *_bus, int64_t _timestamp, uint64_t _sample_index) {
    g_assert_not_reached();
}

void iq_bus_transmit(IQBus *_bus, int64_t _timestamp, bool _symbol) {
}

void iq_bus_transmit_until(IQBus *_bus, int64_t _timestamp) {
}

struct TestHost {
    DeviceState *dsp;
    DeviceState *core;
    IfxDspExt *ext;
    const IfxDspConfig *config;
    Object *peripherals;
    TestRegion regions[TEST_MAX_REGION_COUNT];
    size_t region_count;
    qemu_irq mcu_interrupts[IFX_DSP_MCU_INT_COUNT];
    qemu_irq outputs[DSP_EXT_OUTPUT_COUNT];
    size_t mcu_interrupt_count[IFX_DSP_MCU_INT_COUNT];
    uint16_t output_levels;
    size_t output_change_count;
    uint8_t core_lines;
    uint16_t page;
    size_t disable_count;
    uint32_t i2s_sample_rate_hz;
    unsigned i2s_channels;
    size_t i2s_configure_count;
    bool i2s_transmit;
    int16_t i2s_output[2];
    size_t i2s_frame_count;
    int16_t i2s_input[4];
    size_t i2s_input_frame_count;
    size_t i2s_input_position;
};

DEBUG_CHANNEL_INFO(test_dsp_info, .name = "dsp")

static DebugChannel test_dsp_dbg;
static TestHost *test_host;
static const uint32_t test_core_pc;

static void test_handle_mcu_interrupt(void *opaque, int n, int level) {
    TestHost *host = opaque;

    if (level != 0)
        host->mcu_interrupt_count[n]++;
}

static void test_handle_output(void *opaque, int n, int level) {
    TestHost *host = opaque;

    host->output_levels = deposit32(host->output_levels, n, 1, level);
    host->output_change_count++;
}

static void test_stop_core(void *_opaque) {
}

void dsp_core_map_region(IfxDspCore *_core, uint16_t base, MemoryRegion *mr, int priority) {
    g_assert_cmpuint(test_host->region_count, <, ARRAY_SIZE(test_host->regions));
    test_host->regions[test_host->region_count++] = (TestRegion) { base, priority, mr };
}

void dsp_core_map_external(IfxDspCore *_core, size_t _index, MemoryRegion *_mr) {
    g_assert_not_reached();
}

void dsp_core_finish_map(IfxDspCore *_core) {
}

uint32_t ssi_transfer(SSIBus *_bus, uint32_t _value) {
    g_assert_not_reached();
}

void hw_error(const char *format, ...) {
    va_list args;

    va_start(args, format);
    vfprintf(stderr, format, args);
    va_end(args);
    abort();
}

/* These devices use dsp_core_map_region(). No sysbus address space
 * exists in this fixture. Catch any attempt to map into one. */
void memory_region_add_subregion(MemoryRegion *mr, hwaddr offset,
                                 MemoryRegion *subregion) {
    g_assert_not_reached();
}

void memory_region_add_subregion_overlap(MemoryRegion *mr, hwaddr offset,
                                         MemoryRegion *subregion, int priority) {
    g_assert_not_reached();
}

void memory_region_del_subregion(MemoryRegion *mr, MemoryRegion *subregion) {
    g_assert_not_reached();
}

void memory_region_init(MemoryRegion *mr, Object *_owner, const char *name, uint64_t size) {
    *mr = (MemoryRegion) { .name = name, .size = int128_make64(size) };
    QTAILQ_INIT(&mr->subregions);
}

void memory_region_init_io(
    MemoryRegion *mr,
    Object *owner,
    const MemoryRegionOps *ops,
    void *opaque,
    const char *name,
    uint64_t size
) {
    memory_region_init(mr, owner, name, size);
    mr->ops = ops;
    mr->opaque = opaque;
}

bool memory_region_init_ram(MemoryRegion *mr, Object *owner, const char *name, uint64_t size, Error **_errp) {
    memory_region_init(mr, owner, name, size);
    mr->ram_block = g_malloc0(size);
    return true;
}

bool memory_region_init_rom_device(
    MemoryRegion *mr,
    Object *owner,
    const MemoryRegionOps *ops,
    void *opaque,
    const char *name,
    uint64_t size,
    Error **errp
) {
    memory_region_init_ram(mr, owner, name, size, errp);
    mr->ops = ops;
    mr->opaque = opaque;
    return true;
}

void memory_region_init_alias(
    MemoryRegion *mr,
    Object *owner,
    const char *name,
    MemoryRegion *orig,
    hwaddr offset,
    uint64_t size
) {
    memory_region_init(mr, owner, name, size);
    mr->ops = orig->ops;
    mr->opaque = orig->opaque;
    mr->ram_block = (void *) ((uint8_t *) orig->ram_block + offset);
}

void *memory_region_get_ram_ptr(const MemoryRegion *mr) {
    return mr->ram_block;
}

uint64_t memory_region_size(const MemoryRegion *mr) {
    return int128_get64(mr->size);
}

MemoryRegion *get_system_memory(void) {
    g_assert_not_reached();
}

int monitor_hmp_printf(MonitorHMP *_mon, const char *_format, ...) {
    g_assert_not_reached();
}

static void test_core_interrupt(void *opaque, int line, int level) {
    TestHost *host = opaque;
    host->core_lines = deposit32(host->core_lines, line, 1, level != 0);
}

static void test_core_disable(void *opaque, int _n, int level) {
    TestHost *host = opaque;
    host->disable_count += level != 0;
}

static void test_core_page(void *opaque, int line, int level) {
    TestHost *host = opaque;
    host->page = deposit32(host->page, line, 1, level != 0);
}

static void test_i2s_configure(TestHost *host, bool transmit, const I2SFormat *format) {
    host->i2s_sample_rate_hz = format->sample_rate_hz;
    host->i2s_channels = format->channels;
    host->i2s_configure_count++;
    host->i2s_transmit = transmit;
}

void i2s_tx_configure(I2STxBus *bus, const I2SFormat *format) {
    test_i2s_configure(((TestBus *) bus)->host, true, format);
}

void i2s_rx_configure(I2SRxBus *bus, const I2SFormat *format) {
    test_i2s_configure(((TestBus *) bus)->host, false, format);
}

uint32_t i2s_rx_get_clock(I2SRxBus *_bus) {
    return 0;
}

void i2s_rx_set_clock_notify(I2SRxBus *_bus, I2SClockNotify *_notify, void *_opaque) {
}

void i2s_tx_write(I2STxBus *bus, const int16_t *samples, size_t frame_count) {
    TestHost *host = ((TestBus *) bus)->host;
    host->i2s_frame_count += frame_count;
    memcpy(host->i2s_output, samples, host->i2s_channels * sizeof(*samples));
}

size_t i2s_rx_read(I2SRxBus *bus, int16_t *samples, size_t frame_capacity) {
    TestHost *host = ((TestBus *) bus)->host;
    size_t available_frames = host->i2s_input_position < host->i2s_input_frame_count ?
        host->i2s_input_frame_count - host->i2s_input_position : 0;
    size_t read_frames = MIN(frame_capacity, available_frames);

    memcpy(samples, &host->i2s_input[host->i2s_input_position * host->i2s_channels],
        read_frames * host->i2s_channels * sizeof(*samples));
    host->i2s_input_position += read_frames;
    return read_frames;
}

static void test_create_bus(TestHost *host, const char *type, const char *name, TestAudioLine *line) {
    TestBus *bus = (TestBus *) qbus_new(type, host->dsp, name);

    bus->host = host;
    bus->line = line;
}

static void test_dsp_create(TestHost *host) {
    static size_t bus_index;
    static const IfxDspPeripheralConfig peripherals[] = {
        { "INT", "ifx-dsp-int", TEST_INTERRUPT_BASE, 0x16 },
        { "MCS", "ifx-dsp-mcs", TEST_MCS_BASE, 0x06 },
        { "DSP", "ifx-dsp-control", TEST_DSP_BASE, 0x09 },
        { "MOD", "ifx-dsp-modulator", TEST_MODULATOR_BASE, 0x0B, TEST_MODULATOR_RAM_BASE, 0x200, 4 },
        { "AFE", "ifx-dsp-afe-v2", TEST_AFE_BASE, 0x10, TEST_AFE_RAM_BASE, 0x80, 16 },
        { "I2S1", "ifx-dsp-i2s", TEST_I2S_BASE, 0x0B, TEST_I2S_RAM_BASE, 0x80, 16 },
        { "I2S3", "ifx-dsp-i2s-tx", TEST_I2S_TX_BASE, 0x0B },
        { "TMR1", "ifx-dsp-timer1", TEST_TIMER1_BASE, 0x04 },
        { "TMR2", "ifx-dsp-timer2", TEST_TIMER2_BASE, 0x03 },
    };
    static const IfxWire wires[] = {
        { IFX_WIRE_CONNECT, "EXT",  "INT",        0, "INT",  "FINTA0_RISE", 0 },
        { IFX_WIRE_CONNECT, "EXT",  "DSPIN",      0, "DSP",  "DSPIN",       0 },
        { IFX_WIRE_CONNECT, "EXT",  "DSPIN",      0, "INT",  "FINT1_RISE",  4 },
        { IFX_WIRE_CONNECT, "EXT",  "DSPIN",      0, "INT",  "FINT1_FALL",  5 },
        { IFX_WIRE_CONNECT, "DSP",  "DSPOUT",     0, "EXT",  "DSPOUT",      0 },
        { IFX_WIRE_CONNECT, "DSP",  "DSPOUT",     1, "EXT",  "DSPOUT",      1 },
        { IFX_WIRE_CONNECT, "DSP",  "DSPOUT",     2, "EXT",  "DSPOUT",      2 },
        { IFX_WIRE_CONNECT, "INT",  "TOMCU",      0, "EXT",  "TOMCU",       0 },
        { IFX_WIRE_CONNECT, "INT",  "TOMCU",      1, "EXT",  "TOMCU",       1 },
        { IFX_WIRE_CONNECT, "INT",  "TOMCU",      2, "EXT",  "TOMCU",       2 },
        { IFX_WIRE_CONNECT, "INT",  "CORE",       0, "CORE", "INT",         0 },
        { IFX_WIRE_CONNECT, "INT",  "CORE",       1, "CORE", "INT",         1 },
        { IFX_WIRE_CONNECT, "INT",  "CORE",       2, "CORE", "INT",         2 },
        { IFX_WIRE_CONNECT, "DSP",  "DISABLE",    0, "CORE", "DISABLE",     0 },
        { IFX_WIRE_CONNECT, "DSP",  "PAGE",       0, "CORE", "PAGE",        0 },
        { IFX_WIRE_CONNECT, "DSP",  "PAGE",       1, "CORE", "PAGE",        1 },
        { IFX_WIRE_CONNECT, "DSP",  "PAGE",       2, "CORE", "PAGE",        2 },
        { IFX_WIRE_CONNECT, "DSP",  "PAGE",       3, "CORE", "PAGE",        3 },
        { IFX_WIRE_CONNECT, "AFE",  "RX",         0, "INT",  "FINTB0_RISE", TEAK_INT_FINTB0_VBRX_SHIFT },
        { IFX_WIRE_CONNECT, "AFE",  "TX",         0, "INT",  "FINTB0_RISE", TEAK_INT_FINTB0_VBTX_SHIFT },
        { IFX_WIRE_CONNECT, "I2S1", "RX",         0, "INT",  "FINTB0_RISE", TEAK_INT_FINTB0_I2S1RX_SHIFT },
        { IFX_WIRE_CONNECT, "I2S1", "TX",         0, "INT",  "FINTB0_RISE", TEAK_INT_FINTB0_I2S1TX_SHIFT },
        { IFX_WIRE_CLOCK,   "EXT",  "PERIPHERAL", 0, "MOD",  "CLK",         0 },
        { IFX_WIRE_CLOCK,   "EXT",  "AFE",        0, "AFE",  "CLK",         0 },
        { IFX_WIRE_CLOCK,   "EXT",  "PERIPHERAL", 0, "I2S1", "CLK",         0 },
        { IFX_WIRE_CLOCK,   "EXT",  "PERIPHERAL", 0, "I2S3", "CLK",         0 },
        { IFX_WIRE_CLOCK,   "EXT",  "PERIPHERAL", 0, "TMR1", "CLK",         0 },
        { IFX_WIRE_CLOCK,   "EXT",  "PERIPHERAL", 0, "TMR2", "CLK",         0 },
        { IFX_WIRE_CLOCK,   "EXT",  "MS",         0, "MOD",  "MS_CLK",      0 },
        { IFX_WIRE_CLOCK,   "EXT",  "MS",         0, "AFE",  "MS_CLK",      0 },
        { IFX_WIRE_CLOCK,   "EXT",  "MS",         0, "I2S1", "MS_CLK",      0 },
        { IFX_WIRE_CLOCK,   "EXT",  "MS",         0, "I2S3", "MS_CLK",      0 },
        { IFX_WIRE_LINK,    "AFE",  "ep-bus",     0, "EXT",  "AFE_EP",      0 },
        { IFX_WIRE_LINK,    "AFE",  "eppa-bus",   0, "EXT",  "AFE_EPPA",    0 },
        { IFX_WIRE_LINK,    "AFE",  "mic1-bus",   0, "EXT",  "AFE_MIC1",    0 },
        { IFX_WIRE_LINK,    "AFE",  "mic2-bus",   0, "EXT",  "AFE_MIC2",    0 },
        { IFX_WIRE_LINK,    "MOD",  "iq-bus",     0, "EXT",  "IQ_RX",       0 },
        { IFX_WIRE_LINK,    "I2S1", "tx-bus",     0, "EXT",  "I2S1_TX",     0 },
        { IFX_WIRE_LINK,    "I2S1", "rx-bus",     0, "EXT",  "I2S1_RX",     0 },
    };
    static const IfxProperty properties[] = {
        { "DSP", "id",         "0xE101" },
        { "MOD", "ctrl-reset", "0x0600" },
        { "MOD", "ctrl-mask",  "0x071F" },
    };
    static const IfxDspConfig config = {
        .peripherals = peripherals,
        .peripheral_count = ARRAY_SIZE(peripherals),
        .wires = wires,
        .wire_count = ARRAY_SIZE(wires),
        .properties = properties,
        .property_count = ARRAY_SIZE(properties),
    };
    g_autofree char *dsp_name = g_strdup_printf("dsp%zu", bus_index);
    g_autofree char *core_name = g_strdup_printf("core%zu", bus_index++);

    host->core = qdev_new(TYPE_TEST_DEVICE);
    object_property_add_child(object_get_root(), core_name, OBJECT(host->core));
    qdev_init_gpio_in_named_with_opaque(host->core, test_core_interrupt, host, "INT", TEST_CORE_INTERRUPT_COUNT);
    qdev_init_gpio_in_named_with_opaque(host->core, test_core_disable, host, "DISABLE", 1);
    qdev_init_gpio_in_named_with_opaque(host->core, test_core_page, host, "PAGE", TEST_PAGE_LINE_COUNT);

    host->dsp = qdev_new(TYPE_TEST_DEVICE);
    object_property_add_child(object_get_root(), dsp_name, OBJECT(host->dsp));
    test_create_bus(host, TYPE_AUDIO_LINE_BUS, "AFE_EP", &test_afe_ep_line);
    test_create_bus(host, TYPE_AUDIO_LINE_BUS, "AFE_EPPA", &test_afe_eppa_line);
    test_create_bus(host, TYPE_AUDIO_INPUT_BUS, "AFE_MIC1", NULL);
    test_create_bus(host, TYPE_AUDIO_INPUT_BUS, "AFE_MIC2", NULL);
    test_create_bus(host, TYPE_IQ_BUS, "IQ_RX", NULL);
    test_create_bus(host, TYPE_I2S_TX_BUS, "I2S1_TX", NULL);
    test_create_bus(host, TYPE_I2S_RX_BUS, "I2S1_RX", NULL);
    qdev_init_gpio_in_named_with_opaque(host->dsp, test_handle_mcu_interrupt, host, "TOMCU", IFX_DSP_MCU_INT_COUNT);
    qdev_init_gpio_in_named_with_opaque(host->dsp, test_handle_output, host, "DSPOUT", DSP_EXT_OUTPUT_COUNT);
    for (size_t i = 0; i < ARRAY_SIZE(host->mcu_interrupts); i++)
        host->mcu_interrupts[i] = qdev_get_gpio_in_named(host->dsp, "TOMCU", i);
    for (size_t i = 0; i < ARRAY_SIZE(host->outputs); i++)
        host->outputs[i] = qdev_get_gpio_in_named(host->dsp, "DSPOUT", i);
    host->ext = dsp_ext_create(host->dsp, NULL, host->mcu_interrupts, host->outputs);
    dsp_time_attach_core(host->ext->time, test_stop_core, NULL, &test_core_pc);

    test_host = host;
    host->config = &config;
    host->peripherals = dsp_peripherals_create(OBJECT(host->dsp), &config, host->ext, (IfxDspCore *) host->core,
        &test_dsp_dbg);
}

static MemoryRegion *test_find_region(const TestHost *host, uint16_t address, hwaddr *offset) {
    const TestRegion *found = NULL;

    for (size_t i = 0; i < host->region_count; i++) {
        const TestRegion *region = &host->regions[i];
        uint32_t words = memory_region_size(region->mr) / sizeof(uint16_t);

        if (address < region->base || address - region->base >= words)
            continue;
        if (found == NULL || region->priority > found->priority)
            found = region;
    }
    g_assert_nonnull(found);
    *offset = (address - found->base) * sizeof(uint16_t);
    return found->mr;
}

static uint16_t test_read(const TestHost *host, uint16_t address) {
    hwaddr offset;
    MemoryRegion *mr = test_find_region(host, address, &offset);

    if (mr->ops == NULL)
        return ((uint16_t *) mr->ram_block)[offset / sizeof(uint16_t)];
    return mr->ops->read(mr->opaque, offset, sizeof(uint16_t));
}

static void test_write(const TestHost *host, uint16_t address, uint16_t value) {
    hwaddr offset;
    MemoryRegion *mr = test_find_region(host, address, &offset);

    if (mr->ops == NULL) {
        ((uint16_t *) mr->ram_block)[offset / sizeof(uint16_t)] = value;
        return;
    }
    mr->ops->write(mr->opaque, offset, value, sizeof(uint16_t));
}

static void test_reset(TestHost *host) {
    dsp_peripherals_reset(host->peripherals, host->config);
    device_cold_reset(DEVICE(host->ext));
}

static void test_dsp_destroy(TestHost *host) {
    for (size_t i = 0; i < host->region_count; i++)
        g_free(host->regions[i].mr->ram_block);
    object_unparent(host->peripherals);
    object_unparent(OBJECT(host->dsp));
    object_unparent(OBJECT(host->core));
    object_unref(OBJECT(host->dsp));
    object_unref(OBJECT(host->core));
}

static void test_set_clock(TestHost *host, uint32_t frequency_hz) {
    const DspClocks clocks = {
        .core_hz = frequency_hz,
        .peripheral_hz = frequency_hz,
        .afe_hz = frequency_hz,
        .baseband_hz = frequency_hz,
    };

    dsp_time_set_clock(host->ext->time, dsp_time_get_ns(host->ext->time), frequency_hz);
    dsp_ext_set_clocks(host->ext, &clocks);
}

static void test_timer_clock(void) {
    TestHost host = {};

    test_dsp_create(&host);
    test_reset(&host);
    test_set_clock(&host, 104000000);
    test_write(&host, TEST_TIMER1_BASE + TEAK_TMR1_CTRL, TEAK_TMR1_CTRL_DT1ENA);
    test_write(&host, TEST_TIMER1_BASE + TEAK_TMR1_CTRL, TEAK_TMR1_CTRL_DT1ENA | TEAK_TMR1_CTRL_RESTART);
    test_write(&host, TEST_TIMER2_BASE + TEAK_TMR2_CTRL, TEAK_TMR2_CTRL_DT2ACT);
    dsp_time_advance(host.ext->time, 104000);
    g_assert_cmphex(test_read(&host, TEST_TIMER1_BASE + TEAK_TMR1_CNT), ==, 270);
    g_assert_cmphex(test_read(&host, TEST_TIMER2_BASE + TEAK_TMR2_CNT), ==, 1083);

    test_dsp_destroy(&host);
}

static void test_control(void) {
    TestHost host = {};

    test_dsp_create(&host);
    test_reset(&host);
    g_assert_cmpuint(host.disable_count, ==, 0);
    g_assert_cmphex(test_read(&host, TEST_DSP_BASE), ==, 0xE101);
    g_assert_cmphex(test_read(&host, TEST_DSP_BASE + 2), ==, 0);
    test_write(&host, TEST_DSP_BASE + 1, 0);
    g_assert_cmpuint(host.disable_count, ==, 1);
    test_write(&host, TEST_DSP_BASE + 3, 5);
    g_assert_cmphex(host.page, ==, 5);
    g_assert_cmphex(test_read(&host, TEST_DSP_BASE + 3), ==, 5);
    test_reset(&host);
    g_assert_cmphex(host.page, ==, 0);
    test_dsp_destroy(&host);
}

static void test_pads(void) {
    TestHost host = {};

    test_dsp_create(&host);
    test_reset(&host);
    test_write(&host, TEST_DSP_BASE + 8, 5);
    g_assert_cmphex(host.output_levels, ==, 5);
    g_assert_cmpuint(host.output_change_count, ==, 2);
    test_write(&host, TEST_DSP_BASE + 8, 5);
    g_assert_cmpuint(host.output_change_count, ==, 2);
    g_assert_cmphex(test_read(&host, TEST_DSP_BASE + 8), ==, 5);

    test_write(&host, TEST_INTERRUPT_BASE + 9, 0x0030);
    dsp_ext_set_input(host.ext, 0, true);
    g_assert_cmphex(test_read(&host, TEST_DSP_BASE + 8), ==, 0x000D);
    g_assert_cmphex(test_read(&host, TEST_INTERRUPT_BASE + 8), ==, 0x0010);
    g_assert_cmphex(host.core_lines, ==, 2);
    test_write(&host, TEST_INTERRUPT_BASE + 0x0A, 0x0010);
    dsp_ext_set_input(host.ext, 0, true);
    g_assert_cmphex(test_read(&host, TEST_INTERRUPT_BASE + 8), ==, 0);
    dsp_ext_set_input(host.ext, 0, false);
    g_assert_cmphex(test_read(&host, TEST_INTERRUPT_BASE + 8), ==, 0x0020);

    test_write(&host, TEST_DSP_BASE + 8, UINT16_MAX);
    g_assert_cmphex(host.output_levels, ==, 7);
    g_assert_cmphex(test_read(&host, TEST_DSP_BASE + 8), ==, 7);
    test_dsp_destroy(&host);
}

static MemoryRegion *test_get_mcu_registers(const TestHost *host) {
    return sysbus_mmio_get_region(SYS_BUS_DEVICE(object_resolve_path_component(host->peripherals, "MCS")),
        DSP_MCS_MCU_REGION);
}

static uint16_t test_mcu_read(const TestHost *host, uint16_t reg) {
    MemoryRegion *mr = test_get_mcu_registers(host);
    return mr->ops->read(mr->opaque, reg * sizeof(uint16_t), sizeof(uint16_t));
}

static void test_mcu_write(const TestHost *host, uint16_t reg, uint16_t value) {
    MemoryRegion *mr = test_get_mcu_registers(host);
    mr->ops->write(mr->opaque, reg * sizeof(uint16_t), value, sizeof(uint16_t));
}

static void test_mcs(void) {
    TestHost host = {};

    test_dsp_create(&host);
    test_reset(&host);
    test_mcu_write(&host, TEAK_MCS_CFSET, 3);
    g_assert_cmphex(test_read(&host, TEST_MCS_BASE), ==, 3);
    test_write(&host, TEST_MCS_BASE + 2, 1);
    g_assert_cmphex(test_mcu_read(&host, TEAK_MCS_CFSTA), ==, 2);
    test_write(&host, TEST_MCS_BASE + 2, 1);
    test_mcu_write(&host, TEAK_MCS_CFR, 2);
    g_assert_cmphex(test_mcu_read(&host, TEAK_MCS_CFSTA), ==, 0);
    g_assert_cmphex(test_read(&host, TEST_MCS_BASE + 3), ==, UINT16_MAX);
    test_write(&host, TEST_MCS_BASE + 4, 5);
    g_assert_cmphex(test_read(&host, TEST_MCS_BASE + 3), ==, 0xFFFA);
    test_write(&host, TEST_MCS_BASE + 5, 1);
    g_assert_cmphex(test_read(&host, TEST_MCS_BASE + 3), ==, 0xFFFB);

    test_mcu_write(&host, TEAK_MCS_MCU_SEMS, 3);
    test_write(&host, TEST_MCS_BASE + 4, 1);
    test_reset(&host);
    g_assert_cmphex(test_mcu_read(&host, TEAK_MCS_MCU_SEM), ==, 0xFFFC);
    g_assert_cmphex(test_read(&host, TEST_MCS_BASE + 3), ==, UINT16_MAX);
    test_dsp_destroy(&host);
}

static void test_interrupt(void) {
    TestHost host = {};

    test_dsp_create(&host);
    test_reset(&host);
    test_write(&host, TEST_INTERRUPT_BASE + 1, 1);
    qemu_irq_pulse(host.ext->requests[0]);
    g_assert_cmphex(test_read(&host, TEST_INTERRUPT_BASE), ==, 1);
    g_assert_cmphex(host.core_lines, ==, 1);
    test_write(&host, TEST_INTERRUPT_BASE + 2, 1);
    g_assert_cmphex(host.core_lines, ==, 0);
    test_write(&host, TEST_INTERRUPT_BASE + 0x10, 5);
    g_assert_cmpuint(host.mcu_interrupt_count[0], ==, 1);
    g_assert_cmpuint(host.mcu_interrupt_count[1], ==, 0);
    g_assert_cmpuint(host.mcu_interrupt_count[2], ==, 1);
    test_dsp_destroy(&host);
}

static void test_modulator(void) {
    TestHost host = {};

    test_dsp_create(&host);
    test_reset(&host);
    g_assert_cmphex(test_read(&host, TEST_MODULATOR_BASE + 6), ==, 0xFF);
    test_write(&host, TEST_MODULATOR_BASE, UINT16_MAX);
    g_assert_cmphex(test_read(&host, TEST_MODULATOR_BASE), ==, 0x071F);
    test_write(&host, TEST_MODULATOR_BASE + 4, UINT16_MAX);
    g_assert_cmphex(test_read(&host, TEST_MODULATOR_BASE + 4), ==, 0x0FFF);
    test_dsp_destroy(&host);
}

static void test_afe_clock(void) {
    static const struct ReceiveRate {
        uint16_t rate;
        size_t word_cycles;
        uint32_t sample_rate_hz;
        unsigned channels;
    } receive_rates[] = {
        { TEAK_AFE_BCON_RXRATE_KHZ_8, 1000, 8000, 1 },
        { TEAK_AFE_BCON_RXRATE_KHZ_16, 500, 16000, 1 },
        { TEAK_AFE_BCON_RXRATE_KHZ_31_746, 126, 31746, 2 },
        { TEAK_AFE_BCON_RXRATE_KHZ_44_444, 90, 44444, 2 },
        { TEAK_AFE_BCON_RXRATE_KHZ_47_619, 84, 47619, 2 },
    };
    static const struct {
        uint16_t rate;
        size_t sample_cycles;
    } transmit_rates[] = {
        { TEAK_AFE_BCON_TXRATE_KHZ_8, 1000 },
        { TEAK_AFE_BCON_TXRATE_KHZ_16, 500 },
    };
    TestHost host = {};

    test_dsp_create(&host);
    /* With these clocks one DSP cycle is one AFE cycle. */
    test_set_clock(&host, 8000000);
    clock_update_hz(host.ext->ms_clock, 104000000);
    test_write(&host, TEST_AFE_RAM_BASE + TEST_AFE_DAC_RING_OFFSET, 0x1234);
    test_afe_ep_line = (TestAudioLine) { };
    test_reset(&host);
    test_write(&host, TEST_AFE_BASE + TEAK_AFE_VRXCTRL2, TEAK_AFE_VRXCTRL2_RXDAC | TEAK_AFE_VRXCTRL2_VEPSP);
    test_write(&host, TEST_AFE_BASE + TEAK_AFE_INTPTR, 0x3F3F);
    test_write(&host, TEST_AFE_BASE + TEAK_AFE_BCON,
        TEAK_AFE_BCON_MODE | TEAK_AFE_BCON_RXSTART | TEAK_AFE_BCON_RXRATE_KHZ_8);
    dsp_time_advance(host.ext->time, 1000);
    g_assert_cmpuint(test_afe_ep_line.frame_count, ==, 1);
    g_assert_cmphex((uint16_t) test_afe_ep_line.last_sample, ==, 0x1234);

    for (size_t i = 0; i < ARRAY_SIZE(receive_rates); i++) {
        test_reset(&host);
        test_write(&host, TEST_AFE_BASE + TEAK_AFE_VRXCTRL2, TEAK_AFE_VRXCTRL2_RXDAC | TEAK_AFE_VRXCTRL2_VEPSP);
        test_write(&host, TEST_AFE_BASE + TEAK_AFE_INTPTR, 0x3F3F);
        test_write(&host, TEST_AFE_BASE + TEAK_AFE_BCON,
            TEAK_AFE_BCON_MODE | TEAK_AFE_BCON_RXSTART | receive_rates[i].rate);
        g_assert_cmpuint(test_afe_ep_line.format.sample_rate_hz, ==, receive_rates[i].sample_rate_hz);
        g_assert_cmpuint(test_afe_ep_line.format.channels, ==, receive_rates[i].channels);
        dsp_time_advance(host.ext->time, receive_rates[i].word_cycles - 1);
        g_assert_cmphex(test_read(&host, TEST_AFE_BASE + TEAK_AFE_RWADDR), ==, 0);
        dsp_time_advance(host.ext->time, 1);
        g_assert_cmphex(test_read(&host, TEST_AFE_BASE + TEAK_AFE_RWADDR), ==, 1);
    }

    test_reset(&host);
    test_write(&host, TEST_AFE_BASE + TEAK_AFE_INTPTR, 0x0101);
    g_assert_cmphex(test_read(&host, TEST_AFE_BASE + TEAK_AFE_INTPTR), ==, 0x0101);
    test_write(&host, TEST_AFE_BASE + TEAK_AFE_BCON,
        TEAK_AFE_BCON_MODE | TEAK_AFE_BCON_RXSTART | TEAK_AFE_BCON_RXRATE_KHZ_47_619);
    dsp_time_advance(host.ext->time, 84);
    g_assert_cmphex(test_read(&host, TEST_INTERRUPT_BASE + TEAK_INT_FINTB0), ==, TEAK_INT_FINTB0_VBRX);

    test_reset(&host);
    test_write(&host, TEST_AFE_BASE + TEAK_AFE_INTPTR, 0x3F3F);
    test_write(&host, TEST_AFE_BASE + TEAK_AFE_BCON,
        TEAK_AFE_BCON_MODE | TEAK_AFE_BCON_RXSTART | TEAK_AFE_BCON_RXRATE_KHZ_8);
    test_write(&host, TEST_AFE_BASE + TEAK_AFE_VRXCTRL2, TEAK_AFE_VRXCTRL2_RXDAC | TEAK_AFE_VRXCTRL2_VEPSP);
    dsp_time_advance(host.ext->time, 255);
    test_write(&host, TEST_AFE_BASE + TEAK_AFE_BCON,
        TEAK_AFE_BCON_MODE | TEAK_AFE_BCON_RXSTART | TEAK_AFE_BCON_RXRATE_KHZ_47_619);
    dsp_time_advance(host.ext->time, 1);
    g_assert_cmpuint(test_afe_ep_line.format.sample_rate_hz, ==, 47619);
    g_assert_cmpuint(test_afe_ep_line.format.channels, ==, 2);
    g_assert_cmphex(test_read(&host, TEST_AFE_BASE + TEAK_AFE_RWADDR), ==, 1);

    test_reset(&host);
    test_write(&host, TEST_AFE_BASE + TEAK_AFE_INTPTR, 0x3F3F);
    test_write(&host, TEST_AFE_BASE + TEAK_AFE_BCON,
        TEAK_AFE_BCON_MODE | TEAK_AFE_BCON_TXSTART | TEAK_AFE_BCON_TXRATE_KHZ_8);
    dsp_time_advance(host.ext->time, 750);
    test_write(&host, TEST_AFE_BASE + TEAK_AFE_BCON,
        TEAK_AFE_BCON_MODE | TEAK_AFE_BCON_TXSTART | TEAK_AFE_BCON_TXRATE_KHZ_16);
    dsp_time_advance(host.ext->time, 1);
    g_assert_cmphex(test_read(&host, TEST_AFE_BASE + TEAK_AFE_RWADDR), ==, 0x0100);

    for (size_t i = 0; i < ARRAY_SIZE(transmit_rates); i++) {
        test_reset(&host);
        test_write(&host, TEST_AFE_BASE + TEAK_AFE_INTPTR, 0x0101);
        test_write(&host, TEST_AFE_BASE + TEAK_AFE_BCON,
            TEAK_AFE_BCON_MODE | TEAK_AFE_BCON_TXSTART | transmit_rates[i].rate);
        dsp_time_advance(host.ext->time, transmit_rates[i].sample_cycles - 1);
        g_assert_cmphex(test_read(&host, TEST_AFE_BASE + TEAK_AFE_RWADDR), ==, 0);
        dsp_time_advance(host.ext->time, 1);
        g_assert_cmphex(test_read(&host, TEST_AFE_BASE + TEAK_AFE_RWADDR), ==, 0x0100);
        g_assert_cmphex(test_read(&host, TEST_INTERRUPT_BASE + TEAK_INT_FINTB0), ==, TEAK_INT_FINTB0_VBTX);
    }
    test_dsp_destroy(&host);
}

static void test_afe_outputs(void) {
    static const struct {
        uint16_t receive_control;
        bool line_out;
        bool power_audio;
    } cases[] = {
        { TEAK_AFE_VRXCTRL2_RXDAC | TEAK_AFE_VRXCTRL2_VEPSP, true, false },
        { TEAK_AFE_VRXCTRL2_RXDAC2 | TEAK_AFE_VRXCTRL2_VEPSP, true, false },
        { TEAK_AFE_VRXCTRL2_RXDAC | (1 << TEAK_AFE_VRXCTRL2_VEPPA_SHIFT), false, true },
        { TEAK_AFE_VRXCTRL2_RXDAC | (2 << TEAK_AFE_VRXCTRL2_VEPPA_SHIFT), false, true },
        { TEAK_AFE_VRXCTRL2_RXDAC | TEAK_AFE_VRXCTRL2_VEPPA, false, true },
        { TEAK_AFE_VRXCTRL2_VEPSP | TEAK_AFE_VRXCTRL2_VEPPA, false, false },
        { TEAK_AFE_VRXCTRL2_RXDAC | TEAK_AFE_VRXCTRL2_VEPSP | TEAK_AFE_VRXCTRL2_RINGSELSP, false, false },
        { TEAK_AFE_VRXCTRL2_RXDAC | TEAK_AFE_VRXCTRL2_VEPPA | TEAK_AFE_VRXCTRL2_RINGSELPA, false, false },
        { TEAK_AFE_VRXCTRL2_RXDAC | TEAK_AFE_VRXCTRL2_VEPSP | TEAK_AFE_VRXCTRL2_VEPPA, true, true },
    };
    TestHost host = {};

    test_dsp_create(&host);
    test_set_clock(&host, 8000000);
    clock_update_hz(host.ext->ms_clock, 104000000);
    test_write(&host, TEST_AFE_RAM_BASE + TEST_AFE_DAC_RING_OFFSET, 0x1234);
    for (size_t i = 0; i < ARRAY_SIZE(cases); i++) {
        test_afe_ep_line = (TestAudioLine) { };
        test_afe_eppa_line = (TestAudioLine) { };
        test_reset(&host);
        test_write(&host, TEST_AFE_BASE + TEAK_AFE_VRXCTRL2, cases[i].receive_control);
        test_write(&host, TEST_AFE_BASE + TEAK_AFE_INTPTR, 0x3F3F);
        test_write(&host, TEST_AFE_BASE + TEAK_AFE_BCON,
            TEAK_AFE_BCON_MODE | TEAK_AFE_BCON_RXSTART | TEAK_AFE_BCON_RXRATE_KHZ_8);
        dsp_time_advance(host.ext->time, 1000);
        g_assert_cmpuint(test_afe_ep_line.frame_count, ==, cases[i].line_out);
        g_assert_cmpuint(test_afe_eppa_line.frame_count, ==, cases[i].power_audio);

        test_write(&host, TEST_AFE_BASE + TEAK_AFE_BCON, TEAK_AFE_BCON_MODE);
        g_assert_cmpuint(test_afe_ep_line.format.channels, ==, 0);
        g_assert_cmpuint(test_afe_eppa_line.format.channels, ==, 0);
    }

    test_dsp_destroy(&host);
}

static void test_afe_gain(void) {
    static const struct {
        uint16_t gain_code;
        int gain_mb;
    } cases[] = {
        { 0, 0 },
        { 1, -300 },
        { 2, -600 },
        { 3, -900 },
    };
    TestHost host = {};
    uint16_t receive_control = TEAK_AFE_VRXCTRL2_RXDAC | TEAK_AFE_VRXCTRL2_VEPSP | TEAK_AFE_VRXCTRL2_VEPPA;

    test_dsp_create(&host);
    test_reset(&host);
    test_write(&host, TEST_AFE_BASE + TEAK_AFE_VRXCTRL2, receive_control);
    test_write(&host, TEST_AFE_BASE + TEAK_AFE_BCON, TEAK_AFE_BCON_MODE | TEAK_AFE_BCON_RXSTART);
    for (size_t i = 0; i < ARRAY_SIZE(cases); i++) {
        uint16_t line_out_gain = cases[i].gain_code << TEAK_AFE_VRXCTRL1_RXGAINSP_SHIFT;
        uint16_t power_audio_gain = (3 - cases[i].gain_code) << TEAK_AFE_VRXCTRL1_RXGAINPA_SHIFT;

        test_write(&host, TEST_AFE_BASE + TEAK_AFE_VRXCTRL1, line_out_gain | power_audio_gain);
        g_assert_cmpint(test_afe_ep_line.gain_mb, ==, cases[i].gain_mb);
        g_assert_cmpint(test_afe_eppa_line.gain_mb, ==, -900 - cases[i].gain_mb);
    }

    test_dsp_destroy(&host);
}

static void test_i2s_clock(void) {
    TestHost host = {};

    test_dsp_create(&host);
    test_write(&host, TEST_I2S_RAM_BASE, 0x8000);
    test_reset(&host);
    test_set_clock(&host, 26000000);
    clock_update_hz(host.ext->ms_clock, 104000000);
    test_write(&host, TEST_I2S_BASE + TEAK_I2S_CTRL, TEAK_I2S_CTRL_I2SON);
    test_write(&host, TEST_I2S_BASE + TEAK_I2S_TXINTADDR, 6);
    test_write(&host, TEST_I2S_BASE + TEAK_I2S_CTRL, TEAK_I2S_CTRL_I2SON | TEAK_I2S_CTRL_I2STXSTART);
    dsp_time_advance(host.ext->time, 512);
    g_assert_cmphex(test_read(&host, TEST_I2S_BASE + TEAK_I2S_RWADDR), ==, 6);
    g_assert_cmphex(test_read(&host, TEST_INTERRUPT_BASE + TEAK_INT_FINTB0), ==, TEAK_INT_FINTB0_I2S1TX);

    test_reset(&host);
    g_assert_cmpuint(host.i2s_channels, ==, 0);
    test_write(&host, TEST_I2S_BASE + TEAK_I2S_NUM0, 441);
    test_write(&host, TEST_I2S_BASE + TEAK_I2S_DEN0, 32500);
    test_write(&host, TEST_I2S_BASE + TEAK_I2S_TXCONF, TEAK_I2S_TXCONF_PERIOD_CLOCKS_32);
    test_write(&host, TEST_I2S_BASE + TEAK_I2S_CTRL, TEAK_I2S_CTRL_I2SON | TEAK_I2S_CTRL_I2STXSTART);
    size_t configure_count = host.i2s_configure_count;
    dsp_time_advance(host.ext->time, 9433);
    g_assert_cmpuint(host.i2s_configure_count, ==, configure_count + 1);
    g_assert_true(host.i2s_transmit);
    g_assert_cmphex(test_read(&host, TEST_I2S_BASE + TEAK_I2S_RWADDR), ==, 4);
    dsp_time_advance(host.ext->time, 1);
    g_assert_cmpuint(host.i2s_configure_count, ==, configure_count + 1);
    g_assert_cmphex(test_read(&host, TEST_I2S_BASE + TEAK_I2S_RWADDR), ==, 6);

    test_write(&host, TEST_I2S_BASE + TEAK_I2S_CTRL, TEAK_I2S_CTRL_I2SON);
    g_assert_cmpuint(host.i2s_channels, ==, 0);
    test_write(&host, TEST_I2S_BASE + TEAK_I2S_CTRL, TEAK_I2S_CTRL_I2SON | TEAK_I2S_CTRL_I2STXSTART);
    dsp_time_advance(host.ext->time, 1);
    g_assert_cmpuint(host.i2s_channels, ==, 2);
    test_write(&host, TEST_I2S_BASE + TEAK_I2S_CTRL, 0);
    g_assert_cmpuint(host.i2s_channels, ==, 0);
    test_write(&host, TEST_I2S_BASE + TEAK_I2S_NUM0, TEAK_I2S_NUM0_FREF_CLOCK_104MHZ | 441);
    test_write(&host, TEST_I2S_BASE + TEAK_I2S_CTRL, TEAK_I2S_CTRL_I2SON | TEAK_I2S_CTRL_I2STXSTART);
    dsp_time_advance(host.ext->time, 2358);
    g_assert_cmphex(test_read(&host, TEST_I2S_BASE + TEAK_I2S_RWADDR), ==, 4);
    dsp_time_advance(host.ext->time, 1);
    g_assert_cmphex(test_read(&host, TEST_I2S_BASE + TEAK_I2S_RWADDR), ==, 6);

    test_write(&host, TEST_I2S_BASE + TEAK_I2S_CTRL, 0);
    test_write(&host, TEST_I2S_BASE + TEAK_I2S_NUM1, TEAK_I2S_NUM1_FREF_CLOCK_104MHZ | 441);
    test_write(&host, TEST_I2S_BASE + TEAK_I2S_DEN1, 8125);
    test_write(&host, TEST_I2S_BASE + TEAK_I2S_CSEL, TEAK_I2S_CSEL_TXCLKSEL);
    test_write(&host, TEST_I2S_BASE + TEAK_I2S_CTRL, TEAK_I2S_CTRL_I2SON | TEAK_I2S_CTRL_I2STXSTART);
    dsp_time_advance(host.ext->time, 589);
    g_assert_cmphex(test_read(&host, TEST_I2S_BASE + TEAK_I2S_RWADDR), ==, 4);
    dsp_time_advance(host.ext->time, 1);
    g_assert_cmphex(test_read(&host, TEST_I2S_BASE + TEAK_I2S_RWADDR), ==, 6);

    test_write(&host, TEST_I2S_BASE + TEAK_I2S_CTRL, 0);
    clock_update_hz(host.ext->ms_clock, 26000000);
    test_write(&host, TEST_I2S_BASE + TEAK_I2S_CTRL, TEAK_I2S_CTRL_I2SON | TEAK_I2S_CTRL_I2STXSTART);
    dsp_time_advance(host.ext->time, 2358);
    g_assert_cmphex(test_read(&host, TEST_I2S_BASE + TEAK_I2S_RWADDR), ==, 4);
    dsp_time_advance(host.ext->time, 1);
    g_assert_cmphex(test_read(&host, TEST_I2S_BASE + TEAK_I2S_RWADDR), ==, 6);

    test_write(&host, TEST_I2S_BASE + TEAK_I2S_CTRL, 0);
    clock_update_hz(host.ext->ms_clock, 0);
    test_write(&host, TEST_I2S_BASE + TEAK_I2S_CTRL, TEAK_I2S_CTRL_I2SON | TEAK_I2S_CTRL_I2STXSTART);
    dsp_time_advance(host.ext->time, 10000);
    g_assert_cmphex(test_read(&host, TEST_I2S_BASE + TEAK_I2S_RWADDR), ==, 4);
    clock_update_hz(host.ext->ms_clock, 104000000);

    test_write(&host, TEST_I2S_BASE + TEAK_I2S_CTRL, TEAK_I2S_CTRL_I2SON);
    test_write(&host, TEST_I2S_BASE + TEAK_I2S_CTRL, TEAK_I2S_CTRL_I2SON | TEAK_I2S_CTRL_I2STXSTART);
    g_assert_cmphex(test_read(&host, TEST_I2S_BASE + TEAK_I2S_RWADDR), ==, 4);

    test_write(&host, TEST_I2S_BASE + TEAK_I2S_CTRL, 0);
    test_write(&host, TEST_I2S_BASE + TEAK_I2S_CSEL, TEAK_I2S_CSEL_TXCLKSEL);
    test_write(&host, TEST_I2S_BASE + TEAK_I2S_TXCONF,
        TEAK_I2S_TXCONF_PERIOD_CLOCKS_32 | TEAK_I2S_TXCONF_WIDTH_BITS_32);
    test_write(&host, TEST_I2S_BASE + TEAK_I2S_CTRL, TEAK_I2S_CTRL_I2SON | TEAK_I2S_CTRL_I2STXSTART);
    dsp_time_advance(host.ext->time, 590);
    g_assert_cmphex(test_read(&host, TEST_I2S_BASE + TEAK_I2S_RWADDR), ==, 8);

    test_write(&host, TEST_I2S_BASE + TEAK_I2S_CTRL, 0);
    test_write(&host, TEST_I2S_BASE + TEAK_I2S_TXCONF, TEAK_I2S_TXCONF_PERIOD_CLOCKS_32);
    test_write(&host, TEST_I2S_BASE + TEAK_I2S_CTRL, TEAK_I2S_CTRL_I2SON);
    test_write(&host, TEST_I2S_BASE + TEAK_I2S_TXINTADDR, 2);
    test_write(&host, TEST_I2S_BASE + TEAK_I2S_CTRL,
        TEAK_I2S_CTRL_I2SON | TEAK_I2S_CTRL_I2STXSTART | TEAK_I2S_CTRL_TXPCM);
    g_assert_cmphex(test_read(&host, TEST_I2S_BASE + TEAK_I2S_RWADDR), ==, 1);
    size_t frames = host.i2s_frame_count;
    dsp_time_advance(host.ext->time, 590);
    g_assert_cmpuint(host.i2s_frame_count, ==, frames + 1);
    g_assert_cmpint(host.i2s_output[0], ==, INT16_MIN);
    g_assert_cmpuint(host.i2s_channels, ==, 0);

    test_reset(&host);
    test_write(&host, TEST_I2S_BASE + TEAK_I2S_NUM1, TEAK_I2S_NUM1_FREF_CLOCK_104MHZ | 441);
    test_write(&host, TEST_I2S_BASE + TEAK_I2S_DEN1, 8125);
    test_write(&host, TEST_I2S_BASE + TEAK_I2S_RXCONF, TEAK_I2S_RXCONF_PERIOD_CLOCKS_32);
    host.i2s_input[0] = 0x1234;
    host.i2s_input[1] = (int16_t) 0xFEDC;
    host.i2s_input_frame_count = 1;
    host.i2s_input_position = 0;
    test_write(&host, TEST_I2S_BASE + TEAK_I2S_CTRL, TEAK_I2S_CTRL_I2SON);
    test_write(&host, TEST_I2S_BASE + TEAK_I2S_RXINTADDR, 4);
    test_write(&host, TEST_I2S_BASE + TEAK_I2S_CTRL, TEAK_I2S_CTRL_I2SON | TEAK_I2S_CTRL_I2SRXSTART);
    dsp_time_advance(host.ext->time, 1180);
    g_assert_cmpuint(host.i2s_sample_rate_hz, ==, 44100);
    g_assert_cmpuint(host.i2s_channels, ==, 2);
    g_assert_cmphex(test_read(&host, TEST_I2S_RAM_BASE), ==, 0x8000);
    g_assert_cmphex(test_read(&host, TEST_I2S_RX_RAM_BASE), ==, 0x1234);
    g_assert_cmphex(test_read(&host, TEST_I2S_RX_RAM_BASE + 1), ==, 0xFEDC);
    g_assert_cmphex(test_read(&host, TEST_I2S_RX_RAM_BASE + 2), ==, 0);
    g_assert_cmphex(test_read(&host, TEST_I2S_RX_RAM_BASE + 3), ==, 0);
    g_assert_cmphex(test_read(&host, TEST_I2S_BASE + TEAK_I2S_RWADDR), ==, 0x0400);
    g_assert_cmphex(test_read(&host, TEST_INTERRUPT_BASE + TEAK_INT_FINTB0), ==, TEAK_INT_FINTB0_I2S1RX);

    test_reset(&host);
    test_write(&host, TEST_I2S_BASE + TEAK_I2S_TXCONF, TEAK_I2S_TXCONF_MONO_LEFT);
    test_write(&host, TEST_I2S_BASE + TEAK_I2S_CTRL, TEAK_I2S_CTRL_I2SON | TEAK_I2S_CTRL_I2STXSTART);
    dsp_time_advance(host.ext->time, 512);
    g_assert_cmpuint(host.i2s_sample_rate_hz, ==, 50781);
    g_assert_cmpuint(host.i2s_channels, ==, 2);
    g_assert_cmpint(host.i2s_output[0], ==, INT16_MIN);
    g_assert_cmpint(host.i2s_output[1], ==, INT16_MIN);

    test_write(&host, TEST_I2S_BASE + TEAK_I2S_CTRL, 0);
    test_write(&host, TEST_I2S_BASE + TEAK_I2S_TXCONF, TEAK_I2S_TXCONF_MONO_STEREO);
    test_write(&host, TEST_I2S_BASE + TEAK_I2S_CTRL, TEAK_I2S_CTRL_I2SON | TEAK_I2S_CTRL_I2STXSTART);
    dsp_time_advance(host.ext->time, 512);
    g_assert_cmpint(host.i2s_output[0], ==, INT16_MIN);
    g_assert_cmpint(host.i2s_output[1], ==, 0);
    test_set_clock(&host, 0);
    g_assert_cmpuint(host.i2s_channels, ==, 0);
    test_set_clock(&host, 26000000);
    dsp_time_advance(host.ext->time, 512);
    g_assert_cmpuint(host.i2s_channels, ==, 2);
    test_dsp_destroy(&host);
}

static void test_i2s_tx_clock(void) {
    TestHost host = {};

    test_dsp_create(&host);
    test_reset(&host);
    test_set_clock(&host, 26000000);
    clock_update_hz(host.ext->ms_clock, 104000000);
    test_write(&host, TEST_I2S_TX_BASE + TEAK_I2S3_NUM, TEAK_I2S3_NUM_FREF_CLOCK_104MHZ | 441);
    test_write(&host, TEST_I2S_TX_BASE + TEAK_I2S3_DEN, 32500);
    test_write(&host, TEST_I2S_TX_BASE + TEAK_I2S3_TXCONF, TEAK_I2S3_TXCONF_PERIOD_CLOCKS_32);
    test_write(&host, TEST_I2S_TX_BASE + TEAK_I2S3_CTRL, TEAK_I2S3_CTRL_I2SON | TEAK_I2S3_CTRL_I2STXSTART);
    dsp_time_advance(host.ext->time, 2359);
    g_assert_cmphex(test_read(&host, TEST_I2S_TX_BASE + TEAK_I2S3_RADDR), ==, 2);

    test_write(&host, TEST_I2S_TX_BASE + TEAK_I2S3_CTRL, 0);
    clock_update_hz(host.ext->ms_clock, 26000000);
    test_write(&host, TEST_I2S_TX_BASE + TEAK_I2S3_CTRL, TEAK_I2S3_CTRL_I2SON | TEAK_I2S3_CTRL_I2STXSTART);
    dsp_time_advance(host.ext->time, 9433);
    g_assert_cmphex(test_read(&host, TEST_I2S_TX_BASE + TEAK_I2S3_RADDR), ==, 0);
    dsp_time_advance(host.ext->time, 1);
    g_assert_cmphex(test_read(&host, TEST_I2S_TX_BASE + TEAK_I2S3_RADDR), ==, 2);

    test_write(&host, TEST_I2S_TX_BASE + TEAK_I2S3_CTRL, 0);
    clock_update_hz(host.ext->ms_clock, 0);
    test_write(&host, TEST_I2S_TX_BASE + TEAK_I2S3_CTRL, TEAK_I2S3_CTRL_I2SON | TEAK_I2S3_CTRL_I2STXSTART);
    dsp_time_advance(host.ext->time, 10000);
    g_assert_cmphex(test_read(&host, TEST_I2S_TX_BASE + TEAK_I2S3_RADDR), ==, 0);

    test_write(&host, TEST_I2S_TX_BASE + TEAK_I2S3_CTRL, 0);
    clock_update_hz(host.ext->ms_clock, 104000000);
    test_write(&host, TEST_I2S_TX_BASE + TEAK_I2S3_CSEL, TEAK_I2S3_CSEL_TXCLKSEL);
    test_write(&host, TEST_I2S_TX_BASE + TEAK_I2S3_CTRL, TEAK_I2S3_CTRL_I2SON | TEAK_I2S3_CTRL_I2STXSTART);
    dsp_time_advance(host.ext->time, 2359);
    g_assert_cmphex(test_read(&host, TEST_I2S_TX_BASE + TEAK_I2S3_RADDR), ==, 0);
    test_dsp_destroy(&host);
}

static void test_unknown(void) {
    TestHost host = {};

    test_dsp_create(&host);
    test_reset(&host);
    test_write(&host, TEST_UNKNOWN_BASE + 2, 0x1234);
    g_assert_cmphex(test_read(&host, TEST_UNKNOWN_BASE + 2), ==, 0);
    test_write(&host, TEST_DSP_BASE + 1, 0x5678);
    g_assert_cmphex(test_read(&host, TEST_DSP_BASE + 1), ==, 0);
    test_dsp_destroy(&host);
}

static void test_clock_notify(void *_opaque, QEMUClockType _type) {
}

static const TypeInfo test_types[] = {
    { .name = TYPE_TEST_DEVICE, .parent = TYPE_DEVICE, .instance_size = sizeof(DeviceState) },
    { .name = TYPE_AUDIO_LINE_BUS, .parent = TYPE_BUS, .instance_size = sizeof(TestBus) },
    { .name = TYPE_AUDIO_INPUT_BUS, .parent = TYPE_BUS, .instance_size = sizeof(TestBus) },
    { .name = TYPE_IQ_BUS, .parent = TYPE_BUS, .instance_size = sizeof(TestBus) },
    { .name = TYPE_I2S_TX_BUS, .parent = TYPE_BUS, .instance_size = sizeof(TestBus) },
    { .name = TYPE_I2S_RX_BUS, .parent = TYPE_BUS, .instance_size = sizeof(TestBus) },
};
DEFINE_TYPES(test_types)

static void test_machine_init(void) {
    Object *machine = object_property_add_new_container(object_get_root(), "machine");

    object_property_add_new_container(machine, "unattached");
}

int main(int argc, char **argv) {
    g_test_init(&argc, &argv, NULL);
    qemu_init_clocks(test_clock_notify);
    qemu_clock_enable(QEMU_CLOCK_VIRTUAL, true);
    module_call_init(MODULE_INIT_QOM);
    test_machine_init();
    debug_channel_init(&test_dsp_dbg, &test_dsp_info, "DSP");
    g_test_add_func("/ifx/dsp/peripheral/control", test_control);
    g_test_add_func("/ifx/dsp/peripheral/pads", test_pads);
    g_test_add_func("/ifx/dsp/peripheral/mcs", test_mcs);
    g_test_add_func("/ifx/dsp/peripheral/interrupt", test_interrupt);
    g_test_add_func("/ifx/dsp/peripheral/modulator", test_modulator);
    g_test_add_func("/ifx/dsp/peripheral/afe-clock", test_afe_clock);
    g_test_add_func("/ifx/dsp/peripheral/afe-outputs", test_afe_outputs);
    g_test_add_func("/ifx/dsp/peripheral/afe-gain", test_afe_gain);
    g_test_add_func("/ifx/dsp/peripheral/i2s-clock", test_i2s_clock);
    g_test_add_func("/ifx/dsp/peripheral/i2s-tx-clock", test_i2s_tx_clock);
    g_test_add_func("/ifx/dsp/peripheral/timer-clock", test_timer_clock);
    g_test_add_func("/ifx/dsp/peripheral/unknown", test_unknown);
    return g_test_run();
}
