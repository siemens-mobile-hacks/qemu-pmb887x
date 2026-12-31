/* SPDX-License-Identifier: GPL-2.0-or-later */
#include "qemu/osdep.h"
#include "hw/core/irq.h"
#include "hw/gsm/gsm-coding.h"
#include "hw/qcom/gsm-core.h"
#include "qemu/bswap.h"
#include "qemu/timer.h"

#include "firmware-gsm.h"
#include "gsm-commands.h"
#include "gsm-demod.h"
#include "traffic-channel.h"

/* The commands give times in quarter symbols, 12/13 us, from the start of the frame that executes them. */
#define GSM_QUARTER_SYMBOLS_TO_NS(time) ((int64_t) (time) * 12000 / 13)
#define GSM_FRAME_QUARTER_SYMBOLS 5000

/*
 * The commands use times up to 4875, only the reception of another cell may end in the next frame. All commands of a
 * frame are executed at once after that, at their own times. The ARM may append to the buffer during the first 577 us
 * of the frame, and it takes the buffer and reads the answers in the next one.
 */
#define GSM_COMMANDS_QUARTER_SYMBOL 4900
#define GSM_SLEEP_DELAY_NS (5 * SCALE_US)

/* Shared memory of the module, offsets in the window of the DSP. */
#define GSM_CELL_SLEEP_STATE 0x001F5E
#define GSM_CELL_SLEEP_COMMAND 0x20371A
#define GSM_CELL_SHARED_BUFFER_WORDS 0x204990
#define GSM_CELL_READY 0x20499A

/* The USF that the network assigned for each timeslot, 0xFFFF if none. */
#define GSM_CELL_ASSIGNED_USF 0x2033D0

/* The results of the search for a cell are in two rings. The indices count records and never wrap to the ring size. */
#define GSM_CELL_SCH_RING 0x20737C
#define GSM_CELL_FCCH_RING 0x2073C8
#define GSM_CELL_FCCH_READ_INDEX 0x207408
#define GSM_CELL_FCCH_WRITE_INDEX 0x20740A
#define GSM_CELL_SCH_READ_INDEX 0x20740C
#define GSM_CELL_SCH_WRITE_INDEX 0x20740E
#define GSM_RING_RECORDS 3
#define GSM_FCCH_RECORD_WORDS 7
#define GSM_SCH_RECORD_WORDS 11
#define GSM_SCH_DATA_WORDS 2
#define GSM_XCCH_DATA_WORDS DIV_ROUND_UP(GSM_XCCH_BLOCK_BYTES, 2)
/* The ARM accepts 8 and more. The scale of the real DSP is not known. */
#define GSM_FCCH_SNR 100

#define GSM_ACQUISITION_DECODE_SCH 7
/* The search for the SCH after the FCCH, which is found with the accuracy of a symbol. */
#define GSM_SCH_SEARCH_QUARTER_SYMBOLS 16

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

/* The time of a reception is the middle of the burst, and so the energy is measured around it. */
#define GSM_HALF_BURST_QUARTER_SYMBOLS (GSM_BURST_BITS * GSM_QUARTERS_PER_SYMBOL / 2)
#define GSM_HALF_MEASURE_QUARTER_SYMBOLS (GSM_MEASURE_SYMBOLS * GSM_QUARTERS_PER_SYMBOL / 2)
#define GSM_RX_TIME 6
#define GSM_RX_CHANNEL 0x3F
#define GSM_RX_EARLY_DECODE BIT(6)
#define GSM_RX_FACCH_END BIT(9)
#define GSM_RX_AMR_INDICATION BIT(11)
#define GSM_RX_DECODE BIT(0)
#define GSM_RX_TSC (7 << 3)
#define GSM_RX_TSC_SHIFT 3
#define GSM_RX_SEARCH_SYMBOLS_SHIFT 8
#define GSM_METRICS_TIME_ERROR 8
#define GSM_DATA_HEADER_WORDS 5
#define GSM_DATA_STATUS 2
/*
 * 1 - 2 * BER, 0x7FFF without errors: the ARM turns it into the RXQUAL of 45.008. The word after it must be near the
 * maximum too or the ARM drops a speech frame, what the real DSP measures there is not known.
 */
#define GSM_DATA_QUALITY 3
#define GSM_DATA_SPEECH_QUALITY 4
#define GSM_METRICS_WORDS 11
#define GSM_METRICS_TIMESLOT 2
#define GSM_METRICS_ENERGY 3
/* The ARM drops a speech frame if the average of its bursts is below 291. The scale of the real DSP is not known. */
#define GSM_METRICS_SNR 9
#define GSM_BURST_SNR 1000
#define GSM_CM_POWER_RESULTS 9
#define GSM_PA_PROFILE_WORDS 0x3E
#define GSM_PEEK_WORDS 3
#define GSM_GPRS_ANSWER_VALID BIT(15)

/* The packet channels: a command covers one burst of up to four timeslots. */
#define GSM_PACKET_MAX_TIMESLOTS 4
#define GSM_PACKET_RX_NO_DATA 0xFFFF
#define GSM_PACKET_RX_ENTRIES 11
#define GSM_PACKET_RX_ENTRY_WORDS 2
#define GSM_PACKET_DATA_WORDS 0x20
#define GSM_PACKET_STATUS_CODING_SCHEME_SHIFT 3
#define GSM_PACKET_STATUS_TIMESLOT_SHIFT 13
#define GSM_TIMESLOT_WORDS 10
#define GSM_USF_VALID BIT(15)
#define GSM_USF_MASK 7
#define GSM_USF_NONE 8
#define GSM_PACKET_TX_MAX_BUFFERS 4
#define GSM_PACKET_TX_ENTRIES 11
#define GSM_PACKET_TX_ENTRY_WORDS 3
#define GSM_PACKET_TX_TIMESLOT 0xFF
#define GSM_PACKET_TX_BUFFER_CHANNEL 0xFF
#define GSM_PACKET_TX_BUFFER_TIMESLOT_SHIFT 8
#define GSM_PACKET_TX_BUFFER_TIMESLOT_MASK 7
#define GSM_PACKET_TX_BUFFER_FIXED BIT(15)

/* The time of a transmission is where the power amplifier starts; the burst comes 62 symbols later. */
#define GSM_TX_BURST_DELAY_QUARTER_SYMBOLS 249
#define GSM_TX_TIME 5
#define GSM_TX_HAS_DATA BIT(0)
#define GSM_TX_TSC (7 << 3)
#define GSM_TX_TSC_SHIFT 3
#define GSM_TX_BSIC_SHIFT 8
#define GSM_TX_DATA_HEADER_WORDS 2
#define GSM_TX_TRAFFIC_DATA 1
#define GSM_CODEC_SET_MODES 2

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

enum GsmLoopback {
    GSM_LOOPBACK_OFF = 0,
    /* Loop C of 44.014 5.1.4. */
    GSM_LOOPBACK_BURSTS = 3,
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
    [GSM_CMD_TX] = { .words = 8, .time = GSM_TX_TIME, .lists = 6 },
    [GSM_CMD_SYNC_RX] = { .words = 10, .time = GSM_RX_TIME, .lists = 7 },
    [GSM_CMD_ASYNC_RX] = { .words = 10, .time = GSM_RX_TIME, .lists = 7 },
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

/* The blocks of CS-1 to CS-4 without their spare bits. */
static const uint8_t gsm_packet_block_bytes[] = { 23, 33, 39, 53 };

static const GsmTraining gsm_sch_training = { .start = 42, .count = 64 };
static const GsmTraining gsm_normal_training = { .start = 61, .count = 26 };

typedef struct GsmSbiAccess GsmSbiAccess;

struct GsmSbiAccess {
    int64_t time_ns;
    uint16_t access;
    uint8_t address;
    /* Where the data of a read goes, 0 if nowhere. */
    uint32_t result;
};

typedef struct GsmAcquisition GsmAcquisition;

/* The search for a cell. Positions are in quarter symbols from the start of the search. */
struct GsmAcquisition {
    bool is_active;
    bool has_sch_decoding;
    bool is_sch_expected;
    /* The clock of the DSP was off. */
    bool is_interrupted;
    int64_t start_ns;
    uint32_t position;
    uint32_t sch_position;
    uint16_t fcch_id;
    GsmToneDetector detector;
};

typedef struct GsmDeinterleaver GsmDeinterleaver;

/* The last bursts of a control or packet channel as soft bits, the latest one at the end. */
struct GsmDeinterleaver {
    uint8_t bursts[GSM_XCCH_BLOCK_BURSTS][GSM_BURST_DATA_BITS];
};

typedef struct GsmInterleaver GsmInterleaver;

/* The bursts of the block of a control channel that is being sent. */
struct GsmInterleaver {
    uint8_t bursts[GSM_XCCH_BLOCK_BURSTS][GSM_BURST_DATA_BITS];
    int position;
};

typedef struct GsmPacketTransmission GsmPacketTransmission;

/* The bursts of the block that is being sent in a timeslot of a packet channel. */
struct GsmPacketTransmission {
    GSMUplinkBurst bursts[GSM_XCCH_BLOCK_BURSTS];
    int position;
};

typedef struct GsmTransmission GsmTransmission;

struct GsmTransmission {
    int64_t start_ns;
    GSMUplinkBurst burst;
};

typedef struct GsmReception GsmReception;

struct GsmReception {
    uint8_t channel;
    uint8_t timeslot;
    uint8_t tsc;
    bool is_packet;
    bool has_data;
    bool is_early;
    bool is_facch_end;
    bool is_amr_indication;
    bool is_ciphered;
    uint16_t seq;
    int half_search_quarter_symbols;
    uint32_t metrics;
    uint32_t data;
    /* Only for the packet channels, a word per timeslot. */
    uint32_t usf;
    uint32_t burst_status;
    int64_t middle_ns;
    int64_t end_ns;
};

struct MdspGsm {
    QcomMdsp *dsp;
    QEMUTimer *commands_timer;
    int64_t frame_start_ns;
    GArray *sbi_accesses;
    GsmAcquisition acquisition;
    GArray *receptions;
    GArray *transmissions;
    GsmDeinterleaver xcch;
    GsmDeinterleaver bcch_list;
    GsmInterleaver xcch_tx;
    TrafficChannel traffic;
    GsmDeinterleaver pdch[GSM_TIMESLOTS];
    GsmDeinterleaver ptcch;
    /* The USF of the last block of each timeslot, it grants the next uplink block. */
    uint8_t usf[GSM_TIMESLOTS];
    GsmPacketTransmission pdch_tx[GSM_TIMESLOTS];
    /* The ARM starts the A5 cipher for a frame when it writes the commands of that frame. */
    QcomA5Keystream keystream;
    bool is_rx_ciphered;
    bool is_tx_ciphered;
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

static int64_t gsm_get_commands_end_ns(MdspGsm *gsm) {
    return gsm->frame_start_ns + GSM_QUARTER_SYMBOLS_TO_NS(GSM_COMMANDS_QUARTER_SYMBOL);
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
    int64_t end_ns = gsm_get_commands_end_ns(gsm);
    guint count = 0;

    g_array_sort(gsm->sbi_accesses, gsm_compare_sbi_accesses);
    while (count < gsm->sbi_accesses->len) {
        const GsmSbiAccess *access = &g_array_index(gsm->sbi_accesses, GsmSbiAccess, count);

        if (access->time_ns > end_ns)
            break;
        gsm_execute_sbi_access(gsm, access);
        count++;
    }
    g_array_remove_range(gsm->sbi_accesses, 0, count);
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

static uint32_t gsm_measure_energy(MdspGsm *gsm, int64_t middle_ns) {
    int64_t start_ns = middle_ns - GSM_QUARTER_SYMBOLS_TO_NS(GSM_HALF_MEASURE_QUARTER_SYMBOLS);
    uint64_t energy = 0;

    for (int i = 0; i < GSM_MEASURE_SYMBOLS; i++) {
        int64_t time_ns = start_ns + GSM_QUARTER_SYMBOLS_TO_NS(i * GSM_QUARTERS_PER_SYMBOL);
        IQSample sample = iq_bus_read(gsm->dsp->rx_bus, time_ns, i);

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

static bool gsm_receive_burst(
    MdspGsm *gsm,
    int64_t start_ns,
    int starts_count,
    const GSMBurst *reference,
    const GsmTraining *training,
    GSMBurst *burst,
    size_t *start
) {
    int samples_count = GSM_DEMOD_BURST_SAMPLES + starts_count - 1;
    g_autofree IQSample *samples = g_new(IQSample, samples_count);

    for (int i = 0; i < samples_count; i++)
        samples[i] = iq_bus_read(gsm->dsp->rx_bus, start_ns + GSM_QUARTER_SYMBOLS_TO_NS(i), i);
    return gsm_demod_burst(samples, starts_count, reference, training, burst, start);
}

/* The information of the SCH in the order of 44.018 9.1.30, the first octet in the lower half of the first word. */
static bool gsm_receive_sch(MdspGsm *gsm, int64_t start_ns, int starts_count, size_t *start, uint16_t *data) {
    GSMBurst reference;
    GSMBurst burst;
    uint8_t bsic;
    uint32_t frame_number;

    gsm_sch_burst(&reference, 0, 1);
    gsm_receive_burst(gsm, start_ns, starts_count, &reference, &gsm_sch_training, &burst, start);
    if (!gsm_sch_decode(&burst, &bsic, &frame_number)) {
        memset(data, 0, GSM_SCH_DATA_WORDS * sizeof(*data));
        return false;
    }

    uint32_t information = gsm_sch_information(bsic, frame_number);

    data[0] = information & 0xFFFF;
    data[1] = information >> 16;
    DEBUG_LOG(&gsm->dsp->dbg, "GSM SCH: BSIC %02X, frame %u\n", bsic, frame_number);
    return true;
}

static uint32_t gsm_get_ring_record(MdspGsm *gsm, uint32_t ring, uint32_t write_index, int words) {
    uint16_t index = mdsp_read16(gsm->dsp, write_index);

    return ring + (index % GSM_RING_RECORDS) * words * 2;
}

static void gsm_publish_ring_record(MdspGsm *gsm, uint32_t write_index) {
    mdsp_write16(gsm->dsp, write_index, mdsp_read16(gsm->dsp, write_index) + 1);
}

/* The frequency errors are zero, because the carriers of the network and of the receiver are exact. */
static void gsm_publish_fcch(MdspGsm *gsm, uint32_t position) {
    uint32_t record = gsm_get_ring_record(gsm, GSM_CELL_FCCH_RING, GSM_CELL_FCCH_WRITE_INDEX, GSM_FCCH_RECORD_WORDS);

    DEBUG_LOG(&gsm->dsp->dbg, "GSM FCCH at %u\n", position);
    gsm_write_word(gsm, record, 0, gsm->acquisition.fcch_id);
    gsm_write_word(gsm, record, 1, position >> 16);
    gsm_write_word(gsm, record, 2, position & 0xFFFF);
    for (int i = 3; i < 6; i++)
        gsm_write_word(gsm, record, i, 0);
    gsm_write_word(gsm, record, 6, GSM_FCCH_SNR);
    gsm_publish_ring_record(gsm, GSM_CELL_FCCH_WRITE_INDEX);
}

static void gsm_publish_sch(MdspGsm *gsm) {
    GsmAcquisition *acquisition = &gsm->acquisition;
    uint32_t record = gsm_get_ring_record(gsm, GSM_CELL_SCH_RING, GSM_CELL_SCH_WRITE_INDEX, GSM_SCH_RECORD_WORDS);
    uint32_t first = acquisition->sch_position - GSM_SCH_SEARCH_QUARTER_SYMBOLS;
    uint16_t data[GSM_SCH_DATA_WORDS];
    size_t start;
    bool is_valid = gsm_receive_sch(gsm, acquisition->start_ns + GSM_QUARTER_SYMBOLS_TO_NS(first),
        2 * GSM_SCH_SEARCH_QUARTER_SYMBOLS + 1, &start, data);
    uint32_t position = first + start;

    DEBUG_LOG(&gsm->dsp->dbg, "GSM SCH at %u: %s\n", position, is_valid ? "valid" : "CRC error");
    for (int i = 0; i < GSM_SCH_RECORD_WORDS; i++)
        gsm_write_word(gsm, record, i, 0);
    gsm_write_word(gsm, record, 0, acquisition->fcch_id);
    gsm_write_word(gsm, record, 1, is_valid ? GSM_STATUS_CRC_OK : 0);
    gsm_write_word(gsm, record, 4, GSM_SCH_DATA_WORDS);
    gsm_write_word(gsm, record, 5, data[0]);
    gsm_write_word(gsm, record, 6, data[1]);
    gsm_write_word(gsm, record, 7, position >> 16);
    gsm_write_word(gsm, record, 8, position & 0xFFFF);
    gsm_publish_ring_record(gsm, GSM_CELL_SCH_WRITE_INDEX);
}

static void gsm_handle_fcch(MdspGsm *gsm) {
    GsmAcquisition *acquisition = &gsm->acquisition;
    int64_t start = (int64_t) acquisition->position - GSM_TONE_DETECTION_SYMBOLS * GSM_QUARTERS_PER_SYMBOL;
    uint32_t fcch = MAX(start, 0);

    acquisition->fcch_id++;
    acquisition->is_sch_expected = acquisition->has_sch_decoding;
    acquisition->sch_position = fcch + GSM_FRAME_QUARTER_SYMBOLS;
    gsm_publish_fcch(gsm, fcch);
}

static void gsm_search_cell(MdspGsm *gsm, int64_t end_ns) {
    GsmAcquisition *acquisition = &gsm->acquisition;
    int64_t search_end_ns = MIN(end_ns, qemu_clock_get_ns(QEMU_CLOCK_VIRTUAL));
    int64_t time_ns = acquisition->start_ns + GSM_QUARTER_SYMBOLS_TO_NS(acquisition->position);

    while (time_ns <= search_end_ns) {
        IQSample sample = iq_bus_read(gsm->dsp->rx_bus, time_ns, acquisition->position / GSM_QUARTERS_PER_SYMBOL);
        uint32_t sch_end = acquisition->sch_position + GSM_SCH_SEARCH_QUARTER_SYMBOLS + GSM_DEMOD_BURST_SAMPLES;

        if (gsm_tone_detector_put(&acquisition->detector, sample))
            gsm_handle_fcch(gsm);
        if (acquisition->is_sch_expected && acquisition->position == sch_end) {
            acquisition->is_sch_expected = false;
            gsm_publish_sch(gsm);
        }
        acquisition->position += GSM_QUARTERS_PER_SYMBOL;
        time_ns = acquisition->start_ns + GSM_QUARTER_SYMBOLS_TO_NS(acquisition->position);
    }
}

/* Nothing was received while the clock of the DSP was off. */
static void gsm_resume_acquisition(MdspGsm *gsm) {
    GsmAcquisition *acquisition = &gsm->acquisition;
    int64_t elapsed_ns = qemu_clock_get_ns(QEMU_CLOCK_VIRTUAL) - acquisition->start_ns;
    int64_t symbols = MAX(elapsed_ns, 0) * 13 / (12000 * GSM_QUARTERS_PER_SYMBOL);

    acquisition->is_interrupted = false;
    acquisition->is_sch_expected = false;
    acquisition->detector = (GsmToneDetector) { 0 };
    acquisition->position = symbols * GSM_QUARTERS_PER_SYMBOL;
}

static void gsm_start_acquisition(MdspGsm *gsm, uint32_t command) {
    gsm->acquisition = (GsmAcquisition) {
        .is_active = true,
        .has_sch_decoding = gsm_read_word(gsm, command, GSM_ACQUISITION_DECODE_SCH) != 0,
        .start_ns = gsm_read_time(gsm, command, gsm_commands[GSM_CMD_START_ACQUISITION].time),
        .fcch_id = gsm->acquisition.fcch_id,
    };
}

static void gsm_stop_acquisition(MdspGsm *gsm, uint32_t command) {
    if (gsm->acquisition.is_active)
        gsm_search_cell(gsm, gsm_read_time(gsm, command, gsm_commands[GSM_CMD_STOP_ACQUISITION].time));
    gsm->acquisition.is_active = false;
}

/* The start of the first burst that a reception looks for. */
static int64_t gsm_get_search_start_ns(const GsmReception *reception) {
    return reception->middle_ns -
        GSM_QUARTER_SYMBOLS_TO_NS(GSM_HALF_BURST_QUARTER_SYMBOLS + reception->half_search_quarter_symbols);
}

static void gsm_publish_data(
    MdspGsm *gsm,
    const GsmReception *reception,
    uint16_t status,
    uint16_t quality,
    const uint16_t *data,
    int words
) {
    gsm_write_word(gsm, reception->data, GSM_DATA_STATUS, status);
    gsm_write_word(gsm, reception->data, GSM_DATA_QUALITY, quality);
    gsm_write_word(gsm, reception->data, GSM_DATA_SPEECH_QUALITY, quality);
    for (int i = 0; i < words; i++)
        gsm_write_word(gsm, reception->data, GSM_DATA_HEADER_WORDS + i, data[i]);
    gsm_publish_answer(gsm, reception->data, reception->seq, GSM_DATA_HEADER_WORDS + words);
}

static int gsm_finish_sch_reception(MdspGsm *gsm, const GsmReception *reception) {
    int half_search = reception->half_search_quarter_symbols;
    uint16_t data[GSM_SCH_DATA_WORDS];
    size_t start;
    bool is_valid = gsm_receive_sch(gsm, gsm_get_search_start_ns(reception), 2 * half_search + 1, &start, data);

    if (reception->has_data)
        gsm_publish_data(gsm, reception, is_valid ? GSM_STATUS_CRC_OK : 0, 0, data, GSM_SCH_DATA_WORDS);
    return is_valid ? half_search - (int) start : 0;
}

static void gsm_deinterleaver_clear(GsmDeinterleaver *deinterleaver) {
    memset(deinterleaver->bursts, GSM_SOFT_BIT_UNKNOWN, sizeof(deinterleaver->bursts));
}

static void gsm_deinterleaver_add(GsmDeinterleaver *deinterleaver, const uint8_t soft_bits[GSM_BURST_DATA_BITS]) {
    memmove(deinterleaver->bursts[0], deinterleaver->bursts[1],
        sizeof(deinterleaver->bursts) - sizeof(deinterleaver->bursts[0]));
    memcpy(deinterleaver->bursts[GSM_XCCH_BLOCK_BURSTS - 1], soft_bits, GSM_BURST_DATA_BITS);
}

static size_t gsm_get_ciphered_position(size_t bit) {
    return bit < GSM_STEALING_FLAGS_POSITION ? bit : bit + GSM_STEALING_FLAGS_COUNT;
}

static void gsm_decipher_soft_bits(MdspGsm *gsm, uint8_t soft_bits[GSM_BURST_DATA_BITS]) {
    for (size_t i = 0; i < GSM_A5_BURST_BITS; i++) {
        uint8_t *soft_bit = &soft_bits[gsm_get_ciphered_position(i)];

        if (gsm->keystream.downlink[i])
            *soft_bit = GSM_SOFT_BIT_ONE - *soft_bit;
    }
}

static int gsm_get_coding_scheme(size_t length) {
    for (int i = 0; i < ARRAY_SIZE(gsm_packet_block_bytes); i++) {
        if (gsm_packet_block_bytes[i] == length)
            return i;
    }
    g_assert_not_reached();
}

/* An early decoding comes one burst before the end of the block. */
static void gsm_publish_xcch_block(
    MdspGsm *gsm,
    const GsmReception *reception,
    const GsmDeinterleaver *deinterleaver
) {
    uint8_t bursts[GSM_XCCH_BLOCK_BURSTS][GSM_BURST_DATA_BITS];
    uint8_t block[GSM_XCCH_DATA_WORDS * 2] = { 0 };
    uint16_t data[GSM_XCCH_DATA_WORDS];
    uint16_t quality = 0;
    int bursts_count = GSM_XCCH_BLOCK_BURSTS - (reception->is_early ? 1 : 0);

    memset(bursts, GSM_SOFT_BIT_UNKNOWN, sizeof(bursts));
    memcpy(bursts, deinterleaver->bursts[GSM_XCCH_BLOCK_BURSTS - bursts_count], bursts_count * GSM_BURST_DATA_BITS);

    bool is_valid = gsm_xcch_decode(bursts, block);

    if (is_valid) {
        uint8_t expected[GSM_XCCH_BLOCK_BURSTS][GSM_BURST_DATA_BITS];

        gsm_xcch_encode(block, expected);
        quality = gsm_get_quality(bursts, expected, bursts_count);
    }
    for (int i = 0; i < GSM_XCCH_DATA_WORDS; i++)
        data[i] = lduw_le_p(&block[i * 2]);
    DEBUG_LOG(&gsm->dsp->dbg, "GSM block %04X: %s, %02X %02X %02X\n", reception->seq, is_valid ? "valid" : "CRC error",
        block[0], block[1], block[2]);

    uint16_t status = reception->timeslot << GSM_PACKET_STATUS_TIMESLOT_SHIFT;

    if (is_valid)
        status |= GSM_STATUS_CRC_OK;
    gsm_publish_data(gsm, reception, status, quality, data, GSM_XCCH_DATA_WORDS);
}

static void gsm_publish_traffic_block(MdspGsm *gsm, const GsmReception *reception) {
    TrafficBlock block;

    traffic_channel_decode(&gsm->traffic, reception->channel, reception->is_facch_end, reception->is_amr_indication,
        &block);
    DEBUG_LOG(&gsm->dsp->dbg, "GSM traffic block %04X: channel %02X, status %04X, quality %04X, %04X %04X %04X\n",
        reception->seq, reception->channel, block.status, block.quality, block.data[0], block.data[1], block.data[2]);
    gsm_publish_data(gsm, reception, block.status, block.quality, block.data, ARRAY_SIZE(block.data));
}

/* A burst that is not found has only unknown bits. Returns the time error. */
static int gsm_receive_normal_burst(
    MdspGsm *gsm,
    const GsmReception *reception,
    uint8_t soft_bits[GSM_BURST_DATA_BITS]
) {
    static const uint8_t no_data[GSM_BURST_DATA_BITS];
    int half_search = reception->half_search_quarter_symbols;
    GSMBurst reference;
    GSMBurst burst;
    size_t start;

    gsm_normal_burst(&reference, reception->tsc, no_data);

    if (!gsm_receive_burst(gsm, gsm_get_search_start_ns(reception), 2 * half_search + 1, &reference,
        &gsm_normal_training, &burst, &start)) {
        memset(soft_bits, GSM_SOFT_BIT_UNKNOWN, GSM_BURST_DATA_BITS);
        return 0;
    }
    gsm_burst_data(&burst, soft_bits);
    if (reception->is_ciphered)
        gsm_decipher_soft_bits(gsm, soft_bits);
    return half_search - (int) start;
}

static int gsm_finish_xcch_reception(
    MdspGsm *gsm,
    const GsmReception *reception,
    GsmDeinterleaver *deinterleaver
) {
    uint8_t soft_bits[GSM_BURST_DATA_BITS];
    int time_error = gsm_receive_normal_burst(gsm, reception, soft_bits);

    gsm_deinterleaver_add(deinterleaver, soft_bits);
    if (reception->has_data)
        gsm_publish_xcch_block(gsm, reception, deinterleaver);
    return time_error;
}

static int gsm_finish_traffic_reception(MdspGsm *gsm, const GsmReception *reception) {
    uint8_t soft_bits[GSM_BURST_DATA_BITS];
    int time_error = gsm_receive_normal_burst(gsm, reception, soft_bits);

    traffic_channel_add_burst(&gsm->traffic, soft_bits);
    if (reception->has_data)
        gsm_publish_traffic_block(gsm, reception);
    return time_error;
}

static void gsm_publish_timeslot_word(MdspGsm *gsm, const GsmReception *reception, uint32_t answer, uint16_t value) {
    gsm_write_word(gsm, answer, 2 + reception->timeslot, value);
    gsm_publish_answer(gsm, answer, reception->seq, GSM_TIMESLOT_WORDS);
}

/* The USF is only known if the whole block is valid. */
static void gsm_publish_packet_block(MdspGsm *gsm, const GsmReception *reception) {
    uint8_t block[ROUND_UP(GSM_PDTCH_BLOCK_BYTES_MAX, 2)] = { 0 };
    uint16_t data[ARRAY_SIZE(block) / 2];
    const uint8_t (*received)[GSM_BURST_DATA_BITS] = gsm->pdch[reception->timeslot].bursts;
    size_t length = gsm_pdtch_decode(received, block);
    int words = DIV_ROUND_UP(length ? length : GSM_XCCH_BLOCK_BYTES, 2);
    uint16_t status = reception->timeslot << GSM_PACKET_STATUS_TIMESLOT_SHIFT;
    uint16_t quality = 0;

    if (length) {
        uint8_t expected[GSM_XCCH_BLOCK_BURSTS][GSM_BURST_DATA_BITS];

        gsm_pdtch_encode(block, length, expected);
        quality = gsm_get_quality(received, expected, GSM_XCCH_BLOCK_BURSTS);
        status |= GSM_STATUS_CRC_OK | (gsm_get_coding_scheme(length) << GSM_PACKET_STATUS_CODING_SCHEME_SHIFT);
        gsm->usf[reception->timeslot] = block[0] & GSM_USF_MASK;
    }
    DEBUG_LOG(&gsm->dsp->dbg, "GPRS block %04X, timeslot %u: %zu octets, %02X %02X %02X\n", reception->seq,
        reception->timeslot, length, block[0], block[1], block[2]);

    for (int i = 0; i < words; i++)
        data[i] = lduw_le_p(&block[i * 2]);
    gsm_publish_data(gsm, reception, status, quality, data, words);
    gsm_publish_timeslot_word(gsm, reception, reception->usf,
        length ? GSM_USF_VALID | gsm->usf[reception->timeslot] : 0);
}

/* 45.003 5.2: the PTCCH is coded like CS-1. Its bursts are 26 frames apart, with blocks of the PDTCH between them. */
static int gsm_finish_ptcch_reception(MdspGsm *gsm, const GsmReception *reception) {
    int time_error = gsm_finish_xcch_reception(gsm, reception, &gsm->ptcch);

    gsm_publish_timeslot_word(gsm, reception, reception->burst_status, 0);
    return time_error;
}

static int gsm_finish_packet_reception(MdspGsm *gsm, const GsmReception *reception) {
    uint8_t soft_bits[GSM_BURST_DATA_BITS];
    int time_error = gsm_receive_normal_burst(gsm, reception, soft_bits);

    gsm_deinterleaver_add(&gsm->pdch[reception->timeslot], soft_bits);
    gsm->usf[reception->timeslot] = GSM_USF_NONE;
    if (reception->has_data)
        gsm_publish_packet_block(gsm, reception);
    gsm_publish_timeslot_word(gsm, reception, reception->burst_status, 0);
    return time_error;
}

static void gsm_finish_reception(MdspGsm *gsm, const GsmReception *reception) {
    uint32_t energy = gsm_measure_energy(gsm, reception->middle_ns);
    int time_error = 0;

    switch (reception->channel) {
        case GSM_CHANNEL_TCH_FS:
        case GSM_CHANNEL_TCH_EFS:
        case GSM_CHANNEL_TCH_F96:
        case GSM_CHANNEL_TCH_F144:
        case GSM_CHANNEL_TCH_HS:
        case GSM_CHANNEL_TCH_AFS:
        case GSM_CHANNEL_TCH_AHS:
            time_error = gsm_finish_traffic_reception(gsm, reception);
            break;
        case GSM_CHANNEL_XCCH:
            time_error = reception->is_packet ? gsm_finish_ptcch_reception(gsm, reception) :
                gsm_finish_xcch_reception(gsm, reception, &gsm->xcch);
            break;
        case GSM_CHANNEL_BCCH_LIST:
            time_error = gsm_finish_xcch_reception(gsm, reception, &gsm->bcch_list);
            break;
        case GSM_CHANNEL_SCH:
            time_error = gsm_finish_sch_reception(gsm, reception);
            break;
        case GSM_CHANNEL_PDTCH_RX:
            time_error = gsm_finish_packet_reception(gsm, reception);
            break;
        default:
            DEBUG_UNIMP(&gsm->dsp->dbg, "GSM reception of the channel %02X\n", reception->channel);
            break;
    }
    DEBUG_LOG(&gsm->dsp->dbg, "GSM reception %04X: channel %02X, energy %u, time error %d\n", reception->seq,
        reception->channel, energy, time_error);

    for (int i = 2; i < GSM_METRICS_WORDS; i++)
        gsm_write_word(gsm, reception->metrics, i, 0);
    gsm_write_word(gsm, reception->metrics, GSM_METRICS_TIMESLOT, reception->timeslot);
    gsm_write_energy(gsm, reception->metrics + GSM_METRICS_ENERGY * 2, energy);
    gsm_write_word(gsm, reception->metrics, GSM_METRICS_TIME_ERROR, time_error);
    gsm_write_word(gsm, reception->metrics, GSM_METRICS_SNR, GSM_BURST_SNR);
    gsm_publish_answer(gsm, reception->metrics, reception->seq, GSM_METRICS_WORDS);
}

/* A reception that ends in the next frame stays in the queue. */
static void gsm_finish_receptions(MdspGsm *gsm) {
    int64_t end_ns = gsm_get_commands_end_ns(gsm);
    guint i = 0;

    while (i < gsm->receptions->len) {
        const GsmReception *reception = &g_array_index(gsm->receptions, GsmReception, i);

        if (reception->end_ns > end_ns) {
            i++;
            continue;
        }
        gsm_finish_reception(gsm, reception);
        g_array_remove_index(gsm->receptions, i);
    }
}

static void gsm_add_reception(MdspGsm *gsm, uint32_t command, uint16_t seq) {
    uint16_t channel_flags = gsm_read_word(gsm, command, 1);
    uint16_t flags = gsm_read_word(gsm, command, 2);
    int half_search = (flags >> GSM_RX_SEARCH_SYMBOLS_SHIFT) * GSM_QUARTERS_PER_SYMBOL / 2;
    int64_t middle_ns = gsm_read_time(gsm, command, GSM_RX_TIME);
    uint8_t channel = channel_flags & GSM_RX_CHANNEL;
    GsmReception reception = {
        .channel = channel,
        .tsc = (flags & GSM_RX_TSC) >> GSM_RX_TSC_SHIFT,
        .has_data = flags & GSM_RX_DECODE,
        .is_early = channel_flags & GSM_RX_EARLY_DECODE,
        .is_facch_end = channel_flags & GSM_RX_FACCH_END,
        .is_amr_indication = channel_flags & GSM_RX_AMR_INDICATION,
        .is_ciphered = gsm->is_rx_ciphered && channel != GSM_CHANNEL_BCCH_LIST,
        .seq = seq,
        .half_search_quarter_symbols = half_search,
        .metrics = gsm_read_pointer(gsm, command, 3),
        .data = gsm_read_pointer(gsm, command, 4),
        .middle_ns = middle_ns,
        .end_ns = middle_ns + GSM_QUARTER_SYMBOLS_TO_NS(GSM_HALF_BURST_QUARTER_SYMBOLS + half_search),
    };

    g_array_append_val(gsm->receptions, reception);
}

static void gsm_add_packet_receptions(MdspGsm *gsm, uint32_t command, uint16_t seq) {
    uint16_t flags = gsm_read_word(gsm, command, 2);
    int half_search = (flags >> GSM_RX_SEARCH_SYMBOLS_SHIFT) * GSM_QUARTERS_PER_SYMBOL / 2;
    bool has_data = (flags & GSM_RX_DECODE) && gsm_read_word(gsm, command, 6) != GSM_PACKET_RX_NO_DATA;
    int count = MIN(gsm_read_word(gsm, command, 10), GSM_PACKET_MAX_TIMESLOTS);

    for (int i = 0; i < count; i++) {
        int entry = GSM_PACKET_RX_ENTRIES + i * GSM_PACKET_RX_ENTRY_WORDS;
        int64_t middle_ns = gsm_read_time(gsm, command, entry + 1);
        GsmReception reception = {
            .channel = gsm_read_word(gsm, command, 1),
            .timeslot = gsm_read_word(gsm, command, entry) % GSM_TIMESLOTS,
            .is_packet = true,
            .tsc = (flags & GSM_RX_TSC) >> GSM_RX_TSC_SHIFT,
            .has_data = has_data,
            .seq = seq,
            .half_search_quarter_symbols = half_search,
            .metrics = gsm_read_pointer(gsm, command, 5) + i * GSM_METRICS_WORDS * 2,
            .data = gsm_read_pointer(gsm, command, 6) + i * GSM_PACKET_DATA_WORDS * 2,
            .usf = gsm_read_pointer(gsm, command, 4),
            .burst_status = gsm_read_pointer(gsm, command, 3),
            .middle_ns = middle_ns,
            .end_ns = middle_ns + GSM_QUARTER_SYMBOLS_TO_NS(GSM_HALF_BURST_QUARTER_SYMBOLS + half_search),
        };

        g_array_append_val(gsm->receptions, reception);
    }
}

static void gsm_add_transmission(MdspGsm *gsm, int64_t time_ns, const GSMUplinkBurst *burst) {
    GsmTransmission transmission = {
        .start_ns = time_ns + GSM_QUARTER_SYMBOLS_TO_NS(GSM_TX_BURST_DELAY_QUARTER_SYMBOLS),
        .burst = *burst,
    };

    g_array_append_val(gsm->transmissions, transmission);
}

static void gsm_transmit_burst(MdspGsm *gsm, const GsmTransmission *transmission) {
    for (int i = 0; i < GSM_BURST_BITS; i++) {
        uint8_t soft_bit = transmission->burst.soft_bits[GSM_UPLINK_LEAD_SYMBOLS + i];

        if (soft_bit != GSM_SOFT_BIT_UNKNOWN) {
            iq_bus_transmit(gsm->dsp->tx_bus,
                transmission->start_ns + GSM_QUARTER_SYMBOLS_TO_NS(i * GSM_QUARTERS_PER_SYMBOL),
                soft_bit == GSM_SOFT_BIT_ONE);
        }
    }
}

/* A burst that starts in the next frame stays in the queue, because the transmitter is not set up for it yet. */
static void gsm_finish_transmissions(MdspGsm *gsm) {
    int64_t next_frame_ns = gsm->frame_start_ns + GSM_QUARTER_SYMBOLS_TO_NS(GSM_FRAME_QUARTER_SYMBOLS);
    guint i = 0;

    while (i < gsm->transmissions->len) {
        const GsmTransmission *transmission = &g_array_index(gsm->transmissions, GsmTransmission, i);

        if (transmission->start_ns >= next_frame_ns) {
            i++;
            continue;
        }
        gsm_transmit_burst(gsm, transmission);
        g_array_remove_index(gsm->transmissions, i);
    }
}

static void gsm_transmit_access_burst(MdspGsm *gsm, uint32_t command) {
    uint32_t data = gsm_read_pointer(gsm, command, 4);
    uint8_t bsic = gsm_read_word(gsm, command, 2) >> GSM_TX_BSIC_SHIFT;
    uint8_t ra = gsm_read_word(gsm, data, GSM_TX_DATA_HEADER_WORDS);
    uint8_t coded[GSM_RACH_CODED_BITS];
    GSMUplinkBurst burst;

    DEBUG_LOG(&gsm->dsp->dbg, "GSM access burst %02X, BSIC %02X\n", ra, bsic);
    gsm_rach_encode(ra, bsic, coded);
    gsm_uplink_access_burst(&burst, coded);
    gsm_add_transmission(gsm, gsm_read_time(gsm, command, GSM_TX_TIME), &burst);
}

static void gsm_start_xcch_transmission(MdspGsm *gsm, uint32_t data) {
    uint8_t block[GSM_XCCH_DATA_WORDS * 2];

    for (int i = 0; i < GSM_XCCH_DATA_WORDS; i++)
        stw_le_p(&block[i * 2], gsm_read_word(gsm, data, GSM_TX_DATA_HEADER_WORDS + i));
    DEBUG_LOG(&gsm->dsp->dbg, "GSM transmission of the block %02X %02X %02X %02X %02X\n",
        block[0], block[1], block[2], block[3], block[4]);
    gsm_xcch_encode(block, gsm->xcch_tx.bursts);
    gsm->xcch_tx.position = 0;
}

static void gsm_transmit_normal_burst(MdspGsm *gsm, uint32_t command, uint8_t data[GSM_BURST_DATA_BITS]) {
    uint16_t flags = gsm_read_word(gsm, command, 2);
    GSMBurst burst;
    GSMUplinkBurst uplink_burst;

    if (gsm->is_tx_ciphered) {
        for (size_t i = 0; i < GSM_A5_BURST_BITS; i++)
            data[gsm_get_ciphered_position(i)] ^= gsm->keystream.uplink[i];
    }
    gsm_normal_burst(&burst, (flags & GSM_TX_TSC) >> GSM_TX_TSC_SHIFT, data);
    gsm_uplink_normal_burst(&uplink_burst, &burst, 0);
    gsm_add_transmission(gsm, gsm_read_time(gsm, command, GSM_TX_TIME), &uplink_burst);
}

/* The command of the first burst brings the block. */
static void gsm_transmit_xcch_burst(MdspGsm *gsm, uint32_t command) {
    GsmInterleaver *interleaver = &gsm->xcch_tx;

    if (gsm_read_word(gsm, command, 2) & GSM_TX_HAS_DATA)
        gsm_start_xcch_transmission(gsm, gsm_read_pointer(gsm, command, 4));
    if (interleaver->position == GSM_XCCH_BLOCK_BURSTS) {
        DEBUG_GUEST_ERROR(&gsm->dsp->dbg, "GSM transmission without data\n");
        return;
    }
    gsm_transmit_normal_burst(gsm, command, interleaver->bursts[interleaver->position]);
    interleaver->position++;
}

static void gsm_start_traffic_transmission(MdspGsm *gsm, uint8_t channel, uint32_t buffer) {
    uint16_t data[TRAFFIC_TX_WORDS];

    for (int i = 0; i < TRAFFIC_TX_WORDS; i++)
        data[i] = gsm_read_word(gsm, buffer, GSM_TX_TRAFFIC_DATA + i);
    DEBUG_LOG(&gsm->dsp->dbg, "GSM transmission of a traffic block: channel %02X, %04X %04X %04X %04X\n", channel,
        data[0], data[1], data[2], data[3]);
    if (!traffic_channel_encode(&gsm->traffic, channel, data))
        DEBUG_GUEST_ERROR(&gsm->dsp->dbg, "GSM transmission of a wrong frame, header %04X %04X\n", data[0], data[1]);
}

static void gsm_transmit_traffic_burst(MdspGsm *gsm, uint8_t channel, uint32_t command) {
    uint8_t data[GSM_BURST_DATA_BITS];

    if (gsm_read_word(gsm, command, 2) & GSM_TX_HAS_DATA)
        gsm_start_traffic_transmission(gsm, channel, gsm_read_pointer(gsm, command, 4));
    if (!traffic_channel_take_burst(&gsm->traffic, data)) {
        DEBUG_GUEST_ERROR(&gsm->dsp->dbg, "GSM transmission without data\n");
        return;
    }
    gsm_transmit_normal_burst(gsm, command, data);
}

static void gsm_transmit(MdspGsm *gsm, uint32_t command) {
    uint16_t channel = gsm_read_word(gsm, command, 1);

    switch (channel) {
        case GSM_CHANNEL_TCH_FS:
        case GSM_CHANNEL_TCH_EFS:
        case GSM_CHANNEL_TCH_F96:
        case GSM_CHANNEL_TCH_F144:
        case GSM_CHANNEL_FACCH_FS:
        case GSM_CHANNEL_TCH_F96_WITH_FACCH:
        case GSM_CHANNEL_TCH_F144_WITH_FACCH:
        case GSM_CHANNEL_TCH_HS:
        case GSM_CHANNEL_TCH_AFS:
        case GSM_CHANNEL_TCH_AHS:
        case GSM_CHANNEL_FACCH_HS:
        case GSM_CHANNEL_FACCH_AFS:
        case GSM_CHANNEL_FACCH_AHS:
            gsm_transmit_traffic_burst(gsm, channel, command);
            break;
        case GSM_CHANNEL_XCCH:
            gsm_transmit_xcch_burst(gsm, command);
            break;
        case GSM_CHANNEL_RACH:
            gsm_transmit_access_burst(gsm, command);
            break;
        default:
            DEBUG_UNIMP(&gsm->dsp->dbg, "GSM transmission of the channel %02X\n", channel);
            break;
    }
}

/* The registers and the memory of the DSP are not known, every word reads zero. */
static void gsm_answer_peek(MdspGsm *gsm, uint32_t command, uint16_t word1, int words) {
    uint32_t answer = gsm_read_pointer(gsm, command, 1);

    DEBUG_UNIMP(&gsm->dsp->dbg, "GSM read of the DSP, port %04X\n", gsm_read_word(gsm, command, 3));
    for (int i = 2; i < words; i++)
        gsm_write_word(gsm, answer, i, 0);
    gsm_publish_answer(gsm, answer, word1, words);
}

static void gsm_encode_packet_block(MdspGsm *gsm, uint32_t buffer, int coding_scheme, uint8_t tsc, uint8_t timeslot) {
    size_t length = gsm_packet_block_bytes[coding_scheme];
    uint8_t block[ROUND_UP(GSM_PDTCH_BLOCK_BYTES_MAX, 2)] = { 0 };
    uint8_t data[GSM_XCCH_BLOCK_BURSTS][GSM_BURST_DATA_BITS];

    for (int i = 0; i < DIV_ROUND_UP(length, 2); i++)
        stw_le_p(&block[i * 2], gsm_read_word(gsm, buffer, GSM_TX_DATA_HEADER_WORDS + i));
    DEBUG_LOG(&gsm->dsp->dbg, "GPRS transmission of the block CS-%d, timeslot %u: %02X %02X %02X %02X\n",
        coding_scheme + 1, timeslot, block[0], block[1], block[2], block[3]);

    gsm_pdtch_encode(block, length, data);
    for (int i = 0; i < GSM_XCCH_BLOCK_BURSTS; i++) {
        GSMBurst burst;

        gsm_normal_burst(&burst, tsc, data[i]);
        gsm_uplink_normal_burst(&gsm->pdch_tx[timeslot].bursts[i], &burst, 0);
    }
}

/*
 * 44.060 11.2.2: an acknowledgement may be four identical access bursts instead of a block. The PTCCH uses only one of
 * them. 44.004 7.9: a message of 11 bits has its lower 3 bits in the second octet.
 */
static void gsm_encode_packet_access_bursts(
    MdspGsm *gsm,
    uint32_t buffer,
    bool is_extended,
    uint8_t bsic,
    uint8_t timeslot
) {
    uint16_t octets = gsm_read_word(gsm, buffer, GSM_TX_DATA_HEADER_WORDS);
    uint8_t coded[GSM_RACH_CODED_BITS];

    if (is_extended) {
        uint16_t message = ((octets & 0xFF) << 3) | ((octets >> 8) & 7);

        DEBUG_LOG(&gsm->dsp->dbg, "GPRS access bursts %03X of 11 bits, timeslot %u\n", message, timeslot);
        gsm_rach_extended_encode(message, bsic, coded);
    } else {
        uint8_t message = octets & 0xFF;

        DEBUG_LOG(&gsm->dsp->dbg, "GPRS access bursts %02X, timeslot %u\n", message, timeslot);
        gsm_rach_encode(message, bsic, coded);
    }
    for (int i = 0; i < GSM_XCCH_BLOCK_BURSTS; i++)
        gsm_uplink_access_burst(&gsm->pdch_tx[timeslot].bursts[i], coded);
}

static void gsm_start_packet_transmission(MdspGsm *gsm, uint32_t command, uint32_t buffer, uint8_t timeslot) {
    uint16_t flags = gsm_read_word(gsm, command, 1);
    uint8_t channel = gsm_read_word(gsm, buffer, 1) & GSM_PACKET_TX_BUFFER_CHANNEL;
    uint8_t bsic = flags >> GSM_TX_BSIC_SHIFT;
    int first_burst = 0;

    switch (channel) {
        case GSM_CHANNEL_PDTCH_TX_CS1 ... GSM_CHANNEL_PDTCH_TX_CS4:
            gsm_encode_packet_block(gsm, buffer, channel - GSM_CHANNEL_PDTCH_TX_CS1,
                (flags & GSM_TX_TSC) >> GSM_TX_TSC_SHIFT, timeslot);
            break;
        case GSM_CHANNEL_PACCH_ACCESS_BURST:
        case GSM_CHANNEL_PACCH_EXTENDED_ACCESS_BURST:
            gsm_encode_packet_access_bursts(gsm, buffer, channel == GSM_CHANNEL_PACCH_EXTENDED_ACCESS_BURST, bsic,
                timeslot);
            break;
        case GSM_CHANNEL_PTCCH_TX:
        case GSM_CHANNEL_PTCCH_TX_EXTENDED:
            gsm_encode_packet_access_bursts(gsm, buffer, channel == GSM_CHANNEL_PTCCH_TX_EXTENDED, bsic, timeslot);
            first_burst = GSM_XCCH_BLOCK_BURSTS - 1;
            break;
        default:
            DEBUG_UNIMP(&gsm->dsp->dbg, "GPRS transmission of the channel %02X\n", channel);
            return;
    }
    gsm->pdch_tx[timeslot].position = first_burst;
}

/*
 * A buffer with a fixed timeslot is sent without a grant. The others wait for a timeslot whose last downlink block had
 * the assigned USF. The length of a buffer is zero when the DSP has taken it.
 */
static uint32_t gsm_find_packet_tx_buffer(MdspGsm *gsm, uint32_t command, uint8_t timeslot) {
    int count = MIN(gsm_read_word(gsm, command, 5), GSM_PACKET_TX_MAX_BUFFERS);
    bool is_granted = gsm_read_word(gsm, GSM_CELL_ASSIGNED_USF, timeslot) == gsm->usf[timeslot];
    uint32_t granted_buffer = 0;

    for (int i = 0; i < count; i++) {
        uint32_t buffer = gsm_read_pointer(gsm, command, 6 + i);
        uint16_t header = gsm_read_word(gsm, buffer, 1);
        uint8_t fixed_timeslot = (header >> GSM_PACKET_TX_BUFFER_TIMESLOT_SHIFT) & GSM_PACKET_TX_BUFFER_TIMESLOT_MASK;

        if (gsm_read_word(gsm, buffer, 0) == 0)
            continue;
        if (header & GSM_PACKET_TX_BUFFER_FIXED) {
            if (fixed_timeslot == timeslot)
                return buffer;
        } else if (is_granted && !granted_buffer) {
            granted_buffer = buffer;
        }
    }
    return granted_buffer;
}

/* The command of the first burst brings the blocks. The ARM takes back those that have not been sent. */
static void gsm_transmit_packet_bursts(MdspGsm *gsm, uint32_t command) {
    bool has_data = gsm_read_word(gsm, command, 1) & GSM_TX_HAS_DATA;
    int count = MIN(gsm_read_word(gsm, command, 10), GSM_PACKET_MAX_TIMESLOTS);

    for (int i = 0; i < count; i++) {
        int entry = GSM_PACKET_TX_ENTRIES + i * GSM_PACKET_TX_ENTRY_WORDS;
        uint8_t timeslot = (gsm_read_word(gsm, command, entry) & GSM_PACKET_TX_TIMESLOT) % GSM_TIMESLOTS;
        GsmPacketTransmission *tx = &gsm->pdch_tx[timeslot];

        if (has_data) {
            uint32_t buffer = gsm_find_packet_tx_buffer(gsm, command, timeslot);

            tx->position = GSM_XCCH_BLOCK_BURSTS;
            if (buffer) {
                gsm_start_packet_transmission(gsm, command, buffer, timeslot);
                gsm_write_word(gsm, buffer, 0, 0);
            }
        }
        if (tx->position < GSM_XCCH_BLOCK_BURSTS) {
            gsm_add_transmission(gsm, gsm_read_time(gsm, command, entry + 1), &tx->bursts[tx->position]);
            tx->position++;
        }
    }
}

/* Commands need not be in the order of their times, so the accesses of all of them come before any measurement. */
static void gsm_execute_command_lists(MdspGsm *gsm, uint32_t command, uint16_t seq, int entries_count) {
    uint16_t code = gsm_read_word(gsm, command, 0);
    const GsmCommandInfo *info = &gsm_commands[code];

    DEBUG_LOG(&gsm->dsp->dbg, "GSM command %02X, sequence %04X, time %u\n", code, seq,
        info->time ? gsm_read_word(gsm, command, info->time) : 0);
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

/* The ARM makes the other loops of 44.014 itself. */
static void gsm_set_loopback(MdspGsm *gsm, uint16_t type) {
    if (type != GSM_LOOPBACK_OFF && type != GSM_LOOPBACK_BURSTS)
        DEBUG_UNIMP(&gsm->dsp->dbg, "GSM loopback %04X\n", type);
    gsm->traffic.is_burst_loopback = type == GSM_LOOPBACK_BURSTS;
}

static void gsm_configure_codec_set(MdspGsm *gsm, uint32_t command) {
    for (int i = 0; i < GSM_AMR_SET_MODES; i++) {
        uint16_t mode = gsm_read_word(gsm, command, GSM_CODEC_SET_MODES + i);

        if (mode >= GSM_AMR_MODES) {
            DEBUG_GUEST_ERROR(&gsm->dsp->dbg, "GSM codec mode %04X\n", mode);
            mode = 0;
        }
        gsm->traffic.amr_modes[i] = mode;
    }
}

static void gsm_answer_command(MdspGsm *gsm, uint32_t command, uint16_t seq, int entries_count) {
    switch (gsm_read_word(gsm, command, 0)) {
        case GSM_CMD_TX:
            gsm_transmit(gsm, command);
            break;
        case GSM_CMD_LOOPBACK:
            gsm_set_loopback(gsm, gsm_read_word(gsm, command, 1));
            break;
        case GSM_CMD_CODEC_SET_CONFIGURE:
            gsm_configure_codec_set(gsm, command);
            break;
        case GSM_CMD_CIPHER_CONTROL:
            gsm->is_rx_ciphered = gsm_read_word(gsm, command, 1) != 0;
            gsm->is_tx_ciphered = gsm_read_word(gsm, command, 2) != 0;
            break;
        case GSM_CMD_SYNC_RX:
        case GSM_CMD_ASYNC_RX:
            gsm_add_reception(gsm, command, seq);
            break;
        case GSM_CMD_START_ACQUISITION:
            gsm_start_acquisition(gsm, command);
            break;
        case GSM_CMD_STOP_ACQUISITION:
            gsm_stop_acquisition(gsm, command);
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
            gsm_transmit_packet_bursts(gsm, command);
            break;
        case GSM_CMD_CLEAR_DEINTERLEAVER:
        case GSM_CMD_START_BLOCK:
            gsm_deinterleaver_clear(&gsm->xcch);
            break;
        case GSM_CMD_GPRS_SYNC_RX:
            gsm_add_packet_receptions(gsm, command, seq);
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
    gsm_finish_receptions(gsm);
    gsm_finish_transmissions(gsm);
    gsm_write_word(gsm, buffer, 0, 0);
}

static void gsm_execute_frame(void *opaque) {
    MdspGsm *gsm = opaque;

    gsm_execute_sbi_accesses(gsm);
    gsm_finish_receptions(gsm);
    gsm_finish_transmissions(gsm);

    for (size_t i = 0; i < ARRAY_SIZE(gsm_command_buffers); i++) {
        if (gsm->is_buffer_closed[i])
            gsm_execute_buffer(gsm, gsm_command_buffers[i]);
        gsm->is_buffer_closed[i] = false;
    }

    if (gsm->acquisition.is_active)
        gsm_search_cell(gsm, gsm_get_commands_end_ns(gsm));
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

static bool gsm_has_work(MdspGsm *gsm) {
    if (gsm->acquisition.is_active || gsm->receptions->len || gsm->transmissions->len || gsm->sbi_accesses->len)
        return true;
    for (size_t i = 0; i < ARRAY_SIZE(gsm->is_buffer_closed); i++) {
        if (gsm->is_buffer_closed[i])
            return true;
    }
    return false;
}

static void gsm_schedule_commands(MdspGsm *gsm) {
    timer_mod_ns(gsm->commands_timer, gsm_get_commands_end_ns(gsm));
}

MdspGsm *mdsp_gsm_new(QcomMdsp *dsp) {
    MdspGsm *gsm = g_new0(MdspGsm, 1);

    gsm->dsp = dsp;
    gsm->sbi_accesses = g_array_new(false, false, sizeof(GsmSbiAccess));
    gsm->receptions = g_array_new(false, false, sizeof(GsmReception));
    gsm->transmissions = g_array_new(false, false, sizeof(GsmTransmission));
    gsm->commands_timer = timer_new_ns(QEMU_CLOCK_VIRTUAL, gsm_execute_frame, gsm);
    gsm->sleep_timer = timer_new_ns(QEMU_CLOCK_VIRTUAL, gsm_execute_sleep_command, gsm);
    return gsm;
}

void mdsp_gsm_free(MdspGsm *gsm) {
    timer_free(gsm->commands_timer);
    timer_free(gsm->sleep_timer);
    g_array_free(gsm->sbi_accesses, true);
    g_array_free(gsm->receptions, true);
    g_array_free(gsm->transmissions, true);
    g_free(gsm);
}

void mdsp_gsm_start(MdspGsm *gsm) {
    gsm->is_active = true;
    gsm_deinterleaver_clear(&gsm->xcch);
    gsm_deinterleaver_clear(&gsm->bcch_list);
    gsm_deinterleaver_clear(&gsm->ptcch);
    traffic_channel_reset(&gsm->traffic);
    gsm->xcch_tx.position = GSM_XCCH_BLOCK_BURSTS;
    for (int i = 0; i < GSM_TIMESLOTS; i++) {
        gsm_deinterleaver_clear(&gsm->pdch[i]);
        gsm->usf[i] = GSM_USF_NONE;
        gsm->pdch_tx[i].position = GSM_XCCH_BLOCK_BURSTS;
    }
    gsm->is_rx_ciphered = false;
    gsm->is_tx_ciphered = false;
    for (size_t i = 0; i < ARRAY_SIZE(gsm_command_buffers); i++)
        gsm_write_word(gsm, gsm_command_buffers[i], 0, 0);
    mdsp_write16(gsm->dsp, GSM_CELL_FCCH_READ_INDEX, 0);
    mdsp_write16(gsm->dsp, GSM_CELL_FCCH_WRITE_INDEX, 0);
    mdsp_write16(gsm->dsp, GSM_CELL_SCH_READ_INDEX, 0);
    mdsp_write16(gsm->dsp, GSM_CELL_SCH_WRITE_INDEX, 0);
    mdsp_write16(gsm->dsp, GSM_CELL_SHARED_BUFFER_WORDS, GSM_SHARED_BUFFER_WORDS);
    mdsp_write16(gsm->dsp, GSM_CELL_READY, 1);
}

void mdsp_gsm_stop(MdspGsm *gsm) {
    mdsp_gsm_pause(gsm);
    gsm->is_active = false;
    gsm->is_sleep_pending = false;
    memset(gsm->is_buffer_closed, 0, sizeof(gsm->is_buffer_closed));
    memset(&gsm->acquisition, 0, sizeof(gsm->acquisition));
    g_array_set_size(gsm->receptions, 0);
    g_array_set_size(gsm->transmissions, 0);
    g_array_set_size(gsm->sbi_accesses, 0);
}

void mdsp_gsm_pause(MdspGsm *gsm) {
    timer_del(gsm->commands_timer);
    timer_del(gsm->sleep_timer);
    gsm->acquisition.is_interrupted = true;
}

void mdsp_gsm_resume(MdspGsm *gsm) {
    if (gsm->acquisition.is_active && gsm->acquisition.is_interrupted)
        gsm_resume_acquisition(gsm);
    if (gsm_has_work(gsm))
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
    if (timer_pending(gsm->commands_timer))
        gsm_execute_frame(gsm);
    gsm->frame_start_ns = qcom_gsm_core_get_frame_start_ns(gsm->dsp->gsm_core);
    gsm->keystream = *qcom_gsm_core_get_a5_keystream(gsm->dsp->gsm_core);
    iq_bus_transmit_until(gsm->dsp->tx_bus, gsm->frame_start_ns);
    for (size_t i = 0; i < ARRAY_SIZE(gsm_command_buffers); i++)
        gsm->is_buffer_closed[i] = gsm_read_word(gsm, gsm_command_buffers[i], 0) != 0;
    if (gsm_has_work(gsm)) {
        gsm_schedule_commands(gsm);
    } else {
        timer_del(gsm->commands_timer);
    }
}

void mdsp_gsm_handle_sleep_interrupt(MdspGsm *gsm) {
    if (!gsm->is_active)
        return;
    gsm->is_sleep_pending = true;
    timer_mod_ns(gsm->sleep_timer, qemu_clock_get_ns(QEMU_CLOCK_VIRTUAL) + GSM_SLEEP_DELAY_NS);
}
