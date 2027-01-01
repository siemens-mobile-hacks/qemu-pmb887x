/* SPDX-License-Identifier: GPL-2.0-or-later */
#include "qemu/osdep.h"
#include "hw/core/irq.h"
#include "qemu/timer.h"

#include "firmware-bluetooth.h"

#define BLUETOOTH_COMMANDS_DELAY_NS (20 * SCALE_US)
/* The ARM gives the length of an inquiry and of a page as repeated trains of 10 ms. */
#define BLUETOOTH_TRAIN_NS (10 * SCALE_MS)

/* The indices of the rings count 16-bit words from the start of the shared memory. */
#define BLUETOOTH_COMMANDS_FIRST 0x3E6E
#define BLUETOOTH_COMMANDS_WORDS 10
#define BLUETOOTH_EVENTS_FIRST 0x3D2C
#define BLUETOOTH_EVENTS_WORDS 100
#define BLUETOOTH_EVENTS_OVERRUN 0xFFFF

/* Shared memory of the module, offsets in the window of the DSP. */
#define BLUETOOTH_CELL_RX_LMP_FREED 0x007B22
#define BLUETOOTH_CELL_RX_L2CAP_FREED 0x007B26
#define BLUETOOTH_CELL_EVENTS_OVERRUN 0x007B92
#define BLUETOOTH_CELL_COMMANDS_WRITE 0x007BB0
#define BLUETOOTH_CELL_COMMANDS_READ 0x007BB2
#define BLUETOOTH_CELL_EVENTS_WRITE 0x007BB4
#define BLUETOOTH_CELL_EVENTS_READ 0x007BB6
#define BLUETOOTH_CELL_SBI_READ_REG 0x007CF0
#define BLUETOOTH_CELL_SBI_WRITE_REG 0x007CF4
#define BLUETOOTH_CELL_SBI_WRITE_VALUE 0x007CF6
#define BLUETOOTH_CELL_EVENTS_PENDING 0x007E0E
#define BLUETOOTH_CELL_PAGE_TRAINS 0x007EE0
#define BLUETOOTH_CELL_PAGE_REPEATS 0x007EE2
#define BLUETOOTH_CELL_INQUIRY_TRAINS 0x007EE4
#define BLUETOOTH_CELL_INQUIRY_REPEATS 0x007EE6

enum BluetoothCommand {
    BLUETOOTH_CMD_GOTO_STANDBY = 0x01,
    BLUETOOTH_CMD_RESET_RFU = 0x02,
    BLUETOOTH_CMD_RESET_CORE = 0x03,
    BLUETOOTH_CMD_SBI_READ = 0x04,
    BLUETOOTH_CMD_SBI_WRITE = 0x05,
    BLUETOOTH_CMD_RESET_SBI = 0x06,
    BLUETOOTH_CMD_WAKE_UP = 0x07,
    BLUETOOTH_CMD_DISABLE_RFU = 0x08,
    BLUETOOTH_CMD_PREPARE_SWAP = 0x09,
    BLUETOOTH_CMD_RESTORE_SWAP = 0x0A,
    BLUETOOTH_CMD_STOP_SCAN = 0x0B,
    BLUETOOTH_CMD_END_PAGE_INQUIRY = 0x0C,
    BLUETOOTH_CMD_STOP_RX_L2CAP = 0x0F,
    BLUETOOTH_CMD_START_RX_L2CAP = 0x10,
    BLUETOOTH_CMD_INQUIRY = 0x11,
    BLUETOOTH_CMD_START_SCAN = 0x12,
    BLUETOOTH_CMD_PAGE = 0x13,
    BLUETOOTH_CMD_FLUSH_BUFFER = 0x1D,
    BLUETOOTH_CMD_PAUSE_TEST_MODE = 0x1F,
    BLUETOOTH_CMD_ROLE_SWITCH = 0x21,
    BLUETOOTH_CMD_DETACH_DEVICE = 0x23,
};

enum BluetoothEvent {
    BLUETOOTH_EVENT_STANDBY_COMPLETE = 0x01,
    BLUETOOTH_EVENT_SBI_WRITTEN = 0x02,
    BLUETOOTH_EVENT_SBI_READ = 0x03,
    BLUETOOTH_EVENT_AWAKE = 0x05,
    BLUETOOTH_EVENT_PAGE_FAILED = 0x07,
    BLUETOOTH_EVENT_INQUIRY_COMPLETE = 0x0D,
    BLUETOOTH_EVENT_BUFFER_FLUSHED = 0x20,
    BLUETOOTH_EVENT_RFU_RESET = 0x26,
    BLUETOOTH_EVENT_SWAP_ENABLED = 0x27,
    BLUETOOTH_EVENT_SWAP_RESTORED = 0x28,
    BLUETOOTH_EVENT_SBI_RESET = 0x32,
    BLUETOOTH_EVENT_L2CAP_STOPPED = 0x33,
    BLUETOOTH_EVENT_L2CAP_STARTED = 0x34,
    BLUETOOTH_EVENT_DEVICE_DETACHED = 0x35,
    BLUETOOTH_EVENT_SCAN_STOPPED = 0x38,
    BLUETOOTH_EVENT_RFU_DISABLED = 0x39,
};

enum BluetoothOperation {
    BLUETOOTH_OPERATION_NONE,
    BLUETOOTH_OPERATION_INQUIRY,
    BLUETOOTH_OPERATION_PAGE,
};

struct MdspBluetooth {
    QcomMdsp *dsp;
    QEMUTimer *commands_timer;
    QEMUTimer *operation_timer;
    bool is_active;
    bool is_command_pending;
    enum BluetoothOperation operation;
    int64_t operation_remaining_ns;
    uint16_t paged_device;
};

static bool bluetooth_is_ring_index(uint16_t index, uint16_t first, uint16_t words) {
    return index >= first && index < first + words;
}

static uint16_t bluetooth_get_next_index(uint16_t index, uint16_t first, uint16_t words) {
    return index + 1 == first + words ? first : index + 1;
}

static void bluetooth_send_words(MdspBluetooth *bt, const uint16_t *words, size_t count) {
    QcomMdsp *dsp = bt->dsp;
    uint16_t read = mdsp_read16(dsp, BLUETOOTH_CELL_EVENTS_READ);
    uint16_t write = mdsp_read16(dsp, BLUETOOTH_CELL_EVENTS_WRITE);

    if (!bluetooth_is_ring_index(write, BLUETOOTH_EVENTS_FIRST, BLUETOOTH_EVENTS_WORDS)) {
        DEBUG_GUEST_ERROR(&dsp->dbg, "Bluetooth event index %04X\n", write);
        return;
    }
    for (size_t i = 0; i < count; i++) {
        uint16_t next = bluetooth_get_next_index(write, BLUETOOTH_EVENTS_FIRST, BLUETOOTH_EVENTS_WORDS);

        if (next == read) {
            mdsp_write16(dsp, BLUETOOTH_CELL_EVENTS_OVERRUN, BLUETOOTH_EVENTS_OVERRUN);
            return;
        }
        mdsp_write16(dsp, write * 2, words[i]);
        write = next;
    }
    mdsp_write16(dsp, BLUETOOTH_CELL_EVENTS_WRITE, write);
    mdsp_write16(dsp, BLUETOOTH_CELL_EVENTS_PENDING, 1);
    qemu_irq_pulse(dsp->irqs[MDSP_IRQ_INT5]);
}

static void bluetooth_send_event(MdspBluetooth *bt, enum BluetoothEvent event) {
    uint16_t words[] = { event };

    bluetooth_send_words(bt, words, ARRAY_SIZE(words));
}

static void bluetooth_send_event_with_value(MdspBluetooth *bt, enum BluetoothEvent event, uint16_t value) {
    uint16_t words[] = { event, value };

    bluetooth_send_words(bt, words, ARRAY_SIZE(words));
}

static void bluetooth_schedule_operation(MdspBluetooth *bt) {
    timer_mod_ns(bt->operation_timer, qemu_clock_get_ns(QEMU_CLOCK_VIRTUAL) + bt->operation_remaining_ns);
}

static void bluetooth_start_operation(MdspBluetooth *bt, enum BluetoothOperation operation, uint32_t trains) {
    bt->operation = operation;
    bt->operation_remaining_ns = (int64_t) trains * BLUETOOTH_TRAIN_NS;
    bluetooth_schedule_operation(bt);
}

static void bluetooth_cancel_operation(MdspBluetooth *bt) {
    timer_del(bt->operation_timer);
    bt->operation = BLUETOOTH_OPERATION_NONE;
}

static void bluetooth_finish_operation(void *opaque) {
    MdspBluetooth *bt = opaque;
    enum BluetoothOperation operation = bt->operation;

    bluetooth_cancel_operation(bt);
    switch (operation) {
        case BLUETOOTH_OPERATION_NONE:
            break;
        case BLUETOOTH_OPERATION_INQUIRY:
            bluetooth_send_event(bt, BLUETOOTH_EVENT_INQUIRY_COMPLETE);
            break;
        case BLUETOOTH_OPERATION_PAGE:
            bluetooth_send_event_with_value(bt, BLUETOOTH_EVENT_PAGE_FAILED, bt->paged_device);
            break;
    }
}

static void bluetooth_start_inquiry(MdspBluetooth *bt) {
    uint32_t trains = mdsp_read16(bt->dsp, BLUETOOTH_CELL_INQUIRY_TRAINS);
    uint32_t repeats = mdsp_read16(bt->dsp, BLUETOOTH_CELL_INQUIRY_REPEATS);

    bluetooth_start_operation(bt, BLUETOOTH_OPERATION_INQUIRY, trains * repeats);
}

static void bluetooth_start_page(MdspBluetooth *bt, uint16_t device) {
    uint32_t trains = mdsp_read16(bt->dsp, BLUETOOTH_CELL_PAGE_TRAINS);
    uint32_t repeats = mdsp_read16(bt->dsp, BLUETOOTH_CELL_PAGE_REPEATS);

    bt->paged_device = device;
    bluetooth_start_operation(bt, BLUETOOTH_OPERATION_PAGE, trains * repeats);
}

/* The radio chip is not modeled, its registers read as zero. */
static void bluetooth_read_sbi(MdspBluetooth *bt) {
    uint16_t reg = mdsp_read16(bt->dsp, BLUETOOTH_CELL_SBI_READ_REG);

    DEBUG_UNIMP(&bt->dsp->dbg, "read of the Bluetooth radio register %02X\n", reg);
    bluetooth_send_event_with_value(bt, BLUETOOTH_EVENT_SBI_READ, reg << 8);
}

static void bluetooth_write_sbi(MdspBluetooth *bt) {
    uint16_t reg = mdsp_read16(bt->dsp, BLUETOOTH_CELL_SBI_WRITE_REG);
    uint16_t value = mdsp_read16(bt->dsp, BLUETOOTH_CELL_SBI_WRITE_VALUE);

    DEBUG_UNIMP(&bt->dsp->dbg, "write of the Bluetooth radio register %02X = %02X\n", reg, value);
    bluetooth_send_event_with_value(bt, BLUETOOTH_EVENT_SBI_WRITTEN, (reg << 8) | (value & 0xFF));
}

static bool bluetooth_has_device(uint16_t command) {
    return (command >= BLUETOOTH_CMD_START_SCAN && command <= BLUETOOTH_CMD_PAUSE_TEST_MODE) ||
        (command >= BLUETOOTH_CMD_ROLE_SWITCH && command <= BLUETOOTH_CMD_DETACH_DEVICE);
}

static void bluetooth_execute_command(MdspBluetooth *bt, uint16_t command, uint16_t device) {
    DEBUG_LOG(&bt->dsp->dbg, "Bluetooth command %02X, device %u\n", command, device);
    switch (command) {
        case BLUETOOTH_CMD_GOTO_STANDBY:
        case BLUETOOTH_CMD_RESET_CORE:
            bluetooth_cancel_operation(bt);
            bluetooth_send_event(bt, BLUETOOTH_EVENT_STANDBY_COMPLETE);
            break;
        case BLUETOOTH_CMD_RESET_RFU:
            bluetooth_send_event(bt, BLUETOOTH_EVENT_RFU_RESET);
            break;
        case BLUETOOTH_CMD_SBI_READ:
            bluetooth_read_sbi(bt);
            break;
        case BLUETOOTH_CMD_SBI_WRITE:
            bluetooth_write_sbi(bt);
            break;
        case BLUETOOTH_CMD_RESET_SBI:
            bluetooth_send_event(bt, BLUETOOTH_EVENT_SBI_RESET);
            break;
        case BLUETOOTH_CMD_WAKE_UP:
            bluetooth_send_event(bt, BLUETOOTH_EVENT_AWAKE);
            break;
        case BLUETOOTH_CMD_DISABLE_RFU:
            bluetooth_send_event(bt, BLUETOOTH_EVENT_RFU_DISABLED);
            break;
        case BLUETOOTH_CMD_PREPARE_SWAP:
            bluetooth_send_event(bt, BLUETOOTH_EVENT_SWAP_ENABLED);
            break;
        case BLUETOOTH_CMD_RESTORE_SWAP:
            bluetooth_send_event(bt, BLUETOOTH_EVENT_SWAP_RESTORED);
            break;
        case BLUETOOTH_CMD_STOP_SCAN:
            bluetooth_cancel_operation(bt);
            bluetooth_send_event(bt, BLUETOOTH_EVENT_SCAN_STOPPED);
            break;
        case BLUETOOTH_CMD_END_PAGE_INQUIRY:
            bluetooth_finish_operation(bt);
            break;
        case BLUETOOTH_CMD_STOP_RX_L2CAP:
            bluetooth_send_event(bt, BLUETOOTH_EVENT_L2CAP_STOPPED);
            break;
        case BLUETOOTH_CMD_START_RX_L2CAP:
            bluetooth_send_event(bt, BLUETOOTH_EVENT_L2CAP_STARTED);
            break;
        case BLUETOOTH_CMD_INQUIRY:
            bluetooth_start_inquiry(bt);
            break;
        case BLUETOOTH_CMD_START_SCAN:
            break;
        case BLUETOOTH_CMD_PAGE:
            bluetooth_start_page(bt, device);
            break;
        case BLUETOOTH_CMD_FLUSH_BUFFER:
            bluetooth_send_event_with_value(bt, BLUETOOTH_EVENT_BUFFER_FLUSHED, device);
            break;
        case BLUETOOTH_CMD_DETACH_DEVICE:
            bluetooth_send_event_with_value(bt, BLUETOOTH_EVENT_DEVICE_DETACHED, device);
            break;
        default:
            DEBUG_UNIMP(&bt->dsp->dbg, "Bluetooth command %02X\n", command);
            break;
    }
}

static uint16_t bluetooth_receive_word(MdspBluetooth *bt) {
    uint16_t read = mdsp_read16(bt->dsp, BLUETOOTH_CELL_COMMANDS_READ);
    uint16_t next = bluetooth_get_next_index(read, BLUETOOTH_COMMANDS_FIRST, BLUETOOTH_COMMANDS_WORDS);

    mdsp_write16(bt->dsp, BLUETOOTH_CELL_COMMANDS_READ, next);
    return mdsp_read16(bt->dsp, read * 2);
}

static void bluetooth_execute_commands(void *opaque) {
    MdspBluetooth *bt = opaque;
    uint16_t read = mdsp_read16(bt->dsp, BLUETOOTH_CELL_COMMANDS_READ);
    uint16_t write = mdsp_read16(bt->dsp, BLUETOOTH_CELL_COMMANDS_WRITE);

    bt->is_command_pending = false;
    if (
        !bluetooth_is_ring_index(read, BLUETOOTH_COMMANDS_FIRST, BLUETOOTH_COMMANDS_WORDS) ||
        !bluetooth_is_ring_index(write, BLUETOOTH_COMMANDS_FIRST, BLUETOOTH_COMMANDS_WORDS)
    ) {
        DEBUG_GUEST_ERROR(&bt->dsp->dbg, "Bluetooth command indices %04X, %04X\n", read, write);
        return;
    }

    int words = (write - read + BLUETOOTH_COMMANDS_WORDS) % BLUETOOTH_COMMANDS_WORDS;
    while (words > 0) {
        uint16_t command = bluetooth_receive_word(bt);
        uint16_t device = 0;

        words--;
        if (bluetooth_has_device(command)) {
            if (!words) {
                DEBUG_GUEST_ERROR(&bt->dsp->dbg, "Bluetooth command %02X without a device\n", command);
                return;
            }
            device = bluetooth_receive_word(bt);
            words--;
        }
        bluetooth_execute_command(bt, command, device);
    }
}

static void bluetooth_schedule_commands(MdspBluetooth *bt) {
    timer_mod_ns(bt->commands_timer, qemu_clock_get_ns(QEMU_CLOCK_VIRTUAL) + BLUETOOTH_COMMANDS_DELAY_NS);
}

MdspBluetooth *mdsp_bluetooth_new(QcomMdsp *dsp) {
    MdspBluetooth *bt = g_new0(MdspBluetooth, 1);

    bt->dsp = dsp;
    bt->commands_timer = timer_new_ns(QEMU_CLOCK_VIRTUAL, bluetooth_execute_commands, bt);
    bt->operation_timer = timer_new_ns(QEMU_CLOCK_VIRTUAL, bluetooth_finish_operation, bt);
    return bt;
}

void mdsp_bluetooth_free(MdspBluetooth *bt) {
    timer_free(bt->commands_timer);
    timer_free(bt->operation_timer);
    g_free(bt);
}

void mdsp_bluetooth_start(MdspBluetooth *bt) {
    bt->is_active = true;
    mdsp_write16(bt->dsp, BLUETOOTH_CELL_COMMANDS_WRITE, BLUETOOTH_COMMANDS_FIRST);
    mdsp_write16(bt->dsp, BLUETOOTH_CELL_COMMANDS_READ, BLUETOOTH_COMMANDS_FIRST);
    mdsp_write16(bt->dsp, BLUETOOTH_CELL_EVENTS_WRITE, BLUETOOTH_EVENTS_FIRST);
    mdsp_write16(bt->dsp, BLUETOOTH_CELL_EVENTS_READ, BLUETOOTH_EVENTS_FIRST);
    mdsp_write16(bt->dsp, BLUETOOTH_CELL_EVENTS_OVERRUN, 0);
    mdsp_write16(bt->dsp, BLUETOOTH_CELL_EVENTS_PENDING, 0);
    mdsp_write16(bt->dsp, BLUETOOTH_CELL_RX_LMP_FREED, 0);
    mdsp_write16(bt->dsp, BLUETOOTH_CELL_RX_L2CAP_FREED, 0);
}

void mdsp_bluetooth_stop(MdspBluetooth *bt) {
    timer_del(bt->commands_timer);
    bluetooth_cancel_operation(bt);
    bt->is_active = false;
    bt->is_command_pending = false;
}

void mdsp_bluetooth_pause(MdspBluetooth *bt) {
    timer_del(bt->commands_timer);
    if (timer_pending(bt->operation_timer)) {
        int64_t end_ns = timer_expire_time_ns(bt->operation_timer);

        bt->operation_remaining_ns = MAX(end_ns - qemu_clock_get_ns(QEMU_CLOCK_VIRTUAL), 0);
        timer_del(bt->operation_timer);
    }
}

void mdsp_bluetooth_resume(MdspBluetooth *bt) {
    if (bt->is_command_pending)
        bluetooth_schedule_commands(bt);
    if (bt->operation != BLUETOOTH_OPERATION_NONE && !timer_pending(bt->operation_timer))
        bluetooth_schedule_operation(bt);
}

void mdsp_bluetooth_handle_command_interrupt(MdspBluetooth *bt) {
    if (!bt->is_active) {
        DEBUG_UNIMP(&bt->dsp->dbg, "Bluetooth command without the Bluetooth module\n");
        return;
    }
    bt->is_command_pending = true;
    bluetooth_schedule_commands(bt);
}
