/* SPDX-License-Identifier: GPL-2.0-or-later */
#include "qemu/osdep.h"
#include "qemu/bitops.h"

#include "regs.h"
#include "w218x.h"

#define SINGLE_COMMAND_FLAGS \
    (W218X_CLI_COMMAND_LENGTH_UNK22 | W218X_CLI_COMMAND_LENGTH_UNK29 | W218X_CLI_COMMAND_LENGTH_UNK31)
#define RGB_FORMAT_SLOW BIT(2)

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

static int64_t cli_get_byte_ns(W218xState *s) {
    uint32_t port = s->mm[W218X_CLI_PORT_CNTL / 4];
    uint32_t bus_width = (port & W218X_CLI_PORT_CNTL_LCD_BUS_WIDTH) >> W218X_CLI_PORT_CNTL_LCD_BUS_WIDTH_SHIFT;
    uint32_t rgb_format = (port & W218X_CLI_PORT_CNTL_RGB_FORMAT) >> W218X_CLI_PORT_CNTL_RGB_FORMAT_SHIFT;

    return BYTE_TIMES_NS[bus_width][(rgb_format & RGB_FORMAT_SLOW) != 0];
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
    uint32_t commands = command_length & W218X_CLI_COMMAND_LENGTH_COMMAND_LENGTH;
    uint32_t data = s->mm[W218X_CLI_DATA_LENGTH / 4] & W218X_CLI_DATA_LENGTH_DATA_LENGTH;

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

static void cli_handle_complete(void *opaque) {
    W218xState *s = opaque;

    s->mm[W218X_GEN_INT_STATUS / 4] |= W218X_GEN_INT_STATUS_CLI_ACTIVE_STAT;
    w218x_irq_update(s);
}

void w218x_cli_init(W218xState *s) {
    timer_init_ns(&s->cli_timer, QEMU_CLOCK_VIRTUAL, cli_handle_complete, s);
}
