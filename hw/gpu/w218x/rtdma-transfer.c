/* SPDX-License-Identifier: GPL-2.0-or-later */
#include "qemu/osdep.h"

#include "regs.h"
#include "w218x.h"

#define WORD_BYTES 4
#define PACKED_PIXEL_BYTES 2

typedef struct PlaneBlock PlaneBlock;

enum TransferLayout {
    LAYOUT_PACKED,
    LAYOUT_SEMI_PLANAR,
    LAYOUT_PLANAR,
};

/* A block and its plane in bytes and lines. */
struct PlaneBlock {
    uint32_t line_bytes;
    uint32_t first_line;
    uint32_t lines;
    uint32_t plane_line_bytes;
    uint32_t plane_lines;
    uint32_t pitch;
};

static const uint8_t PLANE_COUNTS[] = { [LAYOUT_PACKED] = 1, [LAYOUT_SEMI_PLANAR] = 2, [LAYOUT_PLANAR] = 3 };

static enum TransferLayout transfer_get_layout(const W218xRtdmaTransfer *transfer) {
    switch (transfer->config.control & W218X_RTDMA_VP_WR_BUF_NUM_OF_PLANES) {
        case W218X_RTDMA_VP_WR_BUF_NUM_OF_PLANES_PACKED:
            return LAYOUT_PACKED;
        case W218X_RTDMA_VP_WR_BUF_NUM_OF_PLANES_SEMI_PLANAR:
            return LAYOUT_SEMI_PLANAR;
    }
    return LAYOUT_PLANAR;
}

/* Measured on a W2182: only the output channel looks at the high bit of the format. */
static uint32_t transfer_get_format(const W218xRtdmaTransfer *transfer) {
    uint32_t format = transfer->config.control & W218X_RTDMA_VP_WR_BUF_BUF_FORMAT;

    return transfer->channel == W218X_RTDMA_VP_WR ? format : format & W218X_RTDMA_VP_WR_BUF_BUF_FORMAT_YUV420;
}

static PlaneBlock transfer_get_plane_block(W218xState *s, const W218xRtdmaTransfer *transfer) {
    enum TransferLayout layout = transfer_get_layout(transfer);
    const W218xRtdmaConfig *config = &transfer->config;
    PlaneBlock block = {
        .line_bytes = config->block_width,
        .first_line = transfer->block_y * config->block_lines,
        .lines = config->block_lines,
        .plane_line_bytes = config->width,
        .plane_lines = config->lines,
        .pitch = w218x_rtdma_get_register(s, transfer->channel, W218X_RTDMA_VIP_BUF_PITCH) &
            W218X_RTDMA_VIP_BUF_PITCH_PITCH,
    };

    if (layout == LAYOUT_PACKED) {
        block.line_bytes *= PACKED_PIXEL_BYTES;
        block.plane_line_bytes *= PACKED_PIXEL_BYTES;
    } else if (transfer->plane > 0) {
        if (transfer_get_format(transfer) == W218X_RTDMA_VP_WR_BUF_BUF_FORMAT_YUV420) {
            uint32_t end_line = DIV_ROUND_UP(block.first_line + block.lines, 2);
            block.first_line = DIV_ROUND_UP(block.first_line, 2);
            block.lines = end_line - block.first_line;
            block.plane_lines = DIV_ROUND_UP(block.plane_lines, 2);
        }
        if (layout == LAYOUT_PLANAR) {
            block.line_bytes /= 2;
            block.plane_line_bytes = DIV_ROUND_UP(block.plane_line_bytes, 2);
            block.pitch /= 2;
        }
    }
    block.plane_line_bytes = ROUND_UP(block.plane_line_bytes, WORD_BYTES);
    return block;
}

/* Measured on a W2182: channel 2 has only two direction bits, the output channel combines its four bits by XOR. */
static uint32_t transfer_get_directions(const W218xRtdmaTransfer *transfer) {
    uint32_t bits = W218X_RTDMA_VP_WR_BUF_MIRROR | W218X_RTDMA_VP_WR_BUF_FLIP_VERTICAL;

    if (transfer->channel == W218X_RTDMA_VP_WR)
        bits |= W218X_RTDMA_VP_WR_BUF_FLIP_MIRROR_COLUMNS | W218X_RTDMA_VP_WR_BUF_FLIP_ROTATE_180;
    return transfer->config.control & bits;
}

static bool transfer_is_column_order(const W218xRtdmaTransfer *transfer) {
    return (transfer_get_directions(transfer) & W218X_RTDMA_VP_WR_BUF_FLIP_MIRROR_COLUMNS) != 0;
}

static bool transfer_is_right_to_left(const W218xRtdmaTransfer *transfer) {
    uint32_t mirrors = W218X_RTDMA_VP_WR_BUF_MIRROR | W218X_RTDMA_VP_WR_BUF_FLIP_MIRROR_COLUMNS |
        W218X_RTDMA_VP_WR_BUF_FLIP_ROTATE_180;
    return (ctpop32(transfer_get_directions(transfer) & mirrors) & 1) != 0;
}

static bool transfer_is_bottom_up(const W218xRtdmaTransfer *transfer) {
    uint32_t flips = W218X_RTDMA_VP_WR_BUF_FLIP_VERTICAL | W218X_RTDMA_VP_WR_BUF_FLIP_ROTATE_180;
    return (ctpop32(transfer_get_directions(transfer) & flips) & 1) != 0;
}

/* Measured on a W2182: a mirrored word keeps RGB16 pixels, packed 4:2:2 chroma bytes and the UV pairs of an output. */
static uint32_t transfer_mirror_byte(const W218xRtdmaTransfer *transfer, uint32_t byte) {
    enum TransferLayout layout = transfer_get_layout(transfer);

    switch (transfer_get_format(transfer)) {
        case W218X_RTDMA_VP_WR_BUF_BUF_FORMAT_RGB16:
            return byte ^ 2;
        case W218X_RTDMA_VP_WR_BUF_BUF_FORMAT_RGB8:
            return byte ^ 3;
        case W218X_RTDMA_VP_WR_BUF_BUF_FORMAT_YUV422:
            if (layout == LAYOUT_PACKED)
                return (byte & 1) ? byte ^ 2 : byte;
            break;
    }
    if (layout == LAYOUT_SEMI_PLANAR && transfer->plane == 1 && transfer->channel != W218X_RTDMA_VP_RD)
        return byte ^ 2;
    return byte ^ 3;
}

static uint32_t transfer_get_blocks_per_line(const W218xRtdmaTransfer *transfer) {
    return DIV_ROUND_UP(transfer->config.width, transfer->config.block_width);
}

static uint32_t transfer_get_blocks_per_column(const W218xRtdmaTransfer *transfer) {
    return DIV_ROUND_UP(transfer->config.lines, transfer->config.block_lines);
}

void w218x_rtdma_transfer_advance_block(W218xRtdmaTransfer *transfer) {
    transfer->plane = 0;
    if (transfer_is_column_order(transfer)) {
        transfer->block_y++;
        if (transfer->block_y == transfer_get_blocks_per_column(transfer)) {
            transfer->block_y = 0;
            transfer->block_x++;
        }
        transfer->is_done = transfer->block_x == transfer_get_blocks_per_line(transfer);
    } else {
        transfer->block_x++;
        if (transfer->block_x == transfer_get_blocks_per_line(transfer)) {
            transfer->block_x = 0;
            transfer->block_y++;
        }
        transfer->is_done = transfer->block_y == transfer_get_blocks_per_column(transfer);
    }
}

static void transfer_advance_line(W218xRtdmaTransfer *transfer, const PlaneBlock *block) {
    transfer->column = 0;
    transfer->line++;
    if (transfer->line < block->lines)
        return;
    transfer->line = 0;
    transfer->plane++;
    if (transfer->plane == PLANE_COUNTS[transfer_get_layout(transfer)])
        w218x_rtdma_transfer_advance_block(transfer);
}

static uint32_t transfer_get_line_address(const W218xRtdmaTransfer *transfer, uint32_t line, uint32_t pitch) {
    bool is_chroma_halved = transfer->plane > 0 && transfer_get_layout(transfer) != LAYOUT_PACKED &&
        transfer_get_format(transfer) == W218X_RTDMA_VP_WR_BUF_BUF_FORMAT_YUV420;
    const W218xRtdmaSegment *segment = &transfer->segments[0];

    for (uint32_t i = 1; i < transfer->segment_count; i++) {
        const W218xRtdmaSegment *next = &transfer->segments[i];
        uint32_t first_line = is_chroma_halved ? next->first_line / 2 : next->first_line;
        if (next->first_line <= segment->first_line || line < first_line)
            break;
        segment = next;
    }

    uint32_t segment_line = line - (is_chroma_halved ? segment->first_line / 2 : segment->first_line);
    uint32_t pointer = transfer->config.pointers[segment->buffer][transfer->plane] & ~(WORD_BYTES - 1);
    return transfer_is_bottom_up(transfer) ? pointer - segment_line * pitch : pointer + segment_line * pitch;
}

/* Measured on a W2182: writes behind the end of a memory are lost and the output channel never becomes idle. */
static uint8_t *transfer_get_output(W218xState *s, W218xRtdmaTransfer *transfer, uint32_t address, uint32_t size) {
    uint8_t *memory = w218x_get_memory(s, address, size);

    if (!memory)
        transfer->has_lost_data = true;
    return memory;
}

static const uint8_t *transfer_get_input(W218xState *s, uint32_t address, uint32_t size) {
    const uint8_t *memory = w218x_get_memory(s, address, size);

    return memory ? memory : w218x_get_unmapped_memory(s, address);
}

/* The part of a run that lies in one word: a mirrored line and the repeated end of a source line go word by word. */
static uint32_t transfer_get_word_run(uint32_t column, uint32_t size) {
    return MIN(size, WORD_BYTES - column % WORD_BYTES);
}

/* The address of the word with the byte @x of a line that goes left from @line_address. */
static uint32_t transfer_get_mirrored_word(uint32_t line_address, uint32_t x) {
    return line_address - QEMU_ALIGN_DOWN(x, WORD_BYTES);
}

static bool transfer_is_inside(const W218xRtdmaTransfer *transfer, const PlaneBlock *block) {
    return block->lines && transfer->block_x * block->line_bytes + transfer->column < block->plane_line_bytes &&
        block->first_line + transfer->line < block->plane_lines;
}

/* The output skips the parts of the blocks that lie outside of the planes. */
static void transfer_skip_outside(W218xState *s, W218xRtdmaTransfer *transfer) {
    while (!transfer->is_done) {
        PlaneBlock block = transfer_get_plane_block(s, transfer);
        if (transfer_is_inside(transfer, &block))
            return;
        transfer_advance_line(transfer, &block);
    }
}

/* Measured on a W2182: a block of channel 0 takes whole words from the camera for every plane and drops the rest. */
static uint32_t transfer_get_padding(const W218xRtdmaTransfer *transfer, const PlaneBlock *block) {
    if (transfer->channel != W218X_RTDMA_VIP || transfer_get_layout(transfer) == LAYOUT_PACKED)
        return 0;
    return ROUND_UP(block->line_bytes, WORD_BYTES) - block->line_bytes;
}

static void transfer_finish_run(W218xRtdmaTransfer *transfer, const PlaneBlock *block, uint32_t size) {
    transfer->column += size;
    if (transfer->column < block->line_bytes)
        return;
    transfer->padding = transfer_get_padding(transfer, block);
    transfer_advance_line(transfer, block);
}

static void transfer_write_mirrored(
    W218xState *s,
    W218xRtdmaTransfer *transfer,
    uint32_t line_address,
    uint32_t x,
    const uint8_t *data,
    uint32_t size
) {
    uint8_t *word = transfer_get_output(s, transfer, transfer_get_mirrored_word(line_address, x), WORD_BYTES);

    if (!word)
        return;
    for (uint32_t i = 0; i < size; i++)
        word[transfer_mirror_byte(transfer, (x + i) % WORD_BYTES)] = data[i];
    w218x_memory_written(s, word, WORD_BYTES);
}

static void transfer_write_run(
    W218xState *s,
    W218xRtdmaTransfer *transfer,
    uint32_t address,
    const uint8_t *data,
    uint32_t size
) {
    uint8_t *memory = transfer_get_output(s, transfer, address, size);

    if (!memory)
        return;
    memcpy(memory, data, size);
    w218x_memory_written(s, memory, size);
}

uint32_t w218x_rtdma_transfer_write(W218xState *s, W218xRtdmaTransfer *transfer, const uint8_t *data, uint32_t size) {
    bool is_mirrored = transfer_is_right_to_left(transfer);
    uint32_t done = 0;

    while (done < size && !transfer->is_done) {
        if (transfer->padding) {
            uint32_t dropped = MIN(transfer->padding, size - done);
            transfer->padding -= dropped;
            done += dropped;
            continue;
        }

        PlaneBlock block = transfer_get_plane_block(s, transfer);
        uint32_t x = transfer->block_x * block.line_bytes + transfer->column;
        uint32_t line_address = transfer_get_line_address(transfer, block.first_line + transfer->line, block.pitch);
        uint32_t block_run = MIN(block.line_bytes - transfer->column, block.plane_line_bytes - x);
        uint32_t run = MIN(size - done, block_run);

        if (is_mirrored)
            run = transfer_get_word_run(x, run);
        if (!transfer->is_discarded) {
            if (is_mirrored) {
                transfer_write_mirrored(s, transfer, line_address, x, &data[done], run);
            } else {
                transfer_write_run(s, transfer, line_address + x, &data[done], run);
            }
        }
        done += run;
        transfer_finish_run(transfer, &block, run);
        transfer_skip_outside(s, transfer);
    }
    return done;
}

/*
 * Measured on a W2182 with blocks of 7 and 9 pixels: channel 0 with an odd BLOCK_HSIZE writes the chroma of one block
 * more at the end of a frame.
 */
void w218x_rtdma_transfer_finish(W218xState *s, W218xRtdmaTransfer *transfer) {
    static const uint8_t no_data[WORD_BYTES];
    uint32_t block_x = transfer->block_x;

    if (transfer->config.block_width % 2 == 0 || transfer_get_layout(transfer) == LAYOUT_PACKED || transfer->is_done)
        return;
    if (transfer->plane == 0) {
        transfer->plane = 1;
        transfer->column = 0;
    }
    transfer->padding = 0;
    while (!transfer->is_done && transfer->block_x == block_x && transfer->plane > 0)
        w218x_rtdma_transfer_write(s, transfer, no_data, 1);
}

/* Measured on a W2182: a source block that crosses the end of its plane repeats the last word and the last line. */
uint32_t w218x_rtdma_transfer_read(W218xState *s, W218xRtdmaTransfer *transfer, uint8_t *data, uint32_t size) {
    bool is_mirrored = transfer_is_right_to_left(transfer);
    uint32_t done = 0;

    while (done < size && !transfer->is_done) {
        PlaneBlock block = transfer_get_plane_block(s, transfer);
        if (!block.lines) {
            transfer_advance_line(transfer, &block);
            continue;
        }

        uint32_t x = transfer->block_x * block.line_bytes + transfer->column;
        uint32_t line = MIN(block.first_line + transfer->line, block.plane_lines - 1);
        uint32_t line_address = transfer_get_line_address(transfer, line, block.pitch);
        uint32_t run = MIN(size - done, block.line_bytes - transfer->column);
        if (is_mirrored || x >= block.plane_line_bytes)
            run = transfer_get_word_run(x, run);
        if (x >= block.plane_line_bytes)
            x = block.plane_line_bytes - WORD_BYTES + x % WORD_BYTES;
        run = MIN(run, block.plane_line_bytes - x);

        if (is_mirrored) {
            const uint8_t *word = transfer_get_input(s, transfer_get_mirrored_word(line_address, x), WORD_BYTES);
            for (uint32_t i = 0; i < run; i++)
                data[done + i] = word[transfer_mirror_byte(transfer, (x + i) % WORD_BYTES)];
        } else {
            memcpy(&data[done], transfer_get_input(s, line_address + x, run), run);
        }
        done += run;
        transfer_finish_run(transfer, &block, run);
    }
    return done;
}

void w218x_rtdma_transfer_read_line(
    W218xState *s,
    const W218xRtdmaTransfer *transfer,
    uint32_t plane,
    uint32_t line,
    uint32_t first_byte,
    uint8_t *data,
    uint32_t size
) {
    W218xRtdmaTransfer position = *transfer;
    position.plane = plane;
    PlaneBlock block = transfer_get_plane_block(s, &position);
    uint32_t address = transfer_get_line_address(&position, line, block.pitch) + first_byte;

    memcpy(data, transfer_get_input(s, address, size), size);
}

void w218x_rtdma_transfer_start(
    W218xRtdmaTransfer *transfer,
    enum W218xRtdmaChannel channel,
    const W218xRtdmaConfig *config
) {
    *transfer = (W218xRtdmaTransfer) { .channel = channel, .config = *config };
}
