/* SPDX-License-Identifier: GPL-2.0-or-later */
#include "qemu/osdep.h"
#include "qemu/timer.h"

#include "regs.h"
#include "w218x.h"

/*
 * The IDCT of the MPEG decoder. The host writes the zero runs and the levels of the coefficients, the motion
 * compensation of the 2D engine takes the blocks: four of luma and two of chroma for every macroblock.
 */
#define BLOCK_SIZE W218X_IDCT_BLOCK_SIZE
#define COEFFICIENTS W218X_IDCT_COEFFICIENTS
#define RUNS_PER_WRITE 4
#define LEVELS_PER_WRITE 2
#define RUN_END_OF_BLOCK 0xFF
#define LUMA_BLOCKS 4
#define MACROBLOCK_BLOCKS 6
#define INTRA_BIAS 128
#define COSINE_BITS 14
/* Measured on a W2182: this many blocks that no operation takes silence the chip. */
#define OVERFLOW_BLOCKS 12
/* Measured on a W2182: the clocks of a block, and with BLMIN those of a block that has only its DC level. */
#define BLOCK_CLOCKS 142
#define SHORT_BLOCK_CLOCKS 25

enum CountType {
    COUNT_CLOCKS = 0,
    COUNT_WORK = 1,
    COUNT_CLOCKS_2 = 2,
};

static const uint8_t ZIGZAG[COEFFICIENTS] = {
    0, 1, 8, 16, 9, 2, 3, 10, 17, 24, 32, 25, 18, 11, 4, 5,
    12, 19, 26, 33, 40, 48, 41, 34, 27, 20, 13, 6, 7, 14, 21, 28,
    35, 42, 49, 56, 57, 50, 43, 36, 29, 22, 15, 23, 30, 37, 44, 51,
    58, 59, 52, 45, 38, 31, 39, 46, 53, 60, 61, 54, 47, 55, 62, 63,
};

static const uint8_t ALTERNATE_VERTICAL[COEFFICIENTS] = {
    0, 8, 16, 24, 1, 9, 2, 10, 17, 25, 32, 40, 48, 56, 57, 49,
    41, 33, 26, 18, 3, 11, 4, 12, 19, 27, 34, 42, 50, 58, 35, 43,
    51, 59, 20, 28, 5, 13, 6, 14, 21, 29, 36, 44, 52, 60, 37, 45,
    53, 61, 22, 30, 7, 15, 23, 31, 38, 46, 54, 62, 39, 47, 55, 63,
};

static const uint8_t ALTERNATE_HORIZONTAL[COEFFICIENTS] = {
    0, 1, 2, 3, 8, 9, 16, 17, 10, 11, 4, 5, 6, 7, 15, 14,
    13, 12, 19, 18, 24, 25, 32, 33, 26, 27, 20, 21, 22, 23, 28, 29,
    30, 31, 34, 35, 40, 41, 48, 49, 42, 43, 36, 37, 38, 39, 44, 45,
    46, 47, 50, 51, 56, 57, 58, 59, 52, 53, 54, 55, 60, 61, 62, 63,
};

/* cos(n * pi / 16), the frequency 0 is scaled by 1 / sqrt(2) */
static const int16_t COSINES[BLOCK_SIZE][BLOCK_SIZE] = {
    { 11585, 16069, 15137, 13623, 11585, 9102, 6270, 3196 },
    { 11585, 13623, 6270, -3196, -11585, -16069, -15137, -9102 },
    { 11585, 9102, -6270, -16069, -11585, 3196, 15137, 13623 },
    { 11585, 3196, -15137, -9102, 11585, 13623, -6270, -16069 },
    { 11585, -3196, -15137, 9102, 11585, -13623, -6270, 16069 },
    { 11585, -9102, -6270, 16069, -11585, -3196, 15137, -13623 },
    { 11585, -13623, 6270, 3196, -11585, 16069, -15137, 9102 },
    { 11585, -16069, 15137, -13623, 11585, -9102, 6270, -3196 },
};

static uint32_t transpose_position(uint32_t position) {
    return (position % BLOCK_SIZE) * BLOCK_SIZE + position / BLOCK_SIZE;
}

static uint32_t idct_get_position(uint32_t control, uint32_t index) {
    bool is_alternate = (control & W218X_IDCT_CONTROL_SCAN_PATTERN) != 0;

    switch (control & W218X_IDCT_CONTROL_ALT_SCAN) {
        case W218X_IDCT_CONTROL_ALT_SCAN_NONE:
            return is_alternate ? ALTERNATE_VERTICAL[index] : ZIGZAG[index];
        case W218X_IDCT_CONTROL_ALT_SCAN_COLUMNS:
            return transpose_position(index);
        default:
            return is_alternate ? transpose_position(ZIGZAG[index]) : ALTERNATE_HORIZONTAL[index];
    }
}

static void idct_transform(const int16_t *levels, uint32_t control, int32_t *pixels) {
    int16_t coefficients[COEFFICIENTS];
    int64_t rows[COEFFICIENTS];

    for (uint32_t i = 0; i < COEFFICIENTS; i++)
        coefficients[idct_get_position(control, i)] = levels[i];
    for (uint32_t i = 0; i < COEFFICIENTS; i++) {
        const int16_t *row = &coefficients[QEMU_ALIGN_DOWN(i, BLOCK_SIZE)];
        rows[i] = 0;
        for (uint32_t u = 0; u < BLOCK_SIZE; u++)
            rows[i] += (int64_t) row[u] * COSINES[i % BLOCK_SIZE][u];
    }
    for (uint32_t i = 0; i < COEFFICIENTS; i++) {
        int64_t sum = BIT_ULL(2 * COSINE_BITS + 1);
        for (uint32_t v = 0; v < BLOCK_SIZE; v++)
            sum += rows[v * BLOCK_SIZE + i % BLOCK_SIZE] * COSINES[i / BLOCK_SIZE][v];
        pixels[i] = sum >> (2 * COSINE_BITS + 2);
    }
}

static int32_t *idct_get_block(W218xIdct *idct, uint32_t number) {
    return idct->blocks[number % W218X_IDCT_BLOCKS];
}

static enum CountType idct_get_count_type(W218xState *s) {
    return (s->mm[W218X_IDCT_PERF / 4] & W218X_IDCT_PERF_COUNT_TYPE) >> W218X_IDCT_PERF_COUNT_TYPE_SHIFT;
}

static bool idct_is_counting_clocks(W218xState *s) {
    enum CountType type = idct_get_count_type(s);

    return (s->mm[W218X_IDCT_PERF / 4] & W218X_IDCT_PERF_COUNT_EN) && (type == COUNT_CLOCKS || type == COUNT_CLOCKS_2);
}

static uint32_t idct_get_count(W218xState *s) {
    if (!idct_is_counting_clocks(s))
        return s->idct.count;

    int64_t elapsed_ns = w218x_clock_get_ns(s) - s->idct.count_start_ns;
    return s->idct.count + muldiv64(elapsed_ns, s->idct.count_clock_hz, NANOSECONDS_PER_SECOND);
}

static void idct_finish_block(W218xState *s) {
    W218xIdct *idct = &s->idct;
    uint32_t perf = s->mm[W218X_IDCT_PERF / 4];
    int32_t *pixels = idct_get_block(idct, idct->received_blocks);
    bool is_short = (perf & W218X_IDCT_PERF_BLMIN) && idct->position <= 1;
    uint32_t clocks = is_short ? SHORT_BLOCK_CLOCKS : BLOCK_CLOCKS;

    if (idct->control & W218X_IDCT_CONTROL_CONSTREQ) {
        memset(pixels, 0, sizeof(idct->blocks[0]));
    } else if (idct->control & W218X_IDCT_CONTROL_DCT_BYPASS) {
        for (uint32_t i = 0; i < COEFFICIENTS; i++)
            pixels[transpose_position(i)] = (uint8_t) idct->levels[i];
    } else {
        idct_transform(idct->levels, idct->control, pixels);
    }
    memset(idct->levels, 0, sizeof(idct->levels));
    idct->position = 0;

    idct->block_clocks[idct->received_blocks % W218X_IDCT_BLOCKS] = clocks;
    idct->received_blocks++;
    if ((perf & W218X_IDCT_PERF_COUNT_EN) && idct_get_count_type(s) == COUNT_WORK)
        idct->count += clocks;
    if (idct->received_blocks - idct->taken_blocks == OVERFLOW_BLOCKS) {
        DEBUG_GUEST_ERROR(&s->dbg, "IDCT overflow: no operation takes the blocks\n");
        s->is_silent = true;
    }
    w218x_engine_kick(s);
}

void w218x_idct_write_runs(W218xState *s, uint32_t value) {
    W218xIdct *idct = &s->idct;

    if ((s->mm[W218X_JM_CONTROL / 4] & W218X_JM_CONTROL_JM_CTL_MODE) != W218X_JM_CONTROL_JM_CTL_MODE_IDCT)
        return;
    idct->runs = value;
    idct->runs_left = RUNS_PER_WRITE;
    if (value >> 24 == RUN_END_OF_BLOCK) {
        idct->runs_left = 0;
        idct_finish_block(s);
    }
}

void w218x_idct_write_levels(W218xState *s, uint32_t value) {
    W218xIdct *idct = &s->idct;

    if (!idct->runs_left)
        return;
    for (uint32_t i = 0; i < LEVELS_PER_WRITE; i++) {
        uint8_t run = idct->runs >> 24;
        if (run != RUN_END_OF_BLOCK) {
            idct->position += run;
            if (idct->position < COEFFICIENTS)
                idct->levels[idct->position] = value >> 16;
            idct->position++;
            idct->runs <<= 8;
        }
        idct->runs_left--;
        value <<= 16;
    }
    if (!idct->runs_left && idct->runs >> 24 == RUN_END_OF_BLOCK)
        idct_finish_block(s);
}

void w218x_idct_write_control(W218xState *s, uint32_t value) {
    s->idct.control = value;
    s->mm[W218X_IDCT_CONTROL / 4] = value & (W218X_IDCT_CONTROL_DCT_BYPASS | W218X_IDCT_CONTROL_CONSTREQ);
}

void w218x_idct_write_counter(W218xState *s, uint32_t value) {
    s->idct.count = (value & W218X_IDCT_PERF_COUNT_RESET) ? 0 : idct_get_count(s);
    s->idct.count_start_ns = w218x_clock_get_ns(s);
    s->mm[W218X_IDCT_PERF / 4] = value;
}

uint32_t w218x_idct_read_counter(W218xState *s) {
    return (s->mm[W218X_IDCT_PERF / 4] & ~W218X_IDCT_PERF_COUNT) | (idct_get_count(s) & W218X_IDCT_PERF_COUNT);
}

/* The clocks until now were counted at the old frequency. */
void w218x_idct_update_clock(W218xState *s) {
    uint32_t clock_hz = w218x_clock_get_system_hz(s);

    if (clock_hz == s->idct.count_clock_hz)
        return;
    s->idct.count = idct_get_count(s);
    s->idct.count_start_ns = w218x_clock_get_ns(s);
    s->idct.count_clock_hz = clock_hz;
}

/* Measured on a W2182: the first operation of a macroblock waits for its four luma blocks. */
bool w218x_idct_has_block(W218xState *s) {
    const W218xIdct *idct = &s->idct;
    uint32_t block = idct->taken_blocks % MACROBLOCK_BLOCKS;
    uint32_t needed_blocks = block < LUMA_BLOCKS ? LUMA_BLOCKS - block : 1;

    return idct->finished_blocks - idct->taken_blocks >= needed_blocks;
}

bool w218x_idct_is_busy(W218xState *s) {
    return s->idct.received_blocks != s->idct.taken_blocks;
}

/* The field formats put together the lines of the two luma blocks above each other. */
int w218x_idct_get_pixel(W218xState *s, int x, int y) {
    W218xIdct *idct = &s->idct;
    uint32_t block = idct->taken_blocks % MACROBLOCK_BLOCKS;
    uint32_t lower_block = block & 2;
    uint32_t line = y;

    if (block >= LUMA_BLOCKS) {
        if (idct->control & BIT(W218X_IDCT_CONTROL_CHROMA_RD_FORMAT_SHIFT))
            line = (2 * y) % BLOCK_SIZE + 2 * y / BLOCK_SIZE;
        return idct_get_block(idct, idct->taken_blocks)[line * BLOCK_SIZE + x];
    }

    line += lower_block ? BLOCK_SIZE : 0;
    switch (idct->control & W218X_IDCT_CONTROL_LUMA_RD_FORMAT) {
        case W218X_IDCT_CONTROL_LUMA_RD_FORMAT_SPLIT_FIELDS:
            line = (2 * line) % (2 * BLOCK_SIZE) + line / BLOCK_SIZE;
            break;
        case W218X_IDCT_CONTROL_LUMA_RD_FORMAT_JOIN_FIELDS:
            line = line / 2 + (line % 2) * BLOCK_SIZE;
            break;
    }

    uint32_t macroblock = idct->taken_blocks - block;
    uint32_t source_block = (block & 1) + 2 * (line / BLOCK_SIZE);
    return idct_get_block(idct, macroblock + source_block)[(line % BLOCK_SIZE) * BLOCK_SIZE + x];
}

int w218x_idct_get_intra_bias(W218xState *s) {
    return s->idct.control & W218X_IDCT_CONTROL_INTRA ? INTRA_BIAS : 0;
}

void w218x_idct_take_block(W218xState *s) {
    s->idct.taken_blocks++;
}

void w218x_idct_run(W218xState *s, uint32_t clocks) {
    W218xIdct *idct = &s->idct;

    while (clocks && idct->finished_blocks != idct->received_blocks) {
        uint8_t *clocks_left = &idct->block_clocks[idct->finished_blocks % W218X_IDCT_BLOCKS];
        uint32_t used_clocks = MIN(clocks, *clocks_left);

        *clocks_left -= used_clocks;
        clocks -= used_clocks;
        if (!*clocks_left)
            idct->finished_blocks++;
    }
    if (idct->finished_blocks != idct->received_blocks)
        w218x_engine_kick(s);
}

void w218x_idct_reset(W218xState *s) {
    s->idct = (W218xIdct) {
        .control = s->idct.control,
        .count = s->idct.count,
        .count_start_ns = s->idct.count_start_ns,
        .count_clock_hz = s->idct.count_clock_hz,
    };
}
