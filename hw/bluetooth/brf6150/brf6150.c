/* SPDX-License-Identifier: GPL-2.0-or-later */
#include "qemu/osdep.h"
#include "qemu/bswap.h"
#include "qemu/host-utils.h"
#include "qemu/fifo8.h"
#include "qemu/guest-random.h"
#include "qemu/timer.h"
#include "hw/audio/i2s.h"
#include "hw/core/irq.h"
#include "hw/core/qdev-properties.h"
#include "hw/core/qdev-properties-system.h"
#include "hw/bluetooth/hci-transport.h"
#include "hw/char/uart-bus.h"
#include "hw/bluetooth/bt-hci.h"
#include "hw/power/power-pin.h"
#include "system/debug-channel.h"
#include "regs.h"

#define TYPE_BRF6150 "brf6150"
OBJECT_DECLARE_SIMPLE_TYPE(BRF6150State, BRF6150)

#define BRF6150_PCM_RATE_HZ 8000
#define BRF6150_HV3_SAMPLES 30
#define BRF6150_PCM_BUFFER_BYTES (8 * BRF6150_HV3_SAMPLES * sizeof(int16_t))
#define BRF6150_AFH_CHANNELS 79
#define BRF6150_AFH_MAP_SIZE DIV_ROUND_UP(BRF6150_AFH_CHANNELS, 8)
#define HCI_INQUIRY_RESULT_SIZE 14u
#define L2CAP_HEADER_SIZE 4
#define BRF6150_ACL_SIZE 339
#define BRF6150_ACL_QUEUE 32
#define BRF6150_TX_FIFO_BYTES 16384
#define BRF6150_BOOT_BAUD 115200
#define BRF6150_BOOT_US 72500
#define BRF6150_IDLE_US 6250
#define BRF6150_WAKE_US 625
#define BRF6150_RAM_BASE 0x03000000
#define BRF6150_TRAP_BASE 0x01000000
#define BRF6150_PATCH_VERSION 0x5704
#define BRF6150_ACTIVE_PATCH_VERSION 0x69C8

enum hcill_token {
    HCILL_SLEEP_IND = 0x30,
    HCILL_SLEEP_ACK = 0x31,
    HCILL_WAKE_IND = 0x32,
    HCILL_WAKE_ACK = 0x33,
};

enum hcill_state {
    HCILL_AWAKE,
    HCILL_SLEEP_PENDING,
    HCILL_ASLEEP,
    HCILL_WAKING,
};

enum hci_error {
    HCI_UNKNOWN_COMMAND = 1,
    HCI_HARDWARE_FAILURE = 3,
    HCI_PIN_OR_KEY_MISSING = 6,
};

typedef struct BRF6150Traps {
    uint32_t address[12];
    uint16_t active;
} QEMU_PACKED BRF6150Traps;

_Static_assert(sizeof(BRF6150Traps) == 0x32, "BRF6150 trap table size");

typedef struct BRF6150Settings {
    uint8_t scan;
    uint8_t inquiry;
    uint8_t afh;
    uint8_t channel_map[BRF6150_AFH_MAP_SIZE];
    uint8_t auth;
    uint8_t encryption;
    uint8_t page_type;
    uint8_t inquiry_type;
    uint8_t page_timeout[2];
    uint8_t voice[2];
    uint8_t device_class[3];
    uint8_t page_activity[4];
    uint8_t inquiry_activity[4];
    uint8_t iac[4];
    uint8_t name[HCI_MAX_NAME_LENGTH];
} BRF6150Settings;

typedef struct HCIACLPacket {
    uint8_t type;
    uint16_t flags;
    uint16_t length;
    uint8_t data[];
} QEMU_PACKED HCIACLPacket;

_Static_assert(sizeof(HCIACLPacket) == 5, "H4 ACL header");

typedef struct BRF6150Link {
    uint8_t acl_tail[BRF6150_ACL_SIZE];
    size_t acl_tail_size;
    size_t pdu_remaining;
    uint16_t acl_flags;
    uint8_t address[6];
    uint16_t outstanding;
    uint16_t supervision_timeout;
    uint16_t requested_timeout;
    bool pin_declined;
} BRF6150Link;

struct BRF6150State {
    DeviceState parent_obj;
    UARTPort uart;
    DebugChannel dbg;
    qemu_irq rts;
    qemu_irq txd;
    QEMUTimer wake_timer;
    int64_t wake_deadline_ns;
    QEMUTimer boot_timer;
#ifdef CONFIG_WASM_UI
    int64_t gateway_deadline_us;
#endif
    QEMUTimer tx_timer;
    int64_t tx_deadline_ns;
    QEMUTimer idle_timer;
    int64_t idle_deadline_ns;
    Fifo8 tx;
    HCICommand command;
    size_t received;
    PowerInput vdd_in;
    PowerInput vdd_io;
    bool is_nshut_down_high;
    bool enabled;
    bool cts;
    bool sleep_enabled;
    enum hcill_state sleep;
    uint32_t baud;
    uint32_t next_baud;
    uint8_t address[6];
    uint8_t ram[0x10000];
    BRF6150Traps traps;
    I2SSinkPort pcm_in;
    I2SSourcePort pcm_out;
    Fifo8 microphone;
    Fifo8 speaker;
    QEMUTimer sco_timer;
    uint16_t sco_handle;
    uint8_t sco_samples;
    int64_t sco_deadline_ns;
    bool pcm_input_enabled;
    bool pcm_output_enabled;
    HCITransport hci;
    bool external_radio;
    uint8_t token;
    bool address_set;
    uint8_t acl[HCI_MAX_FRAME_SIZE];
    size_t acl_used;
    GQueue incoming;
    size_t acl_offset;
    bool flow_control;
    uint16_t host_mtu;
    uint16_t host_count;
    uint16_t outstanding;
    GHashTable *links;
    uint8_t filter[8];
    QEMUTimer inquiry_timer;
    uint8_t responses_left;
    bool cancel_pending;
    uint8_t inquiry_length;
    bool reset_pending;
    bool resetting;
    BRF6150Settings settings;
};

typedef struct HCISetting {
    uint16_t read;
    uint16_t write;
    size_t offset;
    size_t length;
    uint8_t maximum;
} HCISetting;

static const HCISetting settings[] = {
    { HCI_OP_READ_SCAN_ENABLE, HCI_OP_WRITE_SCAN_ENABLE, offsetof(BRF6150Settings, scan), 1, 3 },
    { HCI_OP_READ_INQUIRY_MODE, HCI_OP_WRITE_INQUIRY_MODE, offsetof(BRF6150Settings, inquiry), 1, 1 },
    { HCI_OP_READ_AFH_ASSESSMENT, HCI_OP_WRITE_AFH_ASSESSMENT, offsetof(BRF6150Settings, afh), 1, 1 },
    { HCI_OP_READ_AUTH_ENABLE, HCI_OP_WRITE_AUTH_ENABLE, offsetof(BRF6150Settings, auth), 1, 1 },
    { HCI_OP_READ_ENCRYPT_MODE, HCI_OP_WRITE_ENCRYPT_MODE, offsetof(BRF6150Settings, encryption), 1, 2 },
    { HCI_OP_READ_PAGE_SCAN_TYPE, HCI_OP_WRITE_PAGE_SCAN_TYPE, offsetof(BRF6150Settings, page_type), 1, 1 },
    { HCI_OP_READ_INQUIRY_SCAN_TYPE, HCI_OP_WRITE_INQUIRY_SCAN_TYPE, offsetof(BRF6150Settings, inquiry_type), 1, 1 },
    { HCI_OP_READ_PAGE_TIMEOUT, HCI_OP_WRITE_PG_TIMEOUT, offsetof(BRF6150Settings, page_timeout), 2, 0 },
    { HCI_OP_READ_VOICE_SETTING, HCI_OP_WRITE_VOICE_SETTING, offsetof(BRF6150Settings, voice), 2, 0 },
    { HCI_OP_READ_CLASS_OF_DEV, HCI_OP_WRITE_CLASS_OF_DEV, offsetof(BRF6150Settings, device_class), 3, 0 },
    { HCI_OP_READ_PAGE_SCAN_ACTIVITY, HCI_OP_WRITE_PAGE_SCAN_ACTIVITY, offsetof(BRF6150Settings, page_activity), 4, 0 },
    { HCI_OP_READ_INQUIRY_SCAN_ACTIVITY, HCI_OP_WRITE_INQUIRY_SCAN_ACTIVITY, offsetof(BRF6150Settings, inquiry_activity), 4, 0 },
    { HCI_OP_READ_CURRENT_IAC_LAP, HCI_OP_WRITE_CURRENT_IAC_LAP, offsetof(BRF6150Settings, iac), 4, 0 },
    { HCI_OP_READ_LOCAL_NAME, HCI_OP_WRITE_LOCAL_NAME, offsetof(BRF6150Settings, name), HCI_MAX_NAME_LENGTH, 0 },
};

static void brf6150_flush_acl(BRF6150State *s);

static bool brf6150_start_frame(BRF6150State *s, int64_t start_ns) {
    if (!s->enabled || !s->cts || timer_pending(&s->boot_timer) || timer_pending(&s->wake_timer))
        return false;
    if (!s->token && !fifo8_is_empty(&s->tx) && s->sleep == HCILL_ASLEEP && !s->reset_pending) {
        s->sleep = HCILL_WAKING;
        s->token = HCILL_WAKE_IND;
    }
    if (!s->token && (s->sleep != HCILL_AWAKE || fifo8_is_empty(&s->tx)))
        return false;

    s->tx_deadline_ns = start_ns + 10LL * NANOSECONDS_PER_SECOND / s->baud;
    uart_port_start_frame(&s->uart, s->token ? s->token : fifo8_peek(&s->tx), s->tx_deadline_ns);
    qemu_set_irq(s->txd, 0);
    qemu_set_irq(s->txd, 1);
    return true;
}

static void brf6150_schedule_tx(BRF6150State *s, int64_t start_ns) {
    if (!s->tx_deadline_ns && brf6150_start_frame(s, start_ns))
        timer_mod_ns(&s->tx_timer, s->tx_deadline_ns);
}

static void brf6150_tx(void *opaque) {
    BRF6150State *s = opaque;
    int64_t now = qemu_clock_get_ns(QEMU_CLOCK_VIRTUAL);
    while (s->tx_deadline_ns <= now) {
        int64_t end_ns = s->tx_deadline_ns;
        uint8_t byte = s->token ? s->token : fifo8_pop(&s->tx);
        s->token = 0;
        uart_port_send(&s->uart, byte, s->baud, end_ns);
        if (fifo8_num_free(&s->tx) == HCI_MAX_FRAME_SIZE && s->hci.receive) {
            brf6150_flush_acl(s);
            qemu_chr_fe_accept_input(&s->hci.chr);
        }
        if (fifo8_is_empty(&s->tx)) {
            s->baud = s->next_baud;
            if (s->sleep_enabled && s->sleep == HCILL_AWAKE && !s->received && !s->acl_used) {
                s->idle_deadline_ns = end_ns + BRF6150_IDLE_US * SCALE_US;
                timer_mod_ns(&s->idle_timer, s->idle_deadline_ns);
            }
        }
        if (!brf6150_start_frame(s, end_ns)) {
            s->tx_deadline_ns = 0;
            return;
        }
    }
    timer_mod_ns(&s->tx_timer, s->tx_deadline_ns);
}

static void brf6150_idle(void *opaque) {
    BRF6150State *s = opaque;
    s->sleep = HCILL_SLEEP_PENDING;
    s->token = HCILL_SLEEP_IND;
    brf6150_schedule_tx(s, s->idle_deadline_ns);
}

/*
 * The PCM buffers survive pauses of the PCM interface: on the phone a host that restarts the interface every few words
 * still sends and receives continuous audio. Closing the SCO link empties them.
 */
static void brf6150_pcm_configure_input(I2SSink *sink, const I2SFormat *format) {
    BRF6150State *s = BRF6150(sink);
    s->pcm_input_enabled = format->channels == 1 && format->sample_rate_hz == BRF6150_PCM_RATE_HZ;
}

static void brf6150_pcm_configure_output(I2SSource *source, const I2SFormat *format) {
    BRF6150State *s = BRF6150(source);
    s->pcm_output_enabled = format->channels == 1 && format->sample_rate_hz == BRF6150_PCM_RATE_HZ;
}

static void brf6150_pcm_write(I2SSink *sink, const int16_t *samples, size_t count) {
    BRF6150State *s = BRF6150(sink);
    if (!s->pcm_input_enabled || !timer_pending(&s->sco_timer))
        return;
    count = MIN(count, fifo8_num_free(&s->microphone) / 2);
    for (size_t i = 0; i < count; i++) {
        fifo8_push(&s->microphone, samples[i] & 0xFF);
        fifo8_push(&s->microphone, (uint16_t) samples[i] >> 8);
    }
}

static size_t brf6150_pcm_read(I2SSource *source, int16_t *samples, size_t capacity) {
    BRF6150State *s = BRF6150(source);
    if (!s->pcm_output_enabled)
        return 0;
    size_t count = MIN(capacity, fifo8_num_used(&s->speaker) / 2);
    for (size_t i = 0; i < count; i++) {
        uint8_t low = fifo8_pop(&s->speaker);
        samples[i] = low | (fifo8_pop(&s->speaker) << 8);
    }
    return count;
}

static void brf6150_sco_stop(BRF6150State *s) {
    timer_del(&s->sco_timer);
    fifo8_reset(&s->microphone);
    fifo8_reset(&s->speaker);
}

static void brf6150_sco_transmit(void *opaque) {
    BRF6150State *s = opaque;
    uint8_t packet[4 + 2 * BRF6150_HV3_SAMPLES] = { HCI_SCODATA_PKT };
    stw_le_p(packet + 1, s->sco_handle);
    packet[3] = 2 * s->sco_samples;
    uint32_t bytes = MIN(fifo8_num_used(&s->microphone), packet[3]);
    if (bytes)
        fifo8_pop_buf(&s->microphone, packet + 4, bytes);
    if (hci_transport_send(&s->hci, packet, 4 + packet[3]) != HCI_SEND_OK) {
        brf6150_sco_stop(s);
        return;
    }
    s->sco_deadline_ns += s->sco_samples * (NANOSECONDS_PER_SECOND / BRF6150_PCM_RATE_HZ);
    timer_mod_ns(&s->sco_timer, s->sco_deadline_ns);
}

static void brf6150_reset_settings(BRF6150State *s) {
    memset(s->filter, 0, sizeof(s->filter));
    brf6150_sco_stop(s);
    g_hash_table_remove_all(s->links);
    g_queue_clear_full(&s->incoming, (GDestroyNotify) g_bytes_unref);
    s->acl_offset = 0;
    s->flow_control = false;
    s->host_mtu = BRF6150_ACL_SIZE;
    s->host_count = 0;
    s->outstanding = 0;
    timer_del(&s->inquiry_timer);
    s->cancel_pending = false;
    s->settings = (BRF6150Settings) {
        .afh = HCI_AFH_ENABLED,
        .iac = { 1, 0x33, 0x8B, 0x9E },
        .page_timeout = { 0, 0x20 },
        .voice = { 0x60, 0 },
        .page_activity = { 0, 8, 0x12, 0 },
        .inquiry_activity = { 0, 0x10, 0x12, 0 },
    };
    for (size_t i = 0; i < BRF6150_AFH_CHANNELS; i++)
        s->settings.channel_map[i / 8] |= 1 << (i % 8);
}

static uint8_t *brf6150_memory(BRF6150State *s, uint32_t address, size_t length) {
    uint32_t offset = address - BRF6150_RAM_BASE;
    if (offset < sizeof(s->ram) && length <= sizeof(s->ram) - offset)
        return s->ram + offset;
    offset = address - BRF6150_TRAP_BASE;
    if (offset < sizeof(s->traps) && length <= sizeof(s->traps) - offset)
        return (uint8_t *) &s->traps + offset;
    return NULL;
}

static uint8_t brf6150_vendor(BRF6150State *s, uint16_t opcode, uint8_t *reply, size_t *size) {
    const uint8_t *data = s->command.data;
    size_t len = s->command.length;
    uint8_t parameter[4] = { 0 };
    memcpy(parameter, data, MIN(len, sizeof(parameter)));
    DEBUG_IO_WRITE(&s->dbg, opcode, 4, ldl_le_p(parameter));
    switch (opcode) {
        case BRF6150_UPDATE_UART_BAUD:
            if (len != 4 || !ldl_le_p(data) || ldl_le_p(data) > 4000000)
                return HCI_ERROR_INVALID_PARAMETERS;
            s->next_baud = ldl_le_p(data);
            break;
        case BRF6150_WRITE_BD_ADDR: {
            uint8_t address[6];
            if (len != sizeof(address))
                return HCI_ERROR_INVALID_PARAMETERS;
            for (size_t i = 0; i < len; i++)
                address[i] = data[len - i - 1];
            if (!hci_transport_set_address(&s->hci, opcode, address))
                return HCI_HARDWARE_FAILURE;
            if (!s->hci.address_opcode) {
                memcpy(s->address, address, sizeof(address));
                s->address_set = true;
            }
            break;
        }
        case BRF6150_START_VS_LOCK:
            if (len != 2 || data[0] != 4 || data[1] != 27)
                return HCI_ERROR_INVALID_PARAMETERS;
            break;
        case BRF6150_WRITE_MEMORY:
        case BRF6150_WRITE_MEMORY_BLOCK:
        case BRF6150_READ_MEMORY:
        case BRF6150_READ_MEMORY_BLOCK: {
            if (len < 5 || !data[4] || data[4] > 200)
                return HCI_ERROR_INVALID_PARAMETERS;
            uint8_t *memory = brf6150_memory(s, ldl_le_p(data), data[4]);
            if (!memory)
                return HCI_ERROR_INVALID_PARAMETERS;
            if (opcode == BRF6150_WRITE_MEMORY || opcode == BRF6150_WRITE_MEMORY_BLOCK) {
                if (len < 5u + data[4])
                    return HCI_ERROR_INVALID_PARAMETERS;
                memcpy(memory, data + 5, data[4]);
            } else {
                *size = data[4];
                memcpy(reply, memory, *size);
            }
            break;
        }
        case BRF6150_GOTO_ADDRESS:
            if (len != 20 || !brf6150_memory(s, ldl_le_p(data) & ~1u, 2))
                return HCI_ERROR_INVALID_PARAMETERS;
            s->traps.active = 0;
            for (size_t i = 0; i < ARRAY_SIZE(s->traps.address); i++) {
                if (s->traps.address[i] != UINT32_MAX)
                    s->traps.active |= cpu_to_le16(1u << i);
            }
            memcpy(s->ram + BRF6150_ACTIVE_PATCH_VERSION, s->ram + BRF6150_PATCH_VERSION, 4);
            break;
        case BRF6150_READ_PATCH_VERSION:
            stw_le_p(reply, le16_to_cpu(s->traps.active) & 0xFFF);
            memcpy(reply + 2, s->ram + BRF6150_ACTIVE_PATCH_VERSION, 4);
            *size = 6;
            break;
        case BRF6150_GET_SYSTEM_STATUS: {
            static const uint8_t STATUS[20] = {
                4, 27, 4, 5, 0x90, 0x65, 1, 1, 2, 0, 1, 1, 0, 0x3B, 0x2B, 0x0E, 0, 3,
            };
            memcpy(reply, STATUS, sizeof(STATUS));
            *size = sizeof(STATUS);
            break;
        }
        case BRF6150_SET_SLEEP_MODE:
            if (len != 2)
                return HCI_ERROR_INVALID_PARAMETERS;
            s->sleep_enabled = data[0] && data[1];
            break;
        case BRF6150_STOP_VS_LOCK:
        case BRF6150_SET_ACL_FREE_MAX_SLOTS_PARAMS:
        case BRF6150_SET_RF_CAL_PARAMS:
        case BRF6150_RF_CALIBRATION_CONTROL:
        case BRF6150_WRITE_CODEC_CONFIG:
        case BRF6150_SET_AUTO_HOLD:
        case BRF6150_WRITE_RF_REGISTER:
        case BRF6150_SET_SETTLING_TIME:
        case BRF6150_SET_CAYMAN_MODE:
        case BRF6150_SET_MAX_VOICE_CONNECTIONS:
        case BRF6150_RESET_PCM_INTERFACE:
            DEBUG_UNIMP(&s->dbg, "Vendor command %04x\n", opcode);
            break;
        default:
            return HCI_UNKNOWN_COMMAND;
    }
    return 0;
}

static uint8_t brf6150_execute(BRF6150State *s, uint16_t opcode, uint8_t *reply, size_t *size) {
    const uint8_t *data = s->command.data;
    size_t length = s->command.length;
    if ((opcode >> 10) == 0x3F)
        return brf6150_vendor(s, opcode, reply, size);

    for (size_t i = 0; i < ARRAY_SIZE(settings); i++) {
        const HCISetting *setting = &settings[i];
        uint8_t *value = (uint8_t *) &s->settings + setting->offset;
        if (opcode == setting->read) {
            if (length)
                return HCI_ERROR_INVALID_PARAMETERS;
            *size = setting->length;
            memcpy(reply, value, *size);
            return 0;
        }
        if (opcode != setting->write)
            continue;
        if (length > setting->length || (length != setting->length && opcode != HCI_OP_WRITE_LOCAL_NAME))
            return HCI_ERROR_INVALID_PARAMETERS;
        if (setting->maximum && data[0] > setting->maximum)
            return HCI_ERROR_INVALID_PARAMETERS;
        if (opcode == HCI_OP_WRITE_CURRENT_IAC_LAP && data[0] != 1)
            return HCI_ERROR_INVALID_PARAMETERS;
        memset(value, 0, setting->length);
        memcpy(value, data, length);
        return 0;
    }

    switch (opcode) {
        case HCI_OP_SET_EVENT_FLT:
            if (length == 1 && data[0] == HCI_FLT_CLEAR_ALL) {
                memset(s->filter, 0, sizeof(s->filter));
            } else if (length == sizeof(s->filter) && data[0] == HCI_FLT_INQ_RESULT) {
                memcpy(s->filter, data, length);
            } else {
                return HCI_ERROR_INVALID_PARAMETERS;
            }
            break;
        case HCI_OP_RESET:
            s->reset_pending = s->sleep == HCILL_SLEEP_PENDING;
            brf6150_reset_settings(s);
            s->sleep_enabled = false;
            break;
        case HCI_OP_READ_LOCAL_VERSION: {
            static const uint8_t VERSION[] = { 2, 0, 0, 2, 13, 0, 27, 14 };
            memcpy(reply, VERSION, sizeof(VERSION));
            *size = sizeof(VERSION);
            break;
        }
        case HCI_OP_READ_LOCAL_FEATURES: {
            static const uint8_t FEATURES[] = { 0xFF, 0xFF, 0x2D, 0xF8, 0x1B, 0x18, 0, 0x80 };
            memcpy(reply, FEATURES, sizeof(FEATURES));
            *size = sizeof(FEATURES);
            break;
        }
        case HCI_OP_READ_BUFFER_SIZE:
            stw_le_p(reply, BRF6150_ACL_SIZE);
            reply[2] = 180;
            stw_le_p(reply + 3, 6);
            stw_le_p(reply + 5, 4);
            *size = 7;
            break;
        case HCI_OP_READ_BD_ADDR:
            *size = sizeof(s->address);
            memcpy(reply, s->address, *size);
            break;
        case HCI_OP_SET_AFH_CLASSIFICATION: {
            if (length != BRF6150_AFH_MAP_SIZE || (data[length - 1] & 0x80))
                return HCI_ERROR_INVALID_PARAMETERS;
            uint32_t channels = 0;
            for (size_t i = 0; i < length; i++)
                channels += ctpop8(data[i]);
            if (channels < 20)
                return HCI_ERROR_INVALID_PARAMETERS;
            memcpy(s->settings.channel_map, data, length);
            break;
        }
        case HCI_OP_READ_AFH_CHANNEL_MAP:
        case HCI_OP_READ_LINK_SUPERVISION_TIMEOUT: {
            if (length != 2)
                return HCI_ERROR_INVALID_PARAMETERS;
            uint16_t handle = lduw_le_p(data);
            BRF6150Link *link = g_hash_table_lookup(s->links, GUINT_TO_POINTER(handle));
            stw_le_p(reply, handle);
            *size = opcode == HCI_OP_READ_AFH_CHANNEL_MAP ? 3 + BRF6150_AFH_MAP_SIZE : 4;
            if (!link)
                return HCI_ERROR_UNKNOWN_CONN_ID;
            if (opcode == HCI_OP_READ_AFH_CHANNEL_MAP) {
                reply[2] = HCI_AFH_ENABLED;
                memcpy(reply + 3, s->settings.channel_map, BRF6150_AFH_MAP_SIZE);
            } else {
                stw_le_p(reply + 2, link->supervision_timeout);
            }
            break;
        }
        case HCI_OP_READ_STORED_LINK_KEY:
            *size = 4;
            break;
        case HCI_OP_DELETE_STORED_LINK_KEY:
            *size = 2;
            break;
        case HCI_OP_HOST_BUFFER_SIZE:
            if (length != 7 || !lduw_le_p(data) || !lduw_le_p(data + 3))
                return HCI_ERROR_INVALID_PARAMETERS;
            s->host_mtu = MIN(lduw_le_p(data), BRF6150_ACL_SIZE);
            s->host_count = lduw_le_p(data + 3);
            break;
        case HCI_OP_HC2H_FLOW_CONTROL:
            if (length != 1 || data[0] > (HCI_FLOW_ACL | HCI_FLOW_SCO))
                return HCI_ERROR_INVALID_PARAMETERS;
            s->flow_control = data[0] & HCI_FLOW_ACL;
            brf6150_flush_acl(s);
            break;
        case HCI_OP_INQUIRY_CANCEL:
            break;
        default:
            DEBUG_UNIMP(&s->dbg, "HCI command %04x\n", opcode);
            return HCI_UNKNOWN_COMMAND;
    }
    return 0;
}

static void brf6150_queue_packet(BRF6150State *s, const uint8_t *packet, size_t size) {
    timer_del(&s->idle_timer);
    if (size > fifo8_num_free(&s->tx)) {
        DEBUG_GUEST_ERROR(&s->dbg, "HCI receive queue full\n");
        return;
    }
    fifo8_push_all(&s->tx, packet, size);
}

static bool brf6150_send_hci(BRF6150State *s, const uint8_t *packet, size_t size) {
    if (hci_transport_send(&s->hci, packet, size) == HCI_SEND_OK)
        return true;
    static const uint8_t error[] = { HCI_EVENT_PKT, HCI_EV_HARDWARE_ERROR, 1, HCI_HARDWARE_FAILURE };
    brf6150_queue_packet(s, error, sizeof(error));
    return false;
}

static void brf6150_inquiry_complete(void *opaque) {
    BRF6150State *s = opaque;
    static const uint8_t complete[] = { HCI_EVENT_PKT, HCI_EV_INQUIRY_COMPLETE, 1, 0 };
    timer_del(&s->inquiry_timer);
    brf6150_queue_packet(s, complete, sizeof(complete));
    brf6150_schedule_tx(s, qemu_clock_get_ns(QEMU_CLOCK_VIRTUAL));
}

static bool brf6150_inquiry_matches(BRF6150State *s, const uint8_t *result, bool rssi) {
    const uint8_t *filter = s->filter;
    if (filter[1] == HCI_INQ_RESULT_RETURN_BDADDR)
        return !memcmp(result, filter + 2, 6);
    if (filter[1] == HCI_INQ_RESULT_RETURN_CLASS) {
        const uint8_t *cod = result + (rssi ? 8 : 9);
        for (size_t i = 0; i < 3; i++)
            if ((cod[i] ^ filter[i + 2]) & filter[i + 5])
                return false;
    }
    return true;
}

static void brf6150_inquiry_results(BRF6150State *s, const uint8_t *packet, size_t size) {
    if (!timer_pending(&s->inquiry_timer) || size < 4)
        return;
    uint8_t count = packet[3];
    if (size != 4 + count * HCI_INQUIRY_RESULT_SIZE)
        return;

    bool rssi = packet[1] == HCI_EV_INQUIRY_RESULT_WITH_RSSI;
    uint8_t event[4 + HCI_INQUIRY_RESULT_SIZE] = { HCI_EVENT_PKT, packet[1], 1 + HCI_INQUIRY_RESULT_SIZE, 1 };
    for (size_t i = 0; i < count; i++) {
        const uint8_t *result = packet + 4 + i * HCI_INQUIRY_RESULT_SIZE;
        if (!brf6150_inquiry_matches(s, result, rssi))
            continue;
        memcpy(event + 4, result, HCI_INQUIRY_RESULT_SIZE);
        brf6150_queue_packet(s, event, sizeof(event));
        if (s->responses_left && !--s->responses_left) {
            HCICommand cancel = { .type = HCI_COMMAND_PKT, .opcode = cpu_to_le16(HCI_OP_INQUIRY_CANCEL) };
            s->cancel_pending = brf6150_send_hci(s, (const uint8_t *) &cancel, offsetof(HCICommand, data));
            brf6150_inquiry_complete(s);
            return;
        }
    }
}

static void brf6150_flush_acl(BRF6150State *s) {
    while (s->incoming.head && (!s->flow_control || s->outstanding < s->host_count)) {
        const HCIACLPacket *packet = g_bytes_get_data(s->incoming.head->data, NULL);
        uint16_t flags = le16_to_cpu(packet->flags);
        uint16_t handle = flags & HCI_ACL_HANDLE_MASK;
        size_t remaining = le16_to_cpu(packet->length) - s->acl_offset;
        size_t count = MIN(remaining, s->host_mtu);
        if (fifo8_num_free(&s->tx) < 5 + count)
            return;
        if (s->acl_offset)
            flags = (flags & ~HCI_ACL_BOUNDARY_MASK) | HCI_ACL_CONTINUATION;
        uint8_t fragment[5 + BRF6150_ACL_SIZE] = { HCI_ACLDATA_PKT };
        stw_le_p(fragment + 1, flags);
        stw_le_p(fragment + 3, count);
        memcpy(fragment + 5, packet->data + s->acl_offset, count);
        brf6150_queue_packet(s, fragment, 5 + count);
        if (s->flow_control) {
            BRF6150Link *link = g_hash_table_lookup(s->links, GUINT_TO_POINTER(handle));
            link->outstanding++;
            s->outstanding++;
        }
        if (count == remaining) {
            g_bytes_unref(g_queue_pop_head(&s->incoming));
            s->acl_offset = 0;
        } else {
            s->acl_offset += count;
        }
    }
}

static void brf6150_receive_acl(BRF6150State *s, const HCIACLPacket *packet, size_t size) {
    if (size < sizeof(*packet))
        return;
    size_t length = le16_to_cpu(packet->length);
    if (size != sizeof(*packet) + length)
        return;

    uint16_t flags = le16_to_cpu(packet->flags);
    uint16_t handle = flags & HCI_ACL_HANDLE_MASK;
    BRF6150Link *link = g_hash_table_lookup(s->links, GUINT_TO_POINTER(handle));
    if (!link)
        return;

    if ((flags & HCI_ACL_BOUNDARY_MASK) == HCI_ACL_START) {
        link->acl_flags = flags;
        link->acl_tail_size = 0;
        link->pdu_remaining = 0;
    } else if ((flags & HCI_ACL_BOUNDARY_MASK) != HCI_ACL_CONTINUATION || !link->acl_flags) {
        return;
    }

    size_t available = link->acl_tail_size + length;
    if (!link->pdu_remaining) {
        if (available < sizeof(uint16_t)) {
            memcpy(link->acl_tail + link->acl_tail_size, packet->data, length);
            link->acl_tail_size = available;
            return;
        }
        uint16_t payload = link->acl_tail_size ? link->acl_tail[0] | (packet->data[0] << 8) : lduw_le_p(packet->data);
        link->pdu_remaining = L2CAP_HEADER_SIZE + payload;
    }
    if (available > link->pdu_remaining) {
        link->acl_flags = 0;
        return;
    }
    if (available < link->pdu_remaining && available < s->host_mtu) {
        memcpy(link->acl_tail + link->acl_tail_size, packet->data, length);
        link->acl_tail_size = available;
        return;
    }

    size_t tail = available == link->pdu_remaining ? 0 : available % s->host_mtu;
    size_t ready = available - tail;
    HCIACLPacket *batch = g_malloc(sizeof(*batch) + available);
    memcpy(batch->data, link->acl_tail, link->acl_tail_size);
    memcpy(batch->data + link->acl_tail_size, packet->data, length);
    memcpy(link->acl_tail, batch->data + ready, tail);
    link->acl_tail_size = tail;
    batch->type = HCI_ACLDATA_PKT;
    batch->flags = cpu_to_le16(link->acl_flags);
    batch->length = cpu_to_le16(ready);
    link->pdu_remaining -= ready;
    link->acl_flags = link->pdu_remaining ? (flags & ~HCI_ACL_BOUNDARY_MASK) | HCI_ACL_CONTINUATION : 0;
    g_queue_push_tail(&s->incoming, g_bytes_new_take(batch, sizeof(*batch) + ready));
    brf6150_flush_acl(s);
}

static void brf6150_disconnect(BRF6150State *s, uint16_t handle) {
    BRF6150Link *link = g_hash_table_lookup(s->links, GUINT_TO_POINTER(handle));
    if (!link)
        return;
    if (timer_pending(&s->sco_timer) && handle == s->sco_handle)
        brf6150_sco_stop(s);
    s->outstanding -= link->outstanding;
    g_hash_table_remove(s->links, GUINT_TO_POINTER(handle));
    GList *node = s->incoming.head;
    while (node) {
        GList *next = node->next;
        const HCIACLPacket *packet = g_bytes_get_data(node->data, NULL);
        if ((le16_to_cpu(packet->flags) & HCI_ACL_HANDLE_MASK) == handle) {
            if (node == s->incoming.head)
                s->acl_offset = 0;
            g_bytes_unref(node->data);
            g_queue_delete_link(&s->incoming, node);
        }
        node = next;
    }
    brf6150_flush_acl(s);
}

static void brf6150_handle_hci_packet(BRF6150State *s, const uint8_t *packet, size_t size) {
    if (s->resetting) {
        if (size >= 7 && packet[0] == HCI_EVENT_PKT && packet[1] == HCI_EV_CMD_COMPLETE &&
            lduw_le_p(packet + 4) == HCI_OP_RESET) {
            s->resetting = false;
        }
        return;
    }
    if (!s->enabled)
        return;
    if (packet[0] == HCI_SCODATA_PKT) {
        uint16_t handle = lduw_le_p(packet + 1) & HCI_ACL_HANDLE_MASK;
        if (timer_pending(&s->sco_timer) && handle == s->sco_handle && s->pcm_output_enabled) {
            size_t bytes = packet[3] & ~1u;
            if (bytes > fifo8_num_free(&s->speaker))
                fifo8_drop(&s->speaker, bytes - fifo8_num_free(&s->speaker));
            if (bytes)
                fifo8_push_all(&s->speaker, packet + 4, bytes);
        }
        return;
    }
    if (packet[0] == HCI_ACLDATA_PKT) {
        brf6150_receive_acl(s, (const HCIACLPacket *) packet, size);
        return;
    }
    if (packet[0] == HCI_EVENT_PKT) {
        DEBUG_LOG(&s->dbg, "HCI event %02x length %zu\n", packet[1], size);
        switch (packet[1]) {
            case HCI_EV_INQUIRY_RESULT:
            case HCI_EV_INQUIRY_RESULT_WITH_RSSI:
                brf6150_inquiry_results(s, packet, size);
                return;
            case HCI_EV_INQUIRY_COMPLETE:
                if (size == 4 && !packet[3])
                    return;
                timer_del(&s->inquiry_timer);
                break;
            case HCI_EV_CONN_COMPLETE:
                if (size == 14 && !packet[3]) {
                    uint16_t handle = lduw_le_p(packet + 4) & HCI_ACL_HANDLE_MASK;
                    BRF6150Link *link = g_new0(BRF6150Link, 1);
                    if (packet[12] == SCO_LINK && s->sco_samples) {
                        s->sco_handle = handle;
                        int64_t period_ns = s->sco_samples * (NANOSECONDS_PER_SECOND / BRF6150_PCM_RATE_HZ);
                        s->sco_deadline_ns = qemu_clock_get_ns(QEMU_CLOCK_VIRTUAL) + period_ns;
                        timer_mod_ns(&s->sco_timer, s->sco_deadline_ns);
                    }
                    link->supervision_timeout = 0x7D00;
                    memcpy(link->address, packet + 6, sizeof(link->address));
                    g_hash_table_replace(s->links, GUINT_TO_POINTER(handle), link);
                }
                break;
            case HCI_EV_DISCONN_COMPLETE:
                if (size == 7 && !packet[3])
                    brf6150_disconnect(s, lduw_le_p(packet + 4) & HCI_ACL_HANDLE_MASK);
                break;
            case HCI_EV_AUTH_COMPLETE:
                if (size == 6) {
                    uint16_t handle = lduw_le_p(packet + 4) & HCI_ACL_HANDLE_MASK;
                    BRF6150Link *link = g_hash_table_lookup(s->links, GUINT_TO_POINTER(handle));
                    if (link && link->pin_declined) {
                        link->pin_declined = false;
                        if (packet[3] == HCI_PIN_OR_KEY_MISSING) {
                            uint8_t result[6];
                            memcpy(result, packet, sizeof(result));
                            result[3] = HCI_ERROR_PAIRING_NOT_ALLOWED;
                            brf6150_queue_packet(s, result, sizeof(result));
                            return;
                        }
                    }
                }
                break;
            case HCI_EV_CMD_STATUS:
                if (size == 7 && !packet[3] && lduw_le_p(packet + 5) == HCI_OP_INQUIRY)
                    timer_mod(&s->inquiry_timer, qemu_clock_get_ms(QEMU_CLOCK_VIRTUAL) + 1280 * s->inquiry_length);
                break;
            case HCI_EV_CMD_COMPLETE:
                if (s->cancel_pending && size >= 7 && lduw_le_p(packet + 4) == HCI_OP_INQUIRY_CANCEL) {
                    s->cancel_pending = false;
                    return;
                }
                if (size == 9 && !packet[6] && lduw_le_p(packet + 4) == HCI_OP_WRITE_LINK_SUPERVISION_TIMEOUT) {
                    uint16_t handle = lduw_le_p(packet + 7);
                    BRF6150Link *link = g_hash_table_lookup(s->links, GUINT_TO_POINTER(handle));
                    if (link)
                        link->supervision_timeout = link->requested_timeout;
                }
                if (size == 13 && !packet[6] && lduw_le_p(packet + 4) == HCI_OP_READ_BD_ADDR)
                    memcpy(s->address, packet + 7, sizeof(s->address));
                if (size == 13 && !packet[6] && lduw_le_p(packet + 4) == HCI_OP_PIN_CODE_NEG_REPLY) {
                    GHashTableIter iter;
                    gpointer value;
                    g_hash_table_iter_init(&iter, s->links);
                    while (g_hash_table_iter_next(&iter, NULL, &value)) {
                        BRF6150Link *link = value;
                        if (!memcmp(link->address, packet + 7, sizeof(link->address)))
                            link->pin_declined = true;
                    }
                }
                break;
        }
    }
    brf6150_queue_packet(s, packet, size);
}

static void brf6150_remote_packet(void *opaque, const uint8_t *packet, size_t size) {
    BRF6150State *s = opaque;
    brf6150_handle_hci_packet(s, packet, size);
    brf6150_schedule_tx(s, qemu_clock_get_ns(QEMU_CLOCK_VIRTUAL));
}

static int brf6150_can_receive(void *opaque) {
    BRF6150State *s = opaque;
    if (s->incoming.length >= BRF6150_ACL_QUEUE || fifo8_num_free(&s->tx) < HCI_MAX_FRAME_SIZE)
        return 0;
    return MIN(HCI_MAX_FRAME_SIZE, 1 + (BRF6150_ACL_QUEUE - s->incoming.length - 1) * 5);
}

static bool brf6150_forward_command(BRF6150State *s, uint16_t opcode) {
    if (!qemu_chr_fe_backend_open(&s->hci.chr))
        return false;
    uint8_t responses = 0;
    uint8_t samples = 0;
    switch (opcode) {
        case HCI_OP_RESET:
            if (s->command.length)
                return false;
            break;
        case HCI_OP_INQUIRY:
            if (s->command.length != 5 || !s->command.data[3] || s->command.data[3] > 0x30)
                return false;
            responses = s->command.data[4];
            s->command.data[4] = 0;
            break;
        case HCI_OP_ADD_SCO: {
            if (s->command.length != 4 || timer_pending(&s->sco_timer))
                return false;
            uint16_t types = lduw_le_p(s->command.data + 2);
            if (types & HCI_HV3) {
                samples = BRF6150_HV3_SAMPLES;
            } else if (types & HCI_HV2) {
                samples = 20;
            } else if (types & HCI_HV1) {
                samples = 10;
            } else {
                return false;
            }
            break;
        }
        case HCI_OP_DISCONNECT:
            if (s->command.length != 3)
                return false;
            if (!g_hash_table_contains(s->links, GUINT_TO_POINTER(lduw_le_p(s->command.data) & HCI_ACL_HANDLE_MASK))) {
                uint8_t status[] = { HCI_EVENT_PKT, HCI_EV_CMD_STATUS, 4, HCI_ERROR_UNKNOWN_CONN_ID, 1, 0, 0 };
                stw_le_p(status + 5, opcode);
                brf6150_queue_packet(s, status, sizeof(status));
                return true;
            }
            break;
        case HCI_OP_INQUIRY_CANCEL:
            if (!timer_pending(&s->inquiry_timer))
                return false;
            break;
        case HCI_OP_WRITE_LOCAL_NAME:
            if (s->command.length > HCI_MAX_NAME_LENGTH)
                return false;
            memset(s->command.data + s->command.length, 0, HCI_MAX_NAME_LENGTH - s->command.length);
            s->command.length = HCI_MAX_NAME_LENGTH;
            break;
        case HCI_OP_WRITE_CURRENT_IAC_LAP:
            if (s->command.length != sizeof(s->settings.iac) || s->command.data[0] != 1)
                return false;
            break;
        case HCI_OP_READ_CURRENT_IAC_LAP:
        case HCI_OP_READ_PAGE_TIMEOUT:
        case HCI_OP_WRITE_PG_TIMEOUT:
            break;
        case HCI_OP_WRITE_SCAN_ENABLE:
        case HCI_OP_WRITE_CLASS_OF_DEV:
        case HCI_OP_WRITE_INQUIRY_MODE:
        case HCI_OP_WRITE_AUTH_ENABLE:
            if (s->command.length == 1 && s->command.data[0] > 1 && opcode == HCI_OP_WRITE_INQUIRY_MODE)
                return false;
            break;
        case HCI_OP_READ_SCAN_ENABLE:
        case HCI_OP_READ_LOCAL_NAME:
        case HCI_OP_READ_CLASS_OF_DEV:
        case HCI_OP_READ_INQUIRY_MODE:
        case HCI_OP_READ_AUTH_ENABLE:
        case HCI_OP_READ_BD_ADDR:
            if (opcode == HCI_OP_READ_BD_ADDR && s->address_set)
                return false;
            break;
        case HCI_OP_WRITE_LINK_SUPERVISION_TIMEOUT:
            if (s->command.length != 4)
                return false;
            break;
        case HCI_OP_SET_AFH_CLASSIFICATION:
        case HCI_OP_READ_AFH_CHANNEL_MAP:
            if (!s->external_radio)
                return false;
            break;
        case HCI_OP_READ_RSSI:
            break;
        default:
            if ((opcode >> 10) != 1 && (opcode >> 10) != 2)
                return false;
    }
    size_t size = offsetof(HCICommand, data) + s->command.length;
    if (!brf6150_send_hci(s, (const uint8_t *) &s->command, size))
        return true;

    switch (opcode) {
        case HCI_OP_RESET:
            s->reset_pending = s->sleep == HCILL_SLEEP_PENDING;
            s->sleep_enabled = false;
            brf6150_reset_settings(s);
            break;
        case HCI_OP_INQUIRY:
            s->inquiry_length = s->command.data[3];
            s->responses_left = responses;
            break;
        case HCI_OP_INQUIRY_CANCEL:
            timer_del(&s->inquiry_timer);
            break;
        case HCI_OP_ADD_SCO:
            s->sco_samples = samples;
            break;
        case HCI_OP_WRITE_LINK_SUPERVISION_TIMEOUT: {
            uint16_t handle = lduw_le_p(s->command.data);
            BRF6150Link *link = g_hash_table_lookup(s->links, GUINT_TO_POINTER(handle));
            if (link)
                link->requested_timeout = lduw_le_p(s->command.data + 2);
            break;
        }
    }
    return true;
}

static void brf6150_command(BRF6150State *s) {
    uint16_t opcode = le16_to_cpu(s->command.opcode);
    if (opcode == HCI_OP_HOST_NUM_COMPL_PKTS) {
        const uint8_t *data = s->command.data;
        if (!s->command.length || s->command.length != 1 + 4 * data[0])
            return;
        for (size_t i = 0; i < data[0]; i++) {
            uint16_t handle = lduw_le_p(data + 1 + 4 * i) & HCI_ACL_HANDLE_MASK;
            BRF6150Link *link = g_hash_table_lookup(s->links, GUINT_TO_POINTER(handle));
            if (!link)
                continue;
            uint16_t count = MIN(lduw_le_p(data + 3 + 4 * i), link->outstanding);
            link->outstanding -= count;
            s->outstanding -= count;
        }
        brf6150_flush_acl(s);
        if (s->hci.receive)
            qemu_chr_fe_accept_input(&s->hci.chr);
        return;
    }
    if (brf6150_forward_command(s, opcode))
        return;
    uint8_t reply[HCI_MAX_EVENT_PLEN - 4] = { 0 };
    size_t size = 0;
    uint8_t status = brf6150_execute(s, opcode, reply, &size);
    if (s->hci.address_opcode == opcode && opcode == BRF6150_WRITE_BD_ADDR)
        return;
    DEBUG_LOG(&s->dbg, "HCI %04x length %u status %02x\n", opcode, s->command.length, status);
    HCIComplete event = {
        .type = HCI_EVENT_PKT,
        .event = HCI_EV_CMD_COMPLETE,
        .length = 4 + size,
        .credits = 1,
        .opcode = s->command.opcode,
        .status = status,
    };
    if (fifo8_num_free(&s->tx) < sizeof(event) + size) {
        DEBUG_GUEST_ERROR(&s->dbg, "HCI transmit queue full\n");
        return;
    }
    fifo8_push_all(&s->tx, (const uint8_t *) &event, sizeof(event));
    fifo8_push_all(&s->tx, reply, size);
}

static void brf6150_handle_byte(BRF6150State *s, uint8_t byte, int64_t frame_end_ns) {
    timer_del(&s->idle_timer);
    if (s->acl_used || (!s->received && byte == HCI_ACLDATA_PKT)) {
        s->acl[s->acl_used++] = byte;
        if (s->acl_used < 5)
            return;
        size_t size = 5 + lduw_le_p(s->acl + 3);
        if (size > sizeof(s->acl)) {
            s->acl_used = 0;
            DEBUG_GUEST_ERROR(&s->dbg, "Oversized ACL packet\n");
        } else if (s->acl_used == size) {
            uint16_t handle = lduw_le_p(s->acl + 1) & HCI_ACL_HANDLE_MASK;
            if (g_hash_table_contains(s->links, GUINT_TO_POINTER(handle))) {
                brf6150_send_hci(s, s->acl, size);
            } else {
                uint8_t completed[] = { HCI_EVENT_PKT, HCI_EV_NUM_COMP_PKTS, 5, 1, 0, 0, 1, 0 };
                stw_le_p(completed + 4, handle);
                brf6150_queue_packet(s, completed, sizeof(completed));
            }
            s->acl_used = 0;
        }
        return;
    }
    if (!s->received && byte != HCI_COMMAND_PKT) {
        if (byte == HCILL_SLEEP_ACK && s->sleep == HCILL_SLEEP_PENDING) {
            s->sleep = HCILL_ASLEEP;
            if (!fifo8_is_empty(&s->tx) && !s->reset_pending) {
                s->wake_deadline_ns = frame_end_ns + BRF6150_WAKE_US * SCALE_US;
                timer_mod_ns(&s->wake_timer, s->wake_deadline_ns);
            }
        } else if (byte == HCILL_WAKE_IND && s->sleep != HCILL_AWAKE) {
            timer_del(&s->wake_timer);
            s->sleep = HCILL_AWAKE;
            if (!s->reset_pending)
                s->token = HCILL_WAKE_ACK;
            s->reset_pending = false;
        } else if (byte == HCILL_WAKE_ACK && s->sleep == HCILL_WAKING) {
            s->sleep = HCILL_AWAKE;
        } else {
            DEBUG_GUEST_ERROR(&s->dbg, "Unexpected H4 packet %02x\n", byte);
        }
        return;
    }
    ((uint8_t *) &s->command)[s->received++] = byte;
    if (s->received >= offsetof(HCICommand, data) && s->received == offsetof(HCICommand, data) + s->command.length) {
        s->received = 0;
        brf6150_command(s);
    }
}

static void brf6150_receive(UARTPort *port, uint8_t byte, uint32_t baud, int64_t frame_end_ns) {
    BRF6150State *s = container_of(port, BRF6150State, uart);
    if (!s->enabled || timer_pending(&s->boot_timer))
        return;
    if (baud < s->baud - s->baud / 20 || baud > s->baud + s->baud / 20)
        return;

    brf6150_handle_byte(s, byte, frame_end_ns);
    brf6150_schedule_tx(s, frame_end_ns);
}

static void brf6150_wake(void *opaque) {
    BRF6150State *s = opaque;
    brf6150_schedule_tx(s, s->wake_deadline_ns);
}

static void brf6150_reset_controller(BRF6150State *s) {
    if (!s->resetting && qemu_chr_fe_backend_open(&s->hci.chr)) {
        HCICommand reset = { .type = HCI_COMMAND_PKT, .opcode = cpu_to_le16(HCI_OP_RESET) };
        s->resetting = brf6150_send_hci(s, (const uint8_t *) &reset, offsetof(HCICommand, data));
    }
}

static void brf6150_boot_complete(void *opaque) {
    BRF6150State *s = opaque;
#ifdef CONFIG_WASM_UI
    /* The page starts the WebSocket only after NSHUT_DOWN rises. Allow the
     * controller to connect before firmware programs its address and name. */
    int64_t now = qemu_clock_get_us(QEMU_CLOCK_VIRTUAL);
    if (now < s->gateway_deadline_us && !qemu_chr_fe_backend_open(&s->hci.chr)) {
        timer_mod(&s->boot_timer, now + 5000);
        return;
    }
    brf6150_reset_controller(s);
#endif
    qemu_set_irq(s->txd, 1);
    qemu_set_irq(s->rts, 0);
    brf6150_schedule_tx(s, qemu_clock_get_ns(QEMU_CLOCK_VIRTUAL));
}

static void brf6150_power_off(BRF6150State *s) {
    s->enabled = false;
    timer_del(&s->boot_timer);
    timer_del(&s->wake_timer);
    timer_del(&s->idle_timer);
    timer_del(&s->tx_timer);
    s->tx_deadline_ns = 0;
    fifo8_reset(&s->tx);
    s->reset_pending = false;
    s->token = 0;
    s->acl_used = 0;
    s->received = 0;
    s->baud = BRF6150_BOOT_BAUD;
    s->next_baud = s->baud;
    s->sleep_enabled = false;
    s->sleep = HCILL_AWAKE;
    memset(s->ram, 0, sizeof(s->ram));
    memset(&s->traps, 0xFF, sizeof(s->traps));
    brf6150_reset_settings(s);
}

static void brf6150_set_enabled(BRF6150State *s, bool enabled) {
    if (enabled && s->enabled)
        return;
#ifdef CONFIG_WASM_UI
    if (qemu_chr_fe_backend_connected(&s->hci.chr)) {
        qemu_chr_fe_set_open(&s->hci.chr, enabled);
        if (enabled) {
            s->gateway_deadline_us = qemu_clock_get_us(QEMU_CLOCK_VIRTUAL) + 500000;
            /* A power cycle creates a fresh controller, so the previous
             * controller's reset completion will never arrive. */
            s->resetting = false;
            s->address_set = false;
        }
    }
#endif
    if (!enabled && s->enabled && qemu_chr_fe_backend_open(&s->hci.chr)) {
        GHashTableIter iter;
        gpointer key;
        g_hash_table_iter_init(&iter, s->links);
        while (g_hash_table_iter_next(&iter, &key, NULL)) {
            HCICommand disconnect = {
                .type = HCI_COMMAND_PKT,
                .opcode = cpu_to_le16(HCI_OP_DISCONNECT),
                .length = 3,
                .data = { 0, 0, HCI_ERROR_REMOTE_POWER_OFF },
            };
            stw_le_p(disconnect.data, GPOINTER_TO_UINT(key));
            brf6150_send_hci(s, (const uint8_t *) &disconnect, offsetof(HCICommand, data) + disconnect.length);
        }
    }
#ifndef CONFIG_WASM_UI
    if (enabled || s->enabled)
        brf6150_reset_controller(s);
#endif
    if (enabled) {
        s->enabled = true;
        timer_mod(&s->boot_timer, qemu_clock_get_us(QEMU_CLOCK_VIRTUAL) + BRF6150_BOOT_US);
        return;
    }

    brf6150_power_off(s);
    qemu_set_irq(s->txd, 1);
    qemu_set_irq(s->rts, 1);
}

static void brf6150_update_enabled(BRF6150State *s) {
    brf6150_set_enabled(s, s->is_nshut_down_high && power_input_is_on(&s->vdd_in) && power_input_is_on(&s->vdd_io));
}

static void brf6150_handle_nshut_down(void *opaque, int _id, int level) {
    BRF6150State *s = opaque;
    s->is_nshut_down_high = level != 0;
    brf6150_update_enabled(s);
}

/* The supply limits are not public. The minima only separate a regulator that is on from one that is off. */
static const PowerInputSpec brf6150_vdd_in = {
    .name = "VDD_IN",
    .min_mv = 1620,
};

static const PowerInputSpec brf6150_vdd_io = {
    .name = "VDD_IO",
    .min_mv = 1620,
};

static void brf6150_handle_supply(PowerInput *input) {
    brf6150_update_enabled(BRF6150(input->dev));
}

static void brf6150_set_cts(void *opaque, int _id, int level) {
    BRF6150State *s = opaque;
    s->cts = !level;
    brf6150_schedule_tx(s, qemu_clock_get_ns(QEMU_CLOCK_VIRTUAL));
}

static const UARTPortOps brf6150_uart_ops = {
    .receive = brf6150_receive,
};

static void brf6150_handle_rx_level(void *_opaque, int _n, int _level) {
}

static void brf6150_init(Object *obj) {
    BRF6150State *s = BRF6150(obj);
    static const char *const uart_lines[UART_PINS] = {
        [UART_PIN_TXD] = "TX_HCI",
        [UART_PIN_RXD] = "RX_HCI",
        [UART_PIN_RTS] = "RTS_HCI",
        [UART_PIN_CTS] = "CTS_HCI",
    };
    i2s_sink_port_init(&s->pcm_in, DEVICE(obj), "PCM_IN", I2S_SINK(obj));
    i2s_source_port_init(&s->pcm_out, DEVICE(obj), "PCM_OUT", I2S_SOURCE(obj));
    i2s_sink_port_add_pin(&s->pcm_in, "PCM_IN");
    i2s_source_port_add_pin(&s->pcm_out, "PCM_OUT");
    fifo8_create(&s->microphone, BRF6150_PCM_BUFFER_BYTES);
    fifo8_create(&s->speaker, BRF6150_PCM_BUFFER_BYTES);
    timer_init_us(&s->boot_timer, QEMU_CLOCK_VIRTUAL, brf6150_boot_complete, s);
    timer_init_ns(&s->sco_timer, QEMU_CLOCK_VIRTUAL, brf6150_sco_transmit, s);
    timer_init_ns(&s->tx_timer, QEMU_CLOCK_VIRTUAL, brf6150_tx, s);
    timer_init_ms(&s->inquiry_timer, QEMU_CLOCK_VIRTUAL, brf6150_inquiry_complete, s);
    timer_init_ns(&s->wake_timer, QEMU_CLOCK_VIRTUAL, brf6150_wake, s);
    timer_init_ns(&s->idle_timer, QEMU_CLOCK_VIRTUAL, brf6150_idle, s);
    s->links = g_hash_table_new_full(g_direct_hash, g_direct_equal, NULL, g_free);
    fifo8_create(&s->tx, BRF6150_TX_FIFO_BYTES);
    qdev_init_gpio_in_named(DEVICE(obj), brf6150_handle_nshut_down, "NSHUT_DOWN", 1);
    power_input_init(&s->vdd_in, DEVICE(obj), &brf6150_vdd_in, brf6150_handle_supply);
    power_input_init(&s->vdd_io, DEVICE(obj), &brf6150_vdd_io, brf6150_handle_supply);
    qdev_init_gpio_in_named(DEVICE(obj), brf6150_set_cts, "CTS_HCI", 1);
    qdev_init_gpio_out_named(DEVICE(obj), &s->txd, "TX_HCI", 1);
    qdev_init_gpio_out_named(DEVICE(obj), &s->rts, "RTS_HCI", 1);
    qdev_init_gpio_in_named(DEVICE(obj), brf6150_handle_rx_level, "RX_HCI", 1);
    uart_port_init(DEVICE(obj), &s->uart, "HCI", &brf6150_uart_ops);
    pin_group_add_port(DEVICE(obj), "HCI", &uart_pin_protocol, uart_lines, "HCI");
    brf6150_set_enabled(s, false);
}

static void brf6150_realize(DeviceState *dev, Error **_errp) {
    BRF6150State *s = BRF6150(dev);
    debug_channel_init_device_regs(&s->dbg, dev, &brf6150_debug_regs);
    qemu_guest_getrandom_nofail(s->address, sizeof(s->address));
    s->address[5] = 2;
    if (qemu_chr_fe_backend_connected(&s->hci.chr)) {
        hci_transport_init(&s->hci, s, brf6150_remote_packet, brf6150_can_receive);
#ifdef CONFIG_WASM_UI
        qemu_chr_fe_set_open(&s->hci.chr, s->enabled);
#endif
    }
}

static void brf6150_unrealize(DeviceState *dev) {
    BRF6150State *s = BRF6150(dev);
    hci_transport_cleanup(&s->hci);
    s->resetting = false;
    s->address_set = false;
    brf6150_power_off(s);
    debug_channel_cleanup(&s->dbg);
}

static void brf6150_finalize(Object *obj) {
    BRF6150State *s = BRF6150(obj);
    timer_deinit(&s->boot_timer);
    timer_deinit(&s->wake_timer);
    timer_deinit(&s->tx_timer);
    timer_deinit(&s->idle_timer);
    timer_deinit(&s->inquiry_timer);
    timer_deinit(&s->sco_timer);
    fifo8_destroy(&s->microphone);
    fifo8_destroy(&s->speaker);
    g_hash_table_destroy(s->links);
    fifo8_destroy(&s->tx);
}

static const Property brf6150_properties[] = {
    DEFINE_PROP_BOOL("hci-address-extension", BRF6150State, hci.address_extension, false),
    DEFINE_PROP_BOOL("external-radio", BRF6150State, external_radio, false),
    DEFINE_PROP_CHR("hci", BRF6150State, hci.chr),
};

static void brf6150_class_init(ObjectClass *klass, const void *_data) {
    DeviceClass *dc = DEVICE_CLASS(klass);
    device_class_set_props(dc, brf6150_properties);
    dc->realize = brf6150_realize;
    dc->unrealize = brf6150_unrealize;
    I2S_SINK_CLASS(klass)->configure = brf6150_pcm_configure_input;
    I2S_SINK_CLASS(klass)->write = brf6150_pcm_write;
    I2S_SOURCE_CLASS(klass)->configure = brf6150_pcm_configure_output;
    I2S_SOURCE_CLASS(klass)->read = brf6150_pcm_read;
}

static const TypeInfo brf6150_type = {
    .name = TYPE_BRF6150,
    .parent = TYPE_DEVICE,
    .instance_size = sizeof(BRF6150State),
    .instance_init = brf6150_init,
    .instance_finalize = brf6150_finalize,
    .class_init = brf6150_class_init,
    .interfaces = (const InterfaceInfo[]) {
        { TYPE_I2S_SINK },
        { TYPE_I2S_SOURCE },
        { }
    },
};

static void brf6150_register_types(void) {
    type_register_static(&brf6150_type);
}

type_init(brf6150_register_types)
