/* SPDX-License-Identifier: GPL-2.0-or-later */
#include "qemu/osdep.h"
#include "hw/core/irq.h"
#include "hw/qcom/gsm-core.h"
#include "qemu/timer.h"

#include "firmware-gsm.h"

/* The commands give times in quarter symbols, 12/13 us, from the start of the frame that executes them. */
#define GSM_QUARTER_SYMBOLS_TO_NS(time) ((int64_t) (time) * 12000 / 13)
#define GSM_QUARTER_SYMBOLS_PER_SYMBOL 4

/*
 * A frame has 5000 quarter symbols, and the commands use times up to 4875. All commands of a frame are executed at once
 * after that, at their own times. The ARM may append to the buffer during the first 577 us of the frame, and it takes
 * the buffer and reads the answers in the next one.
 */
#define GSM_COMMANDS_QUARTER_SYMBOL 4900
#define GSM_SLEEP_DELAY_NS (5 * SCALE_US)

/* Shared memory of the module, offsets in the window of the DSP. */
#define GSM_CELL_SLEEP_STATE 0x001F5E
#define GSM_CELL_SLEEP_COMMAND 0x20371A
#define GSM_CELL_SHARED_BUFFER_WORDS 0x204990
#define GSM_CELL_READY 0x20499A

#define GSM_SHARED_BUFFER_WORDS 0x0B28
#define GSM_COMMAND_BUFFER_SIZE 0xB4
#define GSM_COMMAND_BUFFERS_COUNT 2
#define GSM_SLEEP_READY BIT(15)

/* The first word of a list: the number of entries and a flag that the DSP clears. */
#define GSM_LIST_PENDING BIT(15)
#define GSM_LIST_COUNT 0x7FFF

/* A list of SBI accesses: time, flags, register with data, slave address and an unknown word per entry. */
#define GSM_SBI_LIST_HEADER_WORDS 3
#define GSM_SBI_ENTRY_WORDS 5
#define GSM_SBI_ENTRY_TIME 0
#define GSM_SBI_ENTRY_ACCESS 2
#define GSM_SBI_ENTRY_SLAVE 3
#define GSM_SBI_ACCESS_READ BIT(15)
#define GSM_SBI_SLAVE_ADDRESS 0x3F

/* A list of writes to registers of the DSP, three words per entry. The registers are not modelled. */
#define GSM_REGISTER_LIST_HEADER_WORDS 2
#define GSM_REGISTER_ENTRY_WORDS 3

#define GSM_SBI_COMMAND_TIME 4
#define GSM_SBI_COMMAND_HEADER_WORDS 2
#define GSM_SBI_COMMAND_DONE BIT(0)

/* Energies are linear and must not be zero. The length of a measurement of the real DSP is not known. */
#define GSM_MIN_ENERGY 1
#define GSM_MEASURE_SYMBOLS 64
#define GSM_METRICS_WORDS 11
#define GSM_METRICS_ENERGY 3
#define GSM_CM_POWER_RESULTS 9
#define GSM_PA_PROFILE_WORDS 0x3E
#define GSM_PEEK_WORDS 3
#define GSM_GPRS_ANSWER_VALID BIT(15)

enum GsmCommand {
    GSM_CMD_TX = 0x00,
    GSM_CMD_SYNC_RX = 0x01,
    GSM_CMD_ASYNC_RX = 0x02,
    GSM_CMD_POWER_MEASURE = 0x03,
    GSM_CMD_START_ACQUISITION = 0x04,
    GSM_CMD_STOP_ACQUISITION = 0x05,
    GSM_CMD_GENERIC_CONFIG = 0x06,
    GSM_CMD_SBI_ACCESS = 0x07,
    GSM_CMD_REGISTER_WRITE = 0x08,
    GSM_CMD_TX_POWER_PROFILE = 0x09,
    GSM_CMD_PA_PROFILE_CONFIG = 0x0A,
    GSM_CMD_PEEK = 0x0B,
    GSM_CMD_START_CONTINUOUS_TX = 0x0C,
    GSM_CMD_STOP_CONTINUOUS_TX = 0x0D,
    GSM_CMD_PEEK_PA_PROFILE = 0x0E,
    GSM_CMD_TAF_CONTROL = 0x0F,
    GSM_CMD_LOOPBACK = 0x10,
    GSM_CMD_CIPHER_CONTROL = 0x11,
    GSM_CMD_GPRS_SYNC_RX = 0x12,
    GSM_CMD_GPRS_TX = 0x13,
    GSM_CMD_GPRS_POWER_MEASURE = 0x14,
    GSM_CMD_CM_STARTUP = 0x15,
    GSM_CMD_CM_CLEANUP = 0x16,
    GSM_CMD_CM_POWER_MEASURE = 0x17,
    GSM_CMD_START_WCDMA_RF = 0x18,
    GSM_CMD_RF_SAMPLE_RAM = 0x19,
    GSM_CMD_CODEC_SET_CONFIGURE = 0x1A,
    GSM_CMD_CLEAR_DEINTERLEAVER = 0x1B,
    GSM_CMD_START_BLOCK = 0x1C,
    GSM_CMD_COUNT,
};

enum GsmSleepCommand {
    GSM_SLEEP_PREPARE = 0x0001,
    GSM_SLEEP_WAKE_UP = 0x0002,
    GSM_SLEEP_ENTER = 0x8000,
};

typedef struct GsmCommandInfo GsmCommandInfo;

/*
 * The layout of a command in 16-bit words. Most commands hold pairs of list addresses: register writes and SBI
 * accesses. A pair is in the command itself or in each of its entries.
 */
struct GsmCommandInfo {
    /* Size of the command, without its entries if the size varies. */
    uint8_t words;
    /* Position of the time, 0 if there is none. */
    uint8_t time;
    /* Position of the first pair of lists, 0 if there is none. The times in the lists count from the time above. */
    uint8_t lists;
    /* Position of the number of entries, 0 if there are none. */
    uint8_t entries_count;
    uint8_t entry_words;
    uint8_t max_entries;
    bool is_variable;
};

static const GsmCommandInfo gsm_commands[GSM_CMD_COUNT] = {
    [GSM_CMD_TX] = { .words = 8, .time = 5, .lists = 6 },
    [GSM_CMD_SYNC_RX] = { .words = 10, .time = 6, .lists = 7 },
    [GSM_CMD_ASYNC_RX] = { .words = 10, .time = 6, .lists = 7 },
    [GSM_CMD_POWER_MEASURE] = {
        .words = 3, .time = 3, .lists = 4, .entries_count = 1, .entry_words = 3, .max_entries = 3,
        .is_variable = true,
    },
    [GSM_CMD_START_ACQUISITION] = { .words = 10, .time = 2, .lists = 3 },
    [GSM_CMD_STOP_ACQUISITION] = { .words = 4, .time = 1, .lists = 2 },
    [GSM_CMD_GENERIC_CONFIG] = {
        .words = 3, .entries_count = 1, .entry_words = 3, .max_entries = 3, .is_variable = true,
    },
    [GSM_CMD_SBI_ACCESS] = { .words = 5 },
    [GSM_CMD_REGISTER_WRITE] = { .words = 2 },
    [GSM_CMD_TX_POWER_PROFILE] = { .words = 6 },
    [GSM_CMD_PA_PROFILE_CONFIG] = { .words = 7 },
    [GSM_CMD_PEEK] = { .words = 4 },
    [GSM_CMD_START_CONTINUOUS_TX] = { .words = 6, .time = 3, .lists = 4 },
    [GSM_CMD_STOP_CONTINUOUS_TX] = { .words = 4, .time = 1, .lists = 2 },
    [GSM_CMD_PEEK_PA_PROFILE] = { .words = 4 },
    [GSM_CMD_TAF_CONTROL] = { .words = 1 },
    [GSM_CMD_LOOPBACK] = { .words = 2 },
    [GSM_CMD_CIPHER_CONTROL] = { .words = 3 },
    [GSM_CMD_GPRS_SYNC_RX] = { .words = 19, .time = 12, .lists = 8 },
    [GSM_CMD_GPRS_TX] = { .words = 23, .time = 12, .lists = 3 },
    [GSM_CMD_GPRS_POWER_MEASURE] = {
        .words = 28, .time = 5, .lists = 6, .entries_count = 3, .entry_words = 4, .max_entries = 6,
    },
    [GSM_CMD_CM_STARTUP] = { .words = 5, .time = 2, .lists = 3 },
    [GSM_CMD_CM_CLEANUP] = { .words = 4, .time = 1, .lists = 2 },
    [GSM_CMD_CM_POWER_MEASURE] = {
        .words = 3, .time = 3, .lists = 4, .entries_count = 1, .entry_words = 4, .max_entries = 9,
        .is_variable = true,
    },
    [GSM_CMD_START_WCDMA_RF] = { .words = 4, .time = 1, .lists = 2 },
    [GSM_CMD_RF_SAMPLE_RAM] = { .words = 7, .time = 1, .lists = 3 },
    [GSM_CMD_CODEC_SET_CONFIGURE] = { .words = 6 },
    [GSM_CMD_CLEAR_DEINTERLEAVER] = { .words = 1 },
    [GSM_CMD_START_BLOCK] = { .words = 1 },
};

static const uint32_t gsm_command_buffers[GSM_COMMAND_BUFFERS_COUNT] = { 0x202FD0, 0x203084 };

typedef struct GsmSbiAccess GsmSbiAccess;

struct GsmSbiAccess {
    int64_t time_ns;
    uint16_t access;
    uint8_t address;
    /* Where the data of a read goes, 0 if nowhere. */
    uint32_t result;
};

struct MdspGsm {
    QcomMdsp *dsp;
    QEMUTimer *commands_timer;
    int64_t frame_start_ns;
    GArray *sbi_accesses;
    QEMUTimer *sleep_timer;
    bool is_active;
    bool is_buffer_closed[GSM_COMMAND_BUFFERS_COUNT];
    bool is_sleep_pending;
};

typedef void GsmCommandFunc(MdspGsm *gsm, uint32_t command, uint16_t seq, int entries_count);

static uint16_t gsm_read_word(MdspGsm *gsm, uint32_t addr, int word) {
    return mdsp_read16(gsm->dsp, addr + word * 2);
}

static void gsm_write_word(MdspGsm *gsm, uint32_t addr, int word, uint16_t value) {
    mdsp_write16(gsm->dsp, addr + word * 2, value);
}

/* A pointer is the lower 16 bits of a DSP word address in the bank B. */
static uint32_t gsm_read_pointer(MdspGsm *gsm, uint32_t addr, int word) {
    return 0x200000 + gsm_read_word(gsm, addr, word) * 2;
}

static int64_t gsm_read_time(MdspGsm *gsm, uint32_t addr, int word) {
    return gsm->frame_start_ns + GSM_QUARTER_SYMBOLS_TO_NS(gsm_read_word(gsm, addr, word));
}

static void gsm_add_sbi_access(MdspGsm *gsm, uint32_t entry, int64_t start_ns, uint32_t result) {
    int16_t time = gsm_read_word(gsm, entry, GSM_SBI_ENTRY_TIME);
    GsmSbiAccess access = {
        .time_ns = start_ns + GSM_QUARTER_SYMBOLS_TO_NS(time),
        .access = gsm_read_word(gsm, entry, GSM_SBI_ENTRY_ACCESS),
        .address = gsm_read_word(gsm, entry, GSM_SBI_ENTRY_SLAVE) & GSM_SBI_SLAVE_ADDRESS,
        .result = result,
    };

    g_array_append_val(gsm->sbi_accesses, access);
}

static gint gsm_compare_sbi_accesses(gconstpointer a, gconstpointer b) {
    int64_t time_a = ((const GsmSbiAccess *) a)->time_ns;
    int64_t time_b = ((const GsmSbiAccess *) b)->time_ns;

    return (time_a > time_b) - (time_a < time_b);
}

static void gsm_execute_sbi_access(MdspGsm *gsm, const GsmSbiAccess *access) {
    uint8_t reg = (access->access & ~GSM_SBI_ACCESS_READ) >> 8;
    uint8_t data = access->access & 0xFF;

    if (access->access & GSM_SBI_ACCESS_READ) {
        data = sbi_bus_read(gsm->dsp->sbi, access->address, reg, access->time_ns);
        DEBUG_LOG(&gsm->dsp->dbg, "GSM SBI %02X: read %02X = %02X\n", access->address, reg, data);
        if (access->result) {
            gsm_write_word(gsm, access->result, 0, 0);
            gsm_write_word(gsm, access->result, 1, data);
        }
        return;
    }
    DEBUG_LOG(&gsm->dsp->dbg, "GSM SBI %02X: write %02X = %02X\n", access->address, reg, data);
    sbi_bus_write(gsm->dsp->sbi, access->address, reg, data, access->time_ns);
}

/* The entries of a list are not always in the order of their times. */
static void gsm_execute_sbi_accesses(MdspGsm *gsm) {
    g_array_sort(gsm->sbi_accesses, gsm_compare_sbi_accesses);
    for (guint i = 0; i < gsm->sbi_accesses->len; i++)
        gsm_execute_sbi_access(gsm, &g_array_index(gsm->sbi_accesses, GsmSbiAccess, i));
    g_array_set_size(gsm->sbi_accesses, 0);
}

/* A list that does not fit in the memory of the DSP counts as empty. */
static int gsm_get_list_count(MdspGsm *gsm, uint32_t list, int header_words, int entry_words) {
    int count = gsm_read_word(gsm, list, 0) & GSM_LIST_COUNT;
    size_t size = (header_words + count * entry_words) * 2;

    return mdsp_get_memory(gsm->dsp, list, size) ? count : 0;
}

static void gsm_finish_list(MdspGsm *gsm, uint32_t list) {
    gsm_write_word(gsm, list, 0, gsm_read_word(gsm, list, 0) & ~GSM_LIST_PENDING);
}

static void gsm_add_sbi_list(MdspGsm *gsm, uint32_t list, int64_t start_ns) {
    int count = gsm_get_list_count(gsm, list, GSM_SBI_LIST_HEADER_WORDS, GSM_SBI_ENTRY_WORDS);

    for (int i = 0; i < count; i++)
        gsm_add_sbi_access(gsm, list + (GSM_SBI_LIST_HEADER_WORDS + i * GSM_SBI_ENTRY_WORDS) * 2, start_ns, 0);
    gsm_finish_list(gsm, list);
}

static void gsm_execute_register_list(MdspGsm *gsm, uint32_t list, int header_words) {
    int count = gsm_get_list_count(gsm, list, header_words, GSM_REGISTER_ENTRY_WORDS);

    for (int i = 0; i < count; i++) {
        uint32_t entry = list + (header_words + i * GSM_REGISTER_ENTRY_WORDS) * 2;

        DEBUG_LOG(&gsm->dsp->dbg, "GSM register write %04X %04X %04X\n",
            gsm_read_word(gsm, entry, 0), gsm_read_word(gsm, entry, 1), gsm_read_word(gsm, entry, 2));
    }
    gsm_finish_list(gsm, list);
}

static void gsm_execute_list_pair(MdspGsm *gsm, uint32_t command, int word, int64_t start_ns) {
    gsm_execute_register_list(gsm, gsm_read_pointer(gsm, command, word), GSM_REGISTER_LIST_HEADER_WORDS);
    gsm_add_sbi_list(gsm, gsm_read_pointer(gsm, command, word + 1), start_ns);
}

static void gsm_add_sbi_command(MdspGsm *gsm, uint32_t command, uint16_t seq) {
    uint32_t list = gsm_read_pointer(gsm, command, 2);
    uint32_t result = gsm_read_pointer(gsm, command, 3);
    uint32_t status = gsm_read_pointer(gsm, list, 1);
    int count = gsm_get_list_count(gsm, list, GSM_SBI_COMMAND_HEADER_WORDS, GSM_SBI_ENTRY_WORDS);
    int64_t start_ns = gsm_read_time(gsm, command, GSM_SBI_COMMAND_TIME);
    int result_word = 2;

    for (int i = 0; i < count; i++) {
        uint32_t entry = list + (GSM_SBI_COMMAND_HEADER_WORDS + i * GSM_SBI_ENTRY_WORDS) * 2;

        gsm_add_sbi_access(gsm, entry, start_ns, result + result_word * 2);
        if (gsm_read_word(gsm, entry, GSM_SBI_ENTRY_ACCESS) & GSM_SBI_ACCESS_READ)
            result_word += 2;
        gsm_write_word(gsm, status, 2 + i, GSM_SBI_COMMAND_DONE);
    }
    gsm_finish_list(gsm, list);
    gsm_write_word(gsm, result, 1, seq);
    gsm_write_word(gsm, status, 1, seq);
}

static uint32_t gsm_measure_energy(MdspGsm *gsm, int64_t start_ns) {
    uint64_t energy = 0;

    for (int i = 0; i < GSM_MEASURE_SYMBOLS; i++) {
        int64_t time_ns = start_ns + GSM_QUARTER_SYMBOLS_TO_NS(i * GSM_QUARTER_SYMBOLS_PER_SYMBOL);
        IQSample sample = iq_bus_read(gsm->dsp->iq_bus, time_ns, i);

        energy += sample.i * sample.i + sample.q * sample.q;
    }
    return MAX(energy / GSM_MEASURE_SYMBOLS, GSM_MIN_ENERGY);
}

static void gsm_write_energy(MdspGsm *gsm, uint32_t addr, uint32_t energy) {
    gsm_write_word(gsm, addr, 0, energy >> 16);
    gsm_write_word(gsm, addr, 1, energy & 0xFFFF);
}

static void gsm_write_energies(MdspGsm *gsm, uint32_t addr, uint32_t command, int count) {
    const GsmCommandInfo *info = &gsm_commands[gsm_read_word(gsm, command, 0)];

    for (int i = 0; i < count; i++) {
        uint32_t energy = gsm_measure_energy(gsm, gsm_read_time(gsm, command, info->time + i * info->entry_words));

        DEBUG_LOG(&gsm->dsp->dbg, "GSM energy %d: %u\n", i, energy);
        gsm_write_energy(gsm, addr + i * 4, energy);
    }
}

/* The first word of an answer is its length; it makes the answer valid. */
static void gsm_publish_answer(MdspGsm *gsm, uint32_t answer, uint16_t seq, uint16_t words) {
    gsm_write_word(gsm, answer, 1, seq);
    gsm_write_word(gsm, answer, 0, words);
}

static void gsm_answer_power_measure(MdspGsm *gsm, uint32_t command, uint16_t seq, int entries_count) {
    uint32_t answer = gsm_read_pointer(gsm, command, 2);

    gsm_write_energies(gsm, answer + 4, command, entries_count);
    gsm_publish_answer(gsm, answer, seq, 2 + 2 * entries_count);
}

static void gsm_answer_cm_power_measure(MdspGsm *gsm, uint32_t command, uint16_t seq, int entries_count) {
    uint32_t answer = gsm_read_pointer(gsm, command, 2);

    gsm_write_energies(gsm, answer + 4, command, entries_count);
    for (int i = entries_count; i < GSM_CM_POWER_RESULTS; i++)
        gsm_write_energy(gsm, answer + 4 + i * 4, GSM_MIN_ENERGY);
    gsm_publish_answer(gsm, answer, seq, 2 + 2 * GSM_CM_POWER_RESULTS);
}

static void gsm_answer_gprs_power_measure(MdspGsm *gsm, uint32_t command, uint16_t seq, int entries_count) {
    uint32_t answer = gsm_read_pointer(gsm, command, 2);

    gsm_write_word(gsm, answer, 2, entries_count);
    gsm_write_energies(gsm, answer + 6, command, entries_count);
    gsm_publish_answer(gsm, answer, seq, GSM_GPRS_ANSWER_VALID | (3 + 2 * entries_count));
}

/* Bursts are not decoded: only the energy in the metrics. */
static void gsm_answer_rx(MdspGsm *gsm, uint32_t command, uint16_t seq) {
    uint32_t metrics = gsm_read_pointer(gsm, command, 3);

    for (int i = 2; i < GSM_METRICS_WORDS; i++)
        gsm_write_word(gsm, metrics, i, 0);
    gsm_write_energies(gsm, metrics + GSM_METRICS_ENERGY * 2, command, 1);
    gsm_publish_answer(gsm, metrics, seq, GSM_METRICS_WORDS);
}

/* The registers and the memory of the DSP are not known, every word reads zero. */
static void gsm_answer_peek(MdspGsm *gsm, uint32_t command, uint16_t word1, int words) {
    uint32_t answer = gsm_read_pointer(gsm, command, 1);

    DEBUG_UNIMP(&gsm->dsp->dbg, "GSM read of the DSP, port %04X\n", gsm_read_word(gsm, command, 3));
    for (int i = 2; i < words; i++)
        gsm_write_word(gsm, answer, i, 0);
    gsm_publish_answer(gsm, answer, word1, words);
}

static void gsm_release_tx_buffers(MdspGsm *gsm, uint32_t command) {
    int count = MIN(gsm_read_word(gsm, command, 5), 4);

    for (int i = 0; i < count; i++)
        gsm_write_word(gsm, gsm_read_pointer(gsm, command, 6 + i), 0, 0);
}

/* Commands need not be in the order of their times, so the accesses of all of them come before any measurement. */
static void gsm_execute_command_lists(MdspGsm *gsm, uint32_t command, uint16_t seq, int entries_count) {
    uint16_t code = gsm_read_word(gsm, command, 0);
    const GsmCommandInfo *info = &gsm_commands[code];

    DEBUG_LOG(&gsm->dsp->dbg, "GSM command %02X, sequence %04X\n", code, seq);
    if (info->lists) {
        int pairs_count = info->entries_count ? entries_count : 1;

        for (int i = 0; i < pairs_count; i++) {
            int offset = i * info->entry_words;

            gsm_execute_list_pair(gsm, command, info->lists + offset, gsm_read_time(gsm, command, info->time + offset));
        }
    }

    switch (code) {
        case GSM_CMD_SBI_ACCESS:
            gsm_add_sbi_command(gsm, command, seq);
            break;
        case GSM_CMD_REGISTER_WRITE:
            gsm_execute_register_list(gsm, gsm_read_pointer(gsm, command, 1), 1);
            break;
        case GSM_CMD_RF_SAMPLE_RAM:
            gsm_execute_list_pair(gsm, command, info->lists + 2, gsm_read_time(gsm, command, info->time));
            break;
        default:
            break;
    }
}

static void gsm_answer_command(MdspGsm *gsm, uint32_t command, uint16_t seq, int entries_count) {
    switch (gsm_read_word(gsm, command, 0)) {
        case GSM_CMD_SYNC_RX:
        case GSM_CMD_ASYNC_RX:
            gsm_answer_rx(gsm, command, seq);
            break;
        case GSM_CMD_POWER_MEASURE:
            gsm_answer_power_measure(gsm, command, seq, entries_count);
            break;
        case GSM_CMD_CM_POWER_MEASURE:
            gsm_answer_cm_power_measure(gsm, command, seq, entries_count);
            break;
        case GSM_CMD_GPRS_POWER_MEASURE:
            gsm_answer_gprs_power_measure(gsm, command, seq, entries_count);
            break;
        case GSM_CMD_PEEK:
            gsm_answer_peek(gsm, command, 0, GSM_PEEK_WORDS);
            break;
        case GSM_CMD_PEEK_PA_PROFILE:
            gsm_answer_peek(gsm, command, seq, GSM_PA_PROFILE_WORDS);
            break;
        case GSM_CMD_GPRS_TX:
            gsm_release_tx_buffers(gsm, command);
            break;
        case GSM_CMD_GPRS_SYNC_RX:
            DEBUG_UNIMP(&gsm->dsp->dbg, "GPRS reception\n");
            break;
        default:
            break;
    }
}

static void gsm_foreach_command(MdspGsm *gsm, uint32_t buffer, GsmCommandFunc *func) {
    uint16_t count = gsm_read_word(gsm, buffer, 0);
    uint16_t seq = gsm_read_word(gsm, buffer, 1);
    uint32_t command = buffer + 4;

    for (int i = 0; i < count; i++) {
        uint16_t code = gsm_read_word(gsm, command, 0);

        if (code >= GSM_CMD_COUNT) {
            DEBUG_GUEST_ERROR(&gsm->dsp->dbg, "unknown GSM command %04X\n", code);
            break;
        }

        const GsmCommandInfo *info = &gsm_commands[code];
        int entries_count = info->entries_count ? gsm_read_word(gsm, command, info->entries_count) : 0;

        if (entries_count > info->max_entries) {
            DEBUG_GUEST_ERROR(&gsm->dsp->dbg, "GSM command %02X with %d entries\n", code, entries_count);
            break;
        }

        int words = info->words + (info->is_variable ? entries_count * info->entry_words : 0);

        if (command + words * 2 > buffer + GSM_COMMAND_BUFFER_SIZE) {
            DEBUG_GUEST_ERROR(&gsm->dsp->dbg, "GSM command %02X does not fit in the buffer\n", code);
            break;
        }
        func(gsm, command, seq, entries_count);
        command += words * 2;
    }
}

static void gsm_execute_buffer(MdspGsm *gsm, uint32_t buffer) {
    gsm_foreach_command(gsm, buffer, gsm_execute_command_lists);
    gsm_execute_sbi_accesses(gsm);
    gsm_foreach_command(gsm, buffer, gsm_answer_command);
    gsm_write_word(gsm, buffer, 0, 0);
}

static void gsm_execute_closed_buffers(void *opaque) {
    MdspGsm *gsm = opaque;

    for (size_t i = 0; i < ARRAY_SIZE(gsm_command_buffers); i++) {
        if (gsm->is_buffer_closed[i])
            gsm_execute_buffer(gsm, gsm_command_buffers[i]);
        gsm->is_buffer_closed[i] = false;
    }
}

static void gsm_execute_sleep_command(void *opaque) {
    MdspGsm *gsm = opaque;
    uint16_t command = mdsp_read16(gsm->dsp, GSM_CELL_SLEEP_COMMAND);

    gsm->is_sleep_pending = false;
    switch (command) {
        case GSM_SLEEP_PREPARE:
            mdsp_write16(gsm->dsp, GSM_CELL_SLEEP_STATE, 0);
            break;
        case GSM_SLEEP_ENTER:
        case GSM_SLEEP_WAKE_UP:
            mdsp_write16(gsm->dsp, GSM_CELL_SLEEP_STATE, GSM_SLEEP_READY);
            break;
        default:
            DEBUG_UNIMP(&gsm->dsp->dbg, "GSM sleep command %04X\n", command);
            return;
    }
    mdsp_write16(gsm->dsp, GSM_CELL_SLEEP_COMMAND, 0);
    qemu_irq_pulse(gsm->dsp->irqs[MDSP_IRQ_INT4]);
}

static bool gsm_has_closed_buffer(MdspGsm *gsm) {
    for (size_t i = 0; i < ARRAY_SIZE(gsm->is_buffer_closed); i++) {
        if (gsm->is_buffer_closed[i])
            return true;
    }
    return false;
}

static void gsm_schedule_commands(MdspGsm *gsm) {
    timer_mod_ns(gsm->commands_timer, gsm->frame_start_ns + GSM_QUARTER_SYMBOLS_TO_NS(GSM_COMMANDS_QUARTER_SYMBOL));
}

MdspGsm *mdsp_gsm_new(QcomMdsp *dsp) {
    MdspGsm *gsm = g_new0(MdspGsm, 1);

    gsm->dsp = dsp;
    gsm->sbi_accesses = g_array_new(false, false, sizeof(GsmSbiAccess));
    gsm->commands_timer = timer_new_ns(QEMU_CLOCK_VIRTUAL, gsm_execute_closed_buffers, gsm);
    gsm->sleep_timer = timer_new_ns(QEMU_CLOCK_VIRTUAL, gsm_execute_sleep_command, gsm);
    return gsm;
}

void mdsp_gsm_free(MdspGsm *gsm) {
    timer_free(gsm->commands_timer);
    timer_free(gsm->sleep_timer);
    g_array_free(gsm->sbi_accesses, true);
    g_free(gsm);
}

void mdsp_gsm_start(MdspGsm *gsm) {
    gsm->is_active = true;
    for (size_t i = 0; i < ARRAY_SIZE(gsm_command_buffers); i++)
        gsm_write_word(gsm, gsm_command_buffers[i], 0, 0);
    mdsp_write16(gsm->dsp, GSM_CELL_SHARED_BUFFER_WORDS, GSM_SHARED_BUFFER_WORDS);
    mdsp_write16(gsm->dsp, GSM_CELL_READY, 1);
}

void mdsp_gsm_stop(MdspGsm *gsm) {
    mdsp_gsm_pause(gsm);
    gsm->is_active = false;
    gsm->is_sleep_pending = false;
    memset(gsm->is_buffer_closed, 0, sizeof(gsm->is_buffer_closed));
}

void mdsp_gsm_pause(MdspGsm *gsm) {
    timer_del(gsm->commands_timer);
    timer_del(gsm->sleep_timer);
}

void mdsp_gsm_resume(MdspGsm *gsm) {
    if (gsm_has_closed_buffer(gsm))
        gsm_schedule_commands(gsm);
    if (gsm->is_sleep_pending)
        timer_mod_ns(gsm->sleep_timer, qemu_clock_get_ns(QEMU_CLOCK_VIRTUAL) + GSM_SLEEP_DELAY_NS);
}

/*
 * At the start of a frame the ARM changes to the other buffer, so the filled one is complete. Commands are still left
 * from the previous frame when the ARM has made that frame shorter.
 */
void mdsp_gsm_handle_frame(MdspGsm *gsm) {
    if (!gsm->is_active || !clock_is_enabled(gsm->dsp->clock))
        return;
    gsm_execute_closed_buffers(gsm);
    gsm->frame_start_ns = qcom_gsm_core_get_frame_start_ns(gsm->dsp->gsm_core);
    for (size_t i = 0; i < ARRAY_SIZE(gsm_command_buffers); i++)
        gsm->is_buffer_closed[i] = gsm_read_word(gsm, gsm_command_buffers[i], 0) != 0;
    if (gsm_has_closed_buffer(gsm))
        gsm_schedule_commands(gsm);
}

void mdsp_gsm_handle_sleep_interrupt(MdspGsm *gsm) {
    if (!gsm->is_active)
        return;
    gsm->is_sleep_pending = true;
    timer_mod_ns(gsm->sleep_timer, qemu_clock_get_ns(QEMU_CLOCK_VIRTUAL) + GSM_SLEEP_DELAY_NS);
}
