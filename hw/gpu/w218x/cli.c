/* SPDX-License-Identifier: GPL-2.0-or-later */
#include "qemu/osdep.h"
#include "qemu/bitops.h"
#include "qemu/bswap.h"

#include "regs.h"
#include "w218x.h"

#define SINGLE_COMMAND_FLAGS \
    (W218X_CLI_COMMAND_LENGTH_UNK22 | W218X_CLI_COMMAND_LENGTH_UNK29 | W218X_CLI_COMMAND_LENGTH_UNK31)
#define RGB_FORMAT_SLOW BIT(2)
#define BUS_WIDTH_8 2
#define WORD_BYTES 2
#define BUS_BYTES_PER_WORD_MAX 3

/* Codes of CLI_PORT_CNTL.RGB_FORMAT, measured on a W2182; the others send a word high byte first. */
enum RgbFormat {
    RGB_FORMAT_PACKED_444 = 0,
    RGB_FORMAT_LOW_BYTE_FIRST = 3,
    RGB_FORMAT_1555_TO_666 = 4,
};

/*
 * Measured on a W2182 at the reset clocks: the start time of a transfer and the time of a byte by LCD_BUS_WIDTH and
 * RGB_FORMAT bit 2. LCD_BUS_WIDTH 0 and the pair (1, 1) are estimates.
 */
#define TRANSFER_START_NS 96000

static const uint16_t BYTE_TIMES_NS[4][2] = {
    { 565, 1130 },
    { 565, 1130 },
    { 360, 720 },
    { 250, 360 },
};

static uint32_t cli_get_bus_width(W218xState *s) {
    uint32_t port = s->mm[W218X_CLI_PORT_CNTL / 4];

    return (port & W218X_CLI_PORT_CNTL_LCD_BUS_WIDTH) >> W218X_CLI_PORT_CNTL_LCD_BUS_WIDTH_SHIFT;
}

static uint32_t cli_get_rgb_format(W218xState *s) {
    uint32_t port = s->mm[W218X_CLI_PORT_CNTL / 4];

    return (port & W218X_CLI_PORT_CNTL_RGB_FORMAT) >> W218X_CLI_PORT_CNTL_RGB_FORMAT_SHIFT;
}

static int64_t cli_get_byte_ns(W218xState *s) {
    return BYTE_TIMES_NS[cli_get_bus_width(s)][(cli_get_rgb_format(s) & RGB_FORMAT_SLOW) != 0];
}

static uint32_t cli_get_commands(W218xState *s) {
    return s->mm[W218X_CLI_COMMAND_LENGTH / 4] & W218X_CLI_COMMAND_LENGTH_COMMAND_LENGTH;
}

static uint32_t cli_get_data_bytes(W218xState *s) {
    return s->mm[W218X_CLI_DATA_LENGTH / 4] & W218X_CLI_DATA_LENGTH_DATA_LENGTH;
}

static bool cli_can_complete(uint32_t command_length, uint32_t commands, uint32_t data) {
    bool is_single_command = commands == 1 && (command_length & SINGLE_COMMAND_FLAGS);

    if (commands + data == 0 || (data & 1))
        return false;
    return !(commands & 1) || is_single_command;
}

void w218x_cli_start(W218xState *s) {
    uint32_t control = s->mm[W218X_CLI_CNTL / 4];
    uint32_t command_length = s->mm[W218X_CLI_COMMAND_LENGTH / 4];
    uint32_t commands = cli_get_commands(s);
    uint32_t data = cli_get_data_bytes(s);

    if (!(control & W218X_CLI_CNTL_EN_CLI) || !(control & W218X_CLI_CNTL_RESET_CLI))
        return;
    if (!cli_can_complete(command_length, commands, data)) {
        DEBUG_GUEST_ERROR(&s->dbg, "CLI transfer of %u + %u bytes never completes\n", commands, data);
        return;
    }

    int64_t duration_ns = TRANSFER_START_NS + (commands + data) * cli_get_byte_ns(s);
    timer_mod(&s->cli_timer, qemu_clock_get_ns(QEMU_CLOCK_VIRTUAL) + duration_ns);
}

void w218x_cli_update(W218xState *s) {
    if (!(s->mm[W218X_CLI_CNTL / 4] & W218X_CLI_CNTL_RESET_CLI))
        timer_del(&s->cli_timer);
}

static uint8_t expand_channel_5_to_6(uint8_t value) {
    return (value << 1) | (value >> 4);
}

static size_t cli_encode_words(enum RgbFormat format, const uint8_t *memory, size_t words, uint32_t *out) {
    size_t count = 0;

    for (size_t i = 0; i < words; i++) {
        uint16_t word = lduw_le_p(&memory[i * WORD_BYTES]);

        switch (format) {
            case RGB_FORMAT_PACKED_444:
                if (i % 2 == 0) {
                    out[count++] = extract32(word, 4, 8);
                    out[count++] = extract32(word, 0, 4) << 4;
                } else {
                    out[count - 1] |= extract32(word, 8, 4);
                    out[count++] = extract32(word, 0, 8);
                }
                break;
            case RGB_FORMAT_LOW_BYTE_FIRST:
                out[count++] = extract32(word, 0, 8);
                out[count++] = extract32(word, 8, 8);
                break;
            case RGB_FORMAT_1555_TO_666:
                out[count++] = expand_channel_5_to_6(extract32(word, 10, 5));
                out[count++] = expand_channel_5_to_6(extract32(word, 5, 5));
                out[count++] = expand_channel_5_to_6(extract32(word, 0, 5));
                break;
            default:
                out[count++] = extract32(word, 8, 8);
                out[count++] = extract32(word, 0, 8);
                break;
        }
    }
    return count;
}

static void cli_send_commands(W218xState *s, bool is_phase_inverted) {
    uint32_t size = cli_get_commands(s);
    const uint8_t *memory = w218x_get_memory(s, s->mm[W218X_CLI_OFFSET / 4] & W218X_CLI_OFFSET_CLI_OFFSET, size);

    if (!size || !memory)
        return;

    g_autofree uint32_t *bytes = g_new(uint32_t, size);
    for (uint32_t i = 0; i < size; i++)
        bytes[i] = memory[i];
    w218x_lcd_pads_send(s, !is_phase_inverted, bytes, size);
}

/* Measured: a data address two bytes after a dword starts at that dword. */
static void cli_send_data(W218xState *s, bool is_phase_inverted) {
    uint32_t size = cli_get_data_bytes(s);
    uint32_t address = s->mm[W218X_CLI_DATA_OFFSET / 4] & W218X_CLI_DATA_OFFSET_DATA_OFFSET & ~3;
    const uint8_t *memory = w218x_get_memory(s, address, size);

    if (!size || !memory)
        return;

    size_t words = size / WORD_BYTES;
    g_autofree uint32_t *bytes = g_new(uint32_t, words * BUS_BYTES_PER_WORD_MAX);
    size_t count = cli_encode_words(cli_get_rgb_format(s), memory, words, bytes);
    w218x_lcd_pads_send(s, is_phase_inverted, bytes, count);
}

/* CLI1 reaches the panel only through the TFT-CLI port; the bytes of the other bus widths were not measured. */
static void cli_send(W218xState *s) {
    bool is_phase_inverted =
        (s->mm[W218X_CLI_PORT_CNTL / 4] & W218X_CLI_PORT_CNTL_COMMAND_IMAGE_PHASE_INVERT) != 0;

    if (!(s->mm[W218X_CLI_ACCESS_CNTL / 4] & W218X_CLI_ACCESS_CNTL_CLI1_ON_TFT_PORT))
        return;
    if (cli_get_bus_width(s) != BUS_WIDTH_8) {
        DEBUG_UNIMP(&s->dbg, "CLI transfer with LCD_BUS_WIDTH %u\n", cli_get_bus_width(s));
        return;
    }
    cli_send_commands(s, is_phase_inverted);
    cli_send_data(s, is_phase_inverted);
}

static void cli_handle_complete(void *opaque) {
    W218xState *s = opaque;

    cli_send(s);

    s->mm[W218X_GEN_INT_STATUS / 4] |= W218X_GEN_INT_STATUS_CLI_ACTIVE_STAT;
    w218x_irq_update(s);
}

void w218x_cli_init(W218xState *s) {
    timer_init_ns(&s->cli_timer, QEMU_CLOCK_VIRTUAL, cli_handle_complete, s);
}
