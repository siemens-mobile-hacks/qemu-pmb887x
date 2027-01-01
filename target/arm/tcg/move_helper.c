/* SPDX-License-Identifier: GPL-2.0-or-later */
#include "qemu/osdep.h"
#include "cpu.h"
#include "helper.h"

#define MOVE_ID                     0x41001020

#define MOVE_INDEX_INCREMENT        (1 << 0)
#define MOVE_BYTE_OFFSET_MASK       0x3
#define MOVE_LINE_MASK              0x7
#define MOVE_ACCUMULATOR_MASK       0x3FFF

#define MOVE_LINE_BYTES             8

typedef enum MoveRegister {
    MOVE_REGISTER_ID,
    MOVE_REGISTER_CONFIGURATION,
    MOVE_REGISTER_BYTE_OFFSET,
    MOVE_REGISTER_CONFIGURATION_AND_BYTE_OFFSET,
    MOVE_REGISTER_LINE,
    MOVE_REGISTER_LINE_WORD,
    MOVE_REGISTER_LINE_AND_ACCUMULATOR,
    MOVE_REGISTER_ACCUMULATOR,
} MoveRegister;

typedef uint8_t MoveBytes __attribute__((vector_size(MOVE_LINE_BYTES)));
typedef int16_t MoveDifferences __attribute__((vector_size(MOVE_LINE_BYTES * 2)));

static uint32_t *move_current_line(CPUARMState *env)
{
    return &env->move.buffer[env->move.line * 2];
}

static void move_line_advance(CPUARMState *env)
{
    if (env->move.configuration & MOVE_INDEX_INCREMENT) {
        env->move.line = (env->move.line + 1) & MOVE_LINE_MASK;
    }
}

/* Registers 3, 5 and 6 are not documented. */
uint32_t HELPER(move_register_read)(CPUARMState *env, uint32_t reg)
{
    switch ((MoveRegister) reg) {
    case MOVE_REGISTER_ID:
        return MOVE_ID;
    case MOVE_REGISTER_CONFIGURATION:
        return env->move.configuration;
    case MOVE_REGISTER_BYTE_OFFSET:
        return env->move.byte_offset;
    case MOVE_REGISTER_CONFIGURATION_AND_BYTE_OFFSET:
        return env->move.configuration | env->move.byte_offset;
    case MOVE_REGISTER_LINE:
        return env->move.line;
    case MOVE_REGISTER_LINE_WORD:
        return move_current_line(env)[1];
    case MOVE_REGISTER_LINE_AND_ACCUMULATOR:
        return env->move.line | env->move.accumulator;
    case MOVE_REGISTER_ACCUMULATOR:
        return env->move.accumulator;
    }
    g_assert_not_reached();
}

void HELPER(move_register_write)(CPUARMState *env, uint32_t reg, uint32_t value)
{
    switch (reg) {
    case MOVE_REGISTER_CONFIGURATION:
        env->move.configuration = value & MOVE_INDEX_INCREMENT;
        break;
    case MOVE_REGISTER_BYTE_OFFSET:
        env->move.byte_offset = value & MOVE_BYTE_OFFSET_MASK;
        break;
    case MOVE_REGISTER_LINE:
        env->move.line = value & MOVE_LINE_MASK;
        break;
    case MOVE_REGISTER_ACCUMULATOR:
        env->move.accumulator = value & MOVE_ACCUMULATOR_MASK;
        break;
    }
}

/* The first word reaches both halves of the line until the second one comes. */
void HELPER(move_line_load_first)(CPUARMState *env, uint32_t word)
{
    uint32_t *line = move_current_line(env);

    line[0] = word;
    line[1] = word;
}

void HELPER(move_line_load_second)(CPUARMState *env, uint32_t word)
{
    move_current_line(env)[1] = word;
    move_line_advance(env);
}

static uint32_t move_sum_absolute_differences(uint64_t block, uint64_t reference)
{
    MoveDifferences differences =
        __builtin_convertvector((MoveBytes) block, MoveDifferences) -
        __builtin_convertvector((MoveBytes) reference, MoveDifferences);
    MoveDifferences negative = differences < 0;
    uint64_t sums[2];

    differences = (differences ^ negative) - negative;
    memcpy(sums, &differences, sizeof(sums));
    return ((sums[0] + sums[1]) * dup_const(MO_16, 1)) >> 48;
}

/* @reference holds the bytes at the word address, @next the word after them. */
void HELPER(move_accumulate)(CPUARMState *env, uint64_t reference, uint32_t next)
{
    const uint32_t *line = move_current_line(env);
    uint64_t block = deposit64(line[0], 32, 32, line[1]);
    uint32_t shift = env->move.byte_offset * 8;
    uint32_t sum;

    if (shift) {
        reference = (reference >> shift) | ((uint64_t) next << (64 - shift));
    }
    sum = move_sum_absolute_differences(block, reference);
    env->move.accumulator = (env->move.accumulator + sum) &
                            MOVE_ACCUMULATOR_MASK;
    move_line_advance(env);
}
