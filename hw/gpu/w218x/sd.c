/* SPDX-License-Identifier: GPL-2.0-or-later */
#include "qemu/osdep.h"
#include "qemu/timer.h"

#include "regs.h"
#include "sd_regs.h"
#include "w218x.h"

#define LOCATION_UNIT_BITS 8
#define CORE_WINDOW_OFFSET 0x2000
/* Read on a W2182 while the core is off and past its end. */
#define INVALID_VALUE 0xE1E1C3C3

/* Measured on a W2182, in SD clocks after the write of the command. */
#define COMMAND_CLOCKS 56
#define RESPONSE_TIMEOUT_CLOCKS 704
#define SHORT_RESPONSE_CLOCKS 104
#define LONG_RESPONSE_CLOCKS 204
#define BUSY_TIMEOUT_CLOCKS 8192

#define RESPONSE_MASK 7

#define DETECT_CLOCKS_SHIFT_MIN 10
#define DETECT_AT_ONCE 0xF
/* Measured on a W2182: 129 to 295 ms, with an unknown source of the drift. */
#define DAT3_DETECT_NS (177 * SCALE_MS)

#define STATUS_FLAGS \
    (W218X_SD_STATUS_WRITE_PROT_CARD_0 | W218X_SD_STATUS_CARD_DETECTED_TO_SDC0CD_PIN | \
        W218X_SD_STATUS_CARD_DETECTED_TO_SDC0DAT3_PIN | W218X_SD_STATUS_SD_STATUS_SPARE | \
        W218X_SD_STATUS_ERR_ADDR_OUT_OF_RANGE)
#define DAT0_PULL_DOWN (W218X_MMREG_914_DAT0_PULL_DOWN0 | W218X_MMREG_914_DAT0_PULL_DOWN4)

typedef struct SdResetValue SdResetValue;

enum SdCommand {
    SD_GO_IDLE_STATE = 0,
    SD_ALL_SEND_CID = 2,
    SD_SET_DSR = 4,
    SD_SEND_CSD = 9,
    SD_SEND_CID = 10,
    SD_GO_INACTIVE_STATE = 15,
    SD_READ_SINGLE_BLOCK = 17,
    SD_READ_MULTIPLE_BLOCK = 18,
    SD_WRITE_BLOCK = 24,
    SD_WRITE_MULTIPLE_BLOCK = 25,
    SD_APP_OP_COND = 41,
};

/* The SD_CMD.TYPE codes. */
enum SdCommandType {
    SD_TYPE_COMMAND = 0,
    SD_TYPE_APPLICATION = 1,
};

/* The low bits of SD_CMD.MODE: the response that the core expects. */
enum SdResponse {
    SD_RESPONSE_BY_INDEX = 0,
    SD_RESPONSE_SHORT_1 = 1,
    SD_RESPONSE_SHORT_2 = 2,
    SD_RESPONSE_NONE = 3,
    SD_RESPONSE_SHORT = 4,
    SD_RESPONSE_SHORT_BUSY = 5,
    SD_RESPONSE_LONG = 6,
    SD_RESPONSE_SHORT_UNCHECKED = 7,
};

struct SdResetValue {
    uint16_t offset;
    uint16_t value;
};

/* Read on a W2182; the registers that are not listed read 0. */
static const SdResetValue RESET_VALUES[] = {
    { W218X_SD_PORTSEL, 0x0100 },
    { W218X_SD_INFO1_MASK, 0x031D },
    { W218X_SD_INFO2_MASK, 0x837F },
    { W218X_SD_CLK_CTRL, 0x0020 },
    { W218X_SD_SIZE, 0x0200 },
    { W218X_SD_OPTION, 0x40EE },
    { W218X_SD_ERR_STS1, 0x2000 },
    { W218X_SD_SDIO_INFO1_MASK, 0xC007 },
    { W218X_SD_VERSION, 0x0004 },
};

static uint32_t sd_get_base(W218xState *s) {
    uint32_t start = s->mm[W218X_MC_ENHIO_MEM_LOCATION / 4] & W218X_MC_ENHIO_MEM_LOCATION_MC_ENHIO_MEM_START;
    return (start << LOCATION_UNIT_BITS) + CORE_WINDOW_OFFSET;
}

bool w218x_sd_has_address(W218xState *s, uint32_t address) {
    uint32_t top = s->mm[W218X_MC_ENHIO_MEM_LOCATION / 4] >> W218X_MC_ENHIO_MEM_LOCATION_MC_ENHIO_MEM_TOP_SHIFT;
    bool is_open = (s->mm[W218X_MC_EXT_BLK_CNTL / 4] & W218X_MC_EXT_BLK_CNTL_MEM_ENHIO_ENABLE) != 0;

    return is_open && address >= sd_get_base(s) && address >> LOCATION_UNIT_BITS <= top;
}

/* Measured on a W2182: SD_INT rises again as long as an unmasked event is left. */
void w218x_sd_update_interrupt(W218xState *s) {
    const W218xSd *sd = &s->sd;
    uint32_t events1 = sd->info1_events & ~sd->regs[W218X_SD_INFO1_MASK / 4];
    uint32_t events2 = sd->info2_events & ~sd->regs[W218X_SD_INFO2_MASK / 4];

    if (!events1 && !events2)
        return;
    s->mm[W218X_GEN_INT_STATUS / 4] |= W218X_GEN_INT_STATUS_SD_INT;
    w218x_irq_update(s);
}

/* The system clocks in an SD clock, 0 while the core has no clock. */
static uint32_t sd_get_clock_divider(W218xState *s) {
    uint32_t status = s->mm[W218X_SD_STATUS / 4];
    uint32_t div = s->sd.regs[W218X_SD_CLK_CTRL / 4] & W218X_SD_CLK_CTRL_DIV;

    if (status & W218X_SD_STATUS_EN_DIV1_SDCLK)
        return 1;
    if (status & W218X_SD_STATUS_EN_DIV3_SDCLK)
        return 3;
    if (!div)
        return 2;
    return is_power_of_2(div) ? div * 4 : 0;
}

static enum SdResponse sd_get_response(uint32_t command) {
    uint32_t type = (command & W218X_SD_CMD_TYPE) >> W218X_SD_CMD_TYPE_SHIFT;
    enum SdResponse response = (command >> W218X_SD_CMD_MODE_SHIFT) & RESPONSE_MASK;

    if (response != SD_RESPONSE_BY_INDEX)
        return response;
    switch (command & W218X_SD_CMD_INDEX) {
        case SD_GO_IDLE_STATE:
        case SD_SET_DSR:
        case SD_GO_INACTIVE_STATE:
            return SD_RESPONSE_NONE;
        case SD_ALL_SEND_CID:
        case SD_SEND_CSD:
        case SD_SEND_CID:
            return SD_RESPONSE_LONG;
        case SD_APP_OP_COND:
            return type == SD_TYPE_APPLICATION ? SD_RESPONSE_SHORT_UNCHECKED : SD_RESPONSE_SHORT;
    }
    return SD_RESPONSE_SHORT;
}

static bool sd_command_has_data(uint32_t command) {
    switch (command & (W218X_SD_CMD_INDEX | W218X_SD_CMD_TYPE)) {
        case SD_READ_SINGLE_BLOCK:
        case SD_READ_MULTIPLE_BLOCK:
        case SD_WRITE_BLOCK:
        case SD_WRITE_MULTIPLE_BLOCK:
            return true;
    }
    return false;
}

/* Measured on a W2182: without a clock and with BYPASS_CORE a command never ends. */
static uint32_t sd_get_clock_hz(W218xState *s) {
    uint32_t divider = sd_get_clock_divider(s);

    if (!divider || (s->mm[W218X_SD_DEBUG / 4] & W218X_SD_DEBUG_BYPASS_CORE))
        return 0;
    return w218x_clock_get_system_hz(s) / divider;
}

static void sd_run_command(W218xState *s, uint32_t clocks) {
    W218xSd *sd = &s->sd;

    sd->clocks_left = clocks;
    sd->clock_hz = sd_get_clock_hz(s);
    if (!sd->clock_hz) {
        timer_del(&sd->command_timer);
        return;
    }
    int64_t duration_ns = muldiv64(clocks, NANOSECONDS_PER_SECOND, sd->clock_hz);
    timer_mod(&sd->command_timer, qemu_clock_get_ns(QEMU_CLOCK_VIRTUAL) + duration_ns);
}

/* Measured on a W2182: a new clock counts for the rest of a running command. */
void w218x_sd_update_clock(W218xState *s) {
    W218xSd *sd = &s->sd;

    if (!sd->is_busy || s->power.mode == W218X_POWER_SUSPEND || sd_get_clock_hz(s) == sd->clock_hz)
        return;
    if (sd->clock_hz) {
        int64_t left_ns = timer_expire_time_ns(&sd->command_timer) - qemu_clock_get_ns(QEMU_CLOCK_VIRTUAL);
        sd->clocks_left = muldiv64(MAX(left_ns, 0), sd->clock_hz, NANOSECONDS_PER_SECOND);
    }
    sd_run_command(s, sd->clocks_left);
}

/* No card is ever there: a high CMD line is no response, a low one is a response of zeros. */
static void sd_start_command(W218xState *s, uint32_t command) {
    W218xSd *sd = &s->sd;
    enum SdResponse response = sd_get_response(command);
    uint32_t clocks = COMMAND_CLOCKS;

    if (!(sd->regs[W218X_SD_SOFT_RST / 4] & W218X_SD_SOFT_RST_SDRST))
        return;
    if (sd->is_busy) {
        sd->info2_events |= W218X_SD_INFO2_ILLEGAL;
        w218x_sd_update_interrupt(s);
        return;
    }

    sd->is_busy = true;
    sd->command_errors = 0;
    sd->regs[W218X_SD_CMD / 4] = command;
    sd->regs[W218X_SD_ERR_STS2 / 4] = 0;
    if (response != SD_RESPONSE_NONE && sd->cmd_sample) {
        clocks = RESPONSE_TIMEOUT_CLOCKS;
        sd->command_errors = W218X_SD_INFO2_ERR_RESPONSE_TIMEOUT;
    } else if (response == SD_RESPONSE_LONG) {
        clocks = LONG_RESPONSE_CLOCKS;
        sd->command_errors = W218X_SD_INFO2_ERR_END;
    } else if (response != SD_RESPONSE_NONE) {
        clocks = SHORT_RESPONSE_CLOCKS;
        sd->command_errors = W218X_SD_INFO2_ERR_END;
        if (response != SD_RESPONSE_SHORT_UNCHECKED)
            sd->command_errors |= W218X_SD_INFO2_ERR_INDEX;
        if (response == SD_RESPONSE_SHORT_BUSY && !sd->dat0_sample) {
            clocks += BUSY_TIMEOUT_CLOCKS;
            sd->command_errors |= W218X_SD_INFO2_ERR_DATA_TIMEOUT;
        }
    }
    sd_run_command(s, clocks);
}

static void sd_abort_command(W218xSd *sd) {
    timer_del(&sd->command_timer);
    sd->is_busy = false;
}

static void sd_handle_command_end(void *opaque) {
    W218xState *s = opaque;
    W218xSd *sd = &s->sd;

    sd->is_busy = false;
    sd->info1_events |= W218X_SD_INFO1_RESPONSE_END;
    if (sd_command_has_data(sd->regs[W218X_SD_CMD / 4]))
        sd->info1_events |= W218X_SD_INFO1_ACCESS_END;
    sd->info2_events |= sd->command_errors;
    if (sd->command_errors & W218X_SD_INFO2_ERR_RESPONSE_TIMEOUT)
        sd->regs[W218X_SD_ERR_STS2 / 4] |= W218X_SD_ERR_STS2_RESPONSE;
    w218x_sd_update_interrupt(s);
}

static void sd_accept_cd_level(void *opaque) {
    W218xState *s = opaque;
    W218xSd *sd = &s->sd;

    sd->has_card = !sd->cd_wp_level;
    sd->info1_events |= sd->has_card ? W218X_SD_INFO1_CD_INSERTED : W218X_SD_INFO1_CD_REMOVED;
    w218x_sd_update_interrupt(s);
}

/* Restarts the time that the CD pin must keep a new level. */
static void sd_start_card_detection(W218xState *s) {
    W218xSd *sd = &s->sd;
    uint32_t detect_time = sd->regs[W218X_SD_OPTION / 4] & W218X_SD_OPTION_DETECT_TIME;

    timer_del(&sd->card_timer);
    if (sd->has_card == !sd->cd_wp_level)
        return;
    if (detect_time == DETECT_AT_ONCE) {
        sd_accept_cd_level(s);
        return;
    }

    uint64_t clocks = 1ull << (DETECT_CLOCKS_SHIFT_MIN + detect_time);
    int64_t duration_ns = muldiv64(clocks, NANOSECONDS_PER_SECOND, w218x_clock_get_system_hz(s));
    timer_mod(&sd->card_timer, qemu_clock_get_ns(QEMU_CLOCK_VIRTUAL) + duration_ns);
}

static void sd_handle_dat3_card(void *opaque) {
    W218xState *s = opaque;
    s->sd.has_dat3_card = true;
}

static void sd_update_dat3_detection(W218xSd *sd) {
    if (!sd->dat3_level || !sd->cd_wp_level) {
        timer_del(&sd->dat3_timer);
        sd->has_dat3_card = false;
    } else if (!sd->has_dat3_card && !timer_pending(&sd->dat3_timer)) {
        timer_mod(&sd->dat3_timer, qemu_clock_get_ns(QEMU_CLOCK_VIRTUAL) + DAT3_DETECT_NS);
    }
}

/* Measured on a W2182: the clock pin samples CMD and DAT0. */
static void sd_sample_lines(W218xSd *sd) {
    if (!(sd->regs[W218X_SD_CLK_CTRL / 4] & W218X_SD_CLK_CTRL_SCLKEN))
        return;
    sd->cmd_sample = sd->cmd_level;
    sd->dat0_sample = sd->dat0_level;
}

/* Nothing drives the pins, so the pulls set their levels. A pin without a pull keeps its level. */
static void sd_apply_pulls(W218xSd *sd, uint32_t pulls) {
    switch (pulls & W218X_MMREG_914_CD_WP_PULL) {
        case W218X_MMREG_914_CD_WP_PULL_UP:
            sd->cd_wp_level = true;
            break;
        case W218X_MMREG_914_CD_WP_PULL_DOWN:
            sd->cd_wp_level = false;
            break;
    }

    if (pulls & W218X_MMREG_914_DAT3_PULL_DOWN) {
        sd->dat3_level = false;
    } else if (!(pulls & W218X_MMREG_914_DAT3_KEEP)) {
        sd->dat3_level = true;
    }

    bool is_dat0_up = (pulls & W218X_MMREG_914_DAT0_PULL_UP) != 0;
    if (!is_dat0_up && (pulls & DAT0_PULL_DOWN) == DAT0_PULL_DOWN) {
        sd->dat0_level = false;
    } else if (is_dat0_up && !(pulls & DAT0_PULL_DOWN)) {
        sd->dat0_level = true;
    }

    bool is_cmd_up = (pulls & W218X_MMREG_914_CMD_PULL_UP) != 0;
    bool is_cmd_down = (pulls & W218X_MMREG_914_CMD_PULL_DOWN) == W218X_MMREG_914_CMD_PULL_DOWN;
    if (is_cmd_up != is_cmd_down)
        sd->cmd_level = is_cmd_up;
}

void w218x_sd_update_pins(W218xState *s) {
    W218xSd *sd = &s->sd;
    bool was_dat3_high = sd->dat3_level;

    sd_apply_pulls(sd, s->mm[W218X_MMREG_914 / 4]);
    sd_sample_lines(sd);
    if (sd->dat3_level != was_dat3_high)
        sd->info1_events |= sd->dat3_level ? W218X_SD_INFO1_DAT3_INSERTED : W218X_SD_INFO1_DAT3_REMOVED;
    sd_update_dat3_detection(sd);
    sd_start_card_detection(s);
    w218x_sd_update_interrupt(s);
}

/* Measured on a W2182: a card at DAT3 holds WP low. */
static bool sd_is_wp_low(const W218xSd *sd) {
    return !sd->cd_wp_level || sd->has_dat3_card;
}

uint32_t w218x_sd_read_status(W218xState *s) {
    const W218xSd *sd = &s->sd;
    uint32_t debug = s->mm[W218X_SD_DEBUG / 4];
    bool is_inverted = (debug & W218X_SD_DEBUG_DIS_CD_TO_CNTL_IO) != 0;
    bool has_cd_card = !sd->cd_wp_level && !(debug & W218X_SD_DEBUG_DIS_CDpin_DETECTION);
    uint32_t value = s->mm[W218X_SD_STATUS / 4] & ~STATUS_FLAGS;

    if (!sd_is_wp_low(sd) && !is_inverted)
        value |= W218X_SD_STATUS_WRITE_PROT_CARD_0;
    if (has_cd_card != is_inverted)
        value |= W218X_SD_STATUS_CARD_DETECTED_TO_SDC0CD_PIN;
    if (sd->has_dat3_card)
        value |= W218X_SD_STATUS_CARD_DETECTED_TO_SDC0DAT3_PIN;
    if (sd->has_spare_status)
        value |= 1u << W218X_SD_STATUS_SD_STATUS_SPARE_SHIFT;
    if (sd->has_range_error)
        value |= W218X_SD_STATUS_ERR_ADDR_OUT_OF_RANGE;
    return value;
}

void w218x_sd_write_status(W218xState *s, uint32_t value) {
    if (value & W218X_SD_STATUS_CLR_W)
        s->sd.has_spare_status = false;
    w218x_sd_update_clock(s);
}

static uint32_t sd_read_info1(const W218xSd *sd) {
    uint32_t value = sd->info1_events;

    if (sd->has_card)
        value |= W218X_SD_INFO1_CD;
    if (sd_is_wp_low(sd))
        value |= W218X_SD_INFO1_WP;
    if (sd->dat3_level)
        value |= W218X_SD_INFO1_DAT3;
    return value;
}

static uint32_t sd_read_info2(const W218xSd *sd) {
    uint32_t value = sd->info2_events;

    if (sd->dat0_sample)
        value |= W218X_SD_INFO2_DAT0;
    if (sd->is_busy)
        value |= W218X_SD_INFO2_BUSY;
    return value;
}

static uint32_t sd_read_register(const W218xSd *sd, uint32_t offset) {
    switch (offset) {
        case W218X_SD_INFO1:
            return sd_read_info1(sd);
        case W218X_SD_INFO2:
            return sd_read_info2(sd);
    }
    return sd->regs[offset / 4];
}

static bool sd_is_known_register(uint32_t offset) {
    for (size_t i = 0; i < w218x_sd_debug_regs.count; i++) {
        if (w218x_sd_debug_regs.regs[i].offset == offset)
            return true;
    }
    return false;
}

/* What the bytes that a narrow access leaves out stand for: a 0 clears an event. */
static uint32_t sd_get_unwritten_bits(const W218xSd *sd, uint32_t offset) {
    return offset == W218X_SD_INFO1 || offset == W218X_SD_INFO2 ? UINT32_MAX : sd->regs[offset / 4];
}

static void sd_write_register(W218xState *s, uint32_t offset, uint32_t value) {
    W218xSd *sd = &s->sd;

    switch (offset) {
        case W218X_SD_CMD:
            sd_start_command(s, value);
            return;

        case W218X_SD_INFO1:
            sd->info1_events &= value;
            return;

        case W218X_SD_INFO2:
            sd->info2_events &= value;
            return;

        case W218X_SD_VERSION:
            return;
    }

    sd->regs[offset / 4] = value;
    switch (offset) {
        case W218X_SD_INFO1_MASK:
        case W218X_SD_INFO2_MASK:
            w218x_sd_update_interrupt(s);
            break;

        case W218X_SD_CLK_CTRL:
            sd_sample_lines(sd);
            w218x_sd_update_clock(s);
            break;

        case W218X_SD_OPTION:
            sd->regs[offset / 4] |= W218X_SD_OPTION_UNK14;
            sd_start_card_detection(s);
            break;

        case W218X_SD_SOFT_RST:
            if (!(value & W218X_SD_SOFT_RST_SDRST))
                sd_abort_command(sd);
            break;
    }
}

/* False for an access that reaches no register of the core. */
static bool sd_select_register(W218xState *s, uint32_t offset) {
    if (s->mm[W218X_SD_STATUS / 4] & W218X_SD_STATUS_SD_DISABLE)
        return false;
    if (offset >= W218X_SD_CORE_SIZE)
        s->sd.has_range_error = true;
    return offset < W218X_SD_CORE_SIZE;
}

uint32_t w218x_sd_read(W218xState *s, uint32_t address) {
    uint32_t offset = address - sd_get_base(s);
    uint32_t value = sd_select_register(s, offset) ? sd_read_register(&s->sd, offset) : INVALID_VALUE;

    DEBUG_IO_READ(&s->sd.dbg, offset, 4, value);
    return value;
}

void w218x_sd_write(W218xState *s, uint32_t address, uint32_t value, uint32_t size) {
    uint32_t access_offset = address - sd_get_base(s);
    uint32_t offset = access_offset & ~3;
    uint32_t shift = (access_offset & 3) * 8;

    DEBUG_IO_WRITE(&s->sd.dbg, access_offset, size, value);
    if (!sd_select_register(s, offset) || !sd_is_known_register(offset))
        return;

    /* All bits with an effect are in the lower half. */
    if (offset == W218X_SD_CMD && shift)
        return;
    sd_write_register(s, offset, deposit32(sd_get_unwritten_bits(&s->sd, offset), shift, size * 8, value));
}

void w218x_sd_reset_core(W218xState *s) {
    W218xSd *sd = &s->sd;

    sd_abort_command(sd);
    memset(sd->regs, 0, sizeof(sd->regs));
    for (size_t i = 0; i < ARRAY_SIZE(RESET_VALUES); i++)
        sd->regs[RESET_VALUES[i].offset / 4] = RESET_VALUES[i].value;
    timer_del(&sd->card_timer);
    sd->has_card = !sd->cd_wp_level;
    sd->info1_events = 0;
    sd->info2_events = 0;
}

void w218x_sd_reset(W218xState *s) {
    W218xSd *sd = &s->sd;

    sd_apply_pulls(sd, s->mm[W218X_MMREG_914 / 4]);
    sd_update_dat3_detection(sd);
    sd->has_spare_status = true;
    sd->has_range_error = false;
    w218x_sd_reset_core(s);
}

void w218x_sd_power_on(W218xState *s) {
    W218xSd *sd = &s->sd;

    sd->cd_wp_level = true;
    sd->cmd_level = true;
    sd->cmd_sample = true;
    sd->dat0_level = true;
    sd->dat0_sample = true;
}

void w218x_sd_init(W218xState *s) {
    W218xSd *sd = &s->sd;

    timer_init_ns(&sd->command_timer, QEMU_CLOCK_VIRTUAL, sd_handle_command_end, s);
    timer_init_ns(&sd->card_timer, QEMU_CLOCK_VIRTUAL, sd_accept_cd_level, s);
    timer_init_ns(&sd->dat3_timer, QEMU_CLOCK_VIRTUAL, sd_handle_dat3_card, s);
}

void w218x_sd_realize(W218xState *s) {
    debug_channel_init_child(&s->sd.dbg, &s->dbg, "SD");
    s->sd.dbg.io_format = &debug_regs_format;
    s->sd.dbg.io_format_opaque = &w218x_sd_debug_regs;
}

void w218x_sd_unrealize(W218xState *s) {
    W218xSd *sd = &s->sd;

    timer_del(&sd->command_timer);
    timer_del(&sd->card_timer);
    timer_del(&sd->dat3_timer);
    debug_channel_cleanup(&sd->dbg);
}
