/* SPDX-License-Identifier: GPL-2.0-or-later */
#include "qemu/osdep.h"
#include "qemu/bitops.h"
#include "qemu/bswap.h"
#include "qemu/host-utils.h"

#include "regs.h"
#include "w218x.h"

#define SINGLE_COMMAND_FLAGS \
    (W218X_CLI_COMMAND_LENGTH_UNK22 | W218X_CLI_COMMAND_LENGTH_UNK29 | W218X_CLI_COMMAND_LENGTH_UNK31)
#define WORD_BYTES 2
#define RGB666_CHANNEL_BITS 6
#define MEMORY_WORD_BYTES 4
#define BUS_CYCLES_PER_WORD_MAX 3
#define PHASES_PER_CYCLE 2

typedef struct CliByteTimes CliByteTimes;

/* Codes of CLI_PORT_CNTL.LCD_BUS_WIDTH that an 8-bit panel can use. */
enum BusWidth {
    BUS_WIDTH_8 = 2,
    BUS_WIDTH_16 = 3,
};

/* Codes of CLI_PORT_CNTL.RGB_FORMAT, measured on a W2182; the others send a word high byte first. */
enum RgbFormat {
    RGB_FORMAT_PACKED_444 = 0,
    RGB_FORMAT_565 = 1,
    RGB_FORMAT_LOW_BYTE_FIRST = 3,
    RGB_FORMAT_1555_TO_666 = 4,
};

/* Measured on a W2182 at the reset clocks: the time from the last byte of a transfer to its end. */
#define TRANSFER_OVERHEAD_NS 96000

struct CliByteTimes {
    uint16_t packed_444_ns;
    uint16_t rgb666_ns;
    uint16_t other_ns;
};

/* Measured on a W2182 at the reset clocks, by LCD_BUS_WIDTH. */
static const CliByteTimes BYTE_TIMES[] = {
    { 565, 1150, 766 },
    { 565, 1150, 766 },
    { 360, 720, 486 },
    { 250, 360, 250 },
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
    const CliByteTimes *times = &BYTE_TIMES[cli_get_bus_width(s)];

    switch (cli_get_rgb_format(s)) {
        case RGB_FORMAT_PACKED_444:
            return times->packed_444_ns;
        case RGB_FORMAT_1555_TO_666:
            return times->rgb666_ns;
        default:
            return times->other_ns;
    }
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

static int64_t cli_get_bytes_ns(W218xState *s) {
    return (cli_get_commands(s) + cli_get_data_bytes(s)) * cli_get_byte_ns(s);
}

static void cli_start(W218xState *s, uint32_t data_address) {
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

    s->cli.data_address = data_address;
    s->cli.start_ns = qemu_clock_get_ns(QEMU_CLOCK_VIRTUAL);
    timer_mod(&s->cli.timer, s->cli.start_ns + TRANSFER_OVERHEAD_NS + cli_get_bytes_ns(s));
}

static bool cli_waits_for_images(W218xState *s) {
    return (s->mm[W218X_CLI_PORT_CNTL / 4] & W218X_CLI_PORT_CNTL_VIP_TRIGGER) != 0;
}

/* Measured on a W2182: with VIP_TRIGGER a transfer that the host starts never completes. */
void w218x_cli_trigger(W218xState *s) {
    if (cli_waits_for_images(s)) {
        DEBUG_GUEST_ERROR(&s->dbg, "CLI transfer started by TRIGGER_CLI with VIP_TRIGGER\n");
        return;
    }
    cli_start(s, s->mm[W218X_CLI_DATA_OFFSET / 4] & W218X_CLI_DATA_OFFSET_DATA_OFFSET);
}

/* Measured on a W2182: images in odd buffers are sent from CLI_VIP_OFFSET, those in even ones from CLI_DATA_OFFSET. */
void w218x_cli_handle_image(W218xState *s, uint32_t buffer) {
    if (!cli_waits_for_images(s))
        return;
    if (buffer & 1) {
        cli_start(s, s->mm[W218X_CLI_VIP_OFFSET / 4] & W218X_CLI_VIP_OFFSET_VIP_OFFSET);
    } else {
        cli_start(s, s->mm[W218X_CLI_DATA_OFFSET / 4] & W218X_CLI_DATA_OFFSET_DATA_OFFSET);
    }
}

void w218x_cli_update(W218xState *s) {
    if (!(s->mm[W218X_CLI_CNTL / 4] & W218X_CLI_CNTL_RESET_CLI))
        timer_del(&s->cli.timer);
}

static uint32_t cli_reverse_channel(uint32_t channel, uint32_t bits) {
    return revbit32(channel) >> (32 - bits);
}

static uint16_t cli_arrange_rgb565(uint32_t port, uint16_t word) {
    uint32_t red = extract32(word, 11, 5);
    uint32_t green = extract32(word, 5, 6);
    uint32_t blue = extract32(word, 0, 5);

    if (port & W218X_CLI_PORT_CNTL_COLOR_MSB_LSB_FLIP) {
        red = cli_reverse_channel(red, 5);
        green = cli_reverse_channel(green, 6);
        blue = cli_reverse_channel(blue, 5);
    }
    if (port & W218X_CLI_PORT_CNTL_REDBLUE_SWAP)
        return (blue << 11) | (green << 5) | red;
    return (red << 11) | (green << 5) | blue;
}

static void cli_encode_rgb666(uint32_t port, uint16_t word, uint32_t *out) {
    bool is_swapped = (port & W218X_CLI_PORT_CNTL_REDBLUE_SWAP) != 0;
    uint32_t red_shift = is_swapped ? 0 : 10;
    uint32_t blue_shift = is_swapped ? 10 : 0;

    out[0] = w218x_expand_channel_5_to_6(extract32(word, red_shift, 5));
    out[1] = w218x_expand_channel_5_to_6(extract32(word, 5, 5));
    out[2] = w218x_expand_channel_5_to_6(extract32(word, blue_shift, 5));
    if (port & W218X_CLI_PORT_CNTL_COLOR_MSB_LSB_FLIP) {
        for (int i = 0; i < W218X_COLOR_CHANNELS; i++)
            out[i] = cli_reverse_channel(out[i], 6);
    }
}

/* Measured on a W2182: the swaps exchange the bytes and the halfwords of a memory word. */
static uint16_t cli_read_data_word(uint32_t port, const uint8_t *memory, size_t index) {
    size_t source = (port & W218X_CLI_PORT_CNTL_DATA_SWAP_MODE2) ? index ^ 1 : index;
    uint16_t word = lduw_le_p(&memory[source * WORD_BYTES]);

    return (port & W218X_CLI_PORT_CNTL_DATA_SWAP_MODE1) ? bswap16(word) : word;
}

/* Measured on a W2182: on 16 lines a cycle has two RGB666 channels, and the 8-bit panel bus the low byte of them. */
static size_t cli_pair_channels(uint32_t *channels, size_t count) {
    for (size_t i = 0; i < count / 2; i++)
        channels[i] = extract32((channels[i * 2] << RGB666_CHANNEL_BITS) | channels[i * 2 + 1], 0, 8);
    return count / 2;
}

static size_t cli_encode_words(W218xState *s, const uint8_t *memory, size_t words, uint32_t *out) {
    uint32_t port = s->mm[W218X_CLI_PORT_CNTL / 4];
    enum RgbFormat format = cli_get_rgb_format(s);
    bool is_wide = cli_get_bus_width(s) == BUS_WIDTH_16;
    size_t count = 0;

    for (size_t i = 0; i < words; i++) {
        uint16_t word = cli_read_data_word(port, memory, i);

        if (format == RGB_FORMAT_565)
            word = cli_arrange_rgb565(port, word);
        if (is_wide && format != RGB_FORMAT_1555_TO_666) {
            out[count++] = extract32(word, 0, 8);
            continue;
        }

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
                cli_encode_rgb666(port, word, &out[count]);
                count += W218X_COLOR_CHANNELS;
                break;
            default:
                out[count++] = extract32(word, 8, 8);
                out[count++] = extract32(word, 0, 8);
                break;
        }
    }
    if (is_wide && format == RGB_FORMAT_1555_TO_666)
        return cli_pair_channels(out, count);
    return count;
}

static const uint8_t *cli_get_memory(W218xState *s, uint32_t address, uint32_t size) {
    return size ? w218x_get_memory(s, address, ROUND_UP(size, MEMORY_WORD_BYTES)) : NULL;
}

/*
 * On 16 lines the 8-bit panel bus has the low byte of every halfword. Measured on a W2182: on 8 lines the last code of
 * LCD_TYPE exchanges the bytes of every pair.
 */
static size_t cli_encode_commands(W218xState *s, uint32_t *out) {
    uint32_t port = s->mm[W218X_CLI_PORT_CNTL / 4];
    uint32_t size = cli_get_commands(s);
    uint32_t step = cli_get_bus_width(s) == BUS_WIDTH_16 ? WORD_BYTES : 1;
    uint32_t swap = 0;
    size_t count = 0;
    const uint8_t *memory = cli_get_memory(s, s->mm[W218X_CLI_OFFSET / 4] & W218X_CLI_OFFSET_CLI_OFFSET, size);

    if (!memory)
        return 0;
    if (port & W218X_CLI_PORT_CNTL_COMMAND_SWAP_MODE1)
        swap |= 1;
    if (port & W218X_CLI_PORT_CNTL_COMMAND_SWAP_MODE2)
        swap |= 2;
    if (step == 1 && (port & W218X_CLI_PORT_CNTL_LCD_TYPE) == W218X_CLI_PORT_CNTL_LCD_TYPE)
        swap ^= 1;
    for (uint32_t i = 0; i < size; i += step)
        out[count++] = memory[i ^ swap];
    return count;
}

/* Measured on a W2182: a data address two bytes after a dword starts at that dword. */
static size_t cli_encode_data(W218xState *s, uint32_t *out) {
    bool is_packed = (s->mm[W218X_CLI_PORT_CNTL / 4] & W218X_CLI_PORT_CNTL_SOFTWARE_PACK_DATA) != 0;
    uint32_t command_address = s->mm[W218X_CLI_OFFSET / 4] & W218X_CLI_OFFSET_CLI_OFFSET;
    uint32_t start = is_packed ? command_address : s->cli.data_address;
    uint32_t size = cli_get_data_bytes(s);
    const uint8_t *memory = cli_get_memory(s, ROUND_DOWN(start, MEMORY_WORD_BYTES), size);

    return memory ? cli_encode_words(s, memory, size / WORD_BYTES, out) : 0;
}

/* Returns the bus cycles of the transfer: @commands of them first, @count in all. */
static uint32_t *cli_encode(W218xState *s, size_t *commands, size_t *count) {
    size_t words = cli_get_data_bytes(s) / WORD_BYTES;
    uint32_t *cycles = g_new(uint32_t, cli_get_commands(s) + (words * BUS_CYCLES_PER_WORD_MAX));

    *commands = cli_encode_commands(s, cycles);
    *count = *commands + cli_encode_data(s, &cycles[*commands]);
    return cycles;
}

/* CLI1 reaches the panel only through the TFT-CLI port. */
static bool cli_is_on_panel_port(W218xState *s) {
    uint32_t access = s->mm[W218X_CLI_ACCESS_CNTL / 4];
    uint32_t bus_width = cli_get_bus_width(s);

    return (access & W218X_CLI_ACCESS_CNTL_CLI1_ON_TFT_PORT) && !(access & W218X_CLI_ACCESS_CNTL_TFT_PORT_OFF) &&
        (bus_width == BUS_WIDTH_8 || bus_width == BUS_WIDTH_16);
}

static bool cli_is_phase_inverted(W218xState *s) {
    return (s->mm[W218X_CLI_PORT_CNTL / 4] & W218X_CLI_PORT_CNTL_COMMAND_IMAGE_PHASE_INVERT) != 0;
}

static void cli_send(W218xState *s) {
    bool is_phase_inverted = cli_is_phase_inverted(s);
    size_t commands;
    size_t count;

    if (!cli_is_on_panel_port(s))
        return;

    g_autofree uint32_t *cycles = cli_encode(s, &commands, &count);
    if (commands)
        w218x_lcd_pads_send(s, !is_phase_inverted, cycles, commands);
    if (count > commands)
        w218x_lcd_pads_send(s, is_phase_inverted, &cycles[commands], count - commands);
}

bool w218x_cli_sample_bus(W218xState *s, W218xBusSample *sample) {
    int64_t elapsed_ns = qemu_clock_get_ns(QEMU_CLOCK_VIRTUAL) - s->cli.start_ns;
    int64_t bytes_ns = cli_get_bytes_ns(s);

    if (!timer_pending(&s->cli.timer) || elapsed_ns >= bytes_ns || !cli_is_on_panel_port(s))
        return false;

    size_t commands;
    size_t count;
    g_autofree uint32_t *cycles = cli_encode(s, &commands, &count);
    if (!count)
        return false;

    uint32_t phase = muldiv64(elapsed_ns, count * PHASES_PER_CYCLE, bytes_ns);
    uint32_t cycle = phase / PHASES_PER_CYCLE;
    *sample = (W218xBusSample) {
        .data = cycles[cycle],
        .is_strobe_high = phase % PHASES_PER_CYCLE != 0,
        .is_image = (cycle >= commands) != cli_is_phase_inverted(s),
    };
    return true;
}

static void cli_handle_complete(void *opaque) {
    W218xState *s = opaque;

    cli_send(s);

    s->mm[W218X_GEN_INT_STATUS / 4] |= W218X_GEN_INT_STATUS_CLI_ACTIVE_STAT;
    w218x_irq_update(s);
}

void w218x_cli_init(W218xState *s) {
    timer_init_ns(&s->cli.timer, QEMU_CLOCK_VIRTUAL, cli_handle_complete, s);
}
