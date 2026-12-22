/* SPDX-License-Identifier: GPL-2.0-or-later */
#ifndef HW_GPU_W218X_H
#define HW_GPU_W218X_H

#include "qemu/timer.h"
#include "hw/core/static-memory-bus.h"
#include "hw/i2c/i2c.h"
#include "hw/ssi/ssi-port.h"
#include "system/debug-channel.h"

#include "2d.h"

#define TYPE_W218X "w218x"
OBJECT_DECLARE_SIMPLE_TYPE(W218xState, W218X)

#define W218X_MM_SIZE 0x10000
#define W218X_MM_COUNT (W218X_MM_SIZE / 4)
#define W218X_SRAM_SIZE 0x20000
#define W218X_SDRAM_SIZE 0x200000
#define W218X_GPIO_GROUP_PINS 16
#define W218X_CFG_COUNT 32
#define W218X_CP_RAM_WORDS 256
#define W218X_CP_CALL_DEPTH 2
#define W218X_COMMAND_FIFO_ENTRIES 16
#define W218X_HOST_FIFO_ENTRIES 18
#define W218X_I2C_FIFO_BYTES 16

enum W218xChannelId {
    W218X_CHANNEL_A,
    W218X_CHANNEL_B,
    W218X_CHANNELS,
};

enum W218xGpioGroup {
    W218X_GPIO_GROUP_0,
    W218X_GPIO_GROUP_16,
    W218X_GPIO_GROUP_C,
    W218X_GPIO_GROUPS,
};

typedef struct W218xCommand W218xCommand;
typedef struct W218xCommandFifo W218xCommandFifo;
typedef struct W218xCp W218xCp;
typedef struct W218xCpRegs W218xCpRegs;
typedef struct W218xEngine W218xEngine;
typedef struct W218xGpio W218xGpio;
typedef struct W218xGpioPin W218xGpioPin;
typedef struct W218xI2c W218xI2c;
typedef struct W218xMmLatch W218xMmLatch;
typedef struct W218xLcdPads W218xLcdPads;
typedef struct W218xRectangle W218xRectangle;
typedef struct W218xTftCli W218xTftCli;

/* A 32-bit register is accessed in two halfword cycles; the latch holds it between them. */
struct W218xMmLatch {
    uint32_t offset;
    uint32_t value;
    uint8_t halves;
};

struct W218xRectangle {
    bool is_param_expected;
    uint32_t pitch_bytes;
    uint32_t length_bytes;
    uint32_t row_address;
};

struct W218xGpioPin {
    W218xState *owner;
    enum W218xGpioGroup group;
    uint8_t index;
    qemu_irq out;
};

struct W218xGpio {
    W218xGpioPin pins[W218X_GPIO_GROUPS][W218X_GPIO_GROUP_PINS];
    uint16_t external_levels[W218X_GPIO_GROUPS];
    QEMUTimer pwm_timer;
};

struct W218xLcdPads {
    SSIBus *cli_bus;
    SSITargetPort host_port;
    qemu_irq dclk_out;
    qemu_irq ls_out;
    qemu_irq gs_out;
    qemu_irq gclk_out;
    qemu_irq lcdd16_out;
    uint32_t levels;
    uint8_t panel_data;
    bool dclk_in;
    bool ad0;
    bool ad2;
    bool ad20;
};

/* A display frame on the TFT-CLI port; line is the next one to send. */
struct W218xTftCli {
    QEMUTimer line_timer;
    bool is_active;
    int64_t frame_start_ns;
    int64_t line_ns;
    uint32_t line;
    uint32_t surface_offset;
    uint32_t surface_pitch;
};

struct W218xCpRegs {
    uint32_t acc;
    uint32_t input;
    uint32_t data;
    uint32_t rf[2];
    uint16_t base;
    uint16_t basem;
    uint16_t index;
    uint16_t scr;
    uint8_t pc;
    uint8_t routine;
    uint8_t stack[W218X_CP_CALL_DEPTH];
    uint8_t depth;
    uint8_t repeat_pc;
    bool has_repeat_pc;
};

struct W218xCp {
    int units_left;
    uint32_t ram_lo[W218X_CP_RAM_WORDS];
    uint8_t ram_hi[W218X_CP_RAM_WORDS];
    uint8_t ram_read_address;
    W218xCpRegs regs;
    bool is_busy;
    bool is_in_packet;
    bool is_indirect;
    bool has_progress;
    bool is_polling;
    uint32_t body_left;
    uint32_t indirect_address;
};

struct W218xCommand {
    uint32_t offset;
    uint32_t value;
};

/*
 * Register writes of the CP and the host pass this FIFO. WAIT_UNTIL holds it until its conditions are met, a running
 * 2D operation holds the writes of the 2D registers. The host fills its own entries behind those of the CP.
 */
struct W218xCommandFifo {
    W218xCommand commands[W218X_COMMAND_FIFO_ENTRIES + W218X_HOST_FIFO_ENTRIES];
    uint32_t count;
    uint32_t wait_conditions;
};

/* The CP and the 2D engine work on the system clock; time_ns is the guest time they have reached. */
struct W218xEngine {
    QEMUTimer timer;
    int64_t time_ns;
    bool is_active;
    bool is_advancing;
    bool has_work;
};

/*
 * The I2C master. The host and the transfer have their own FIFO indexes. byte_timer ends every byte of a transfer and
 * its stop phase; result holds the status bit that the stop phase sets.
 */
struct W218xI2c {
    I2CBus *bus;
    QEMUTimer byte_timer;
    bool scl_level;
    bool sda_level;
    uint8_t fifo[W218X_I2C_FIFO_BYTES];
    uint8_t write_index;
    uint8_t read_index;
    bool is_active;
    uint8_t bytes_done;
    uint32_t result;
};

struct W218xState {
    DeviceState parent_obj;
    DebugChannel dbg;
    StaticMemoryPort host_port;
    qemu_irq waitb_out;
    qemu_irq int0b_out;
    int int0b_level;
    QEMUTimer int0b_timer;
    W218xLcdPads lcd_pads;
    W218xGpio gpio;
    W218xTftCli tft_cli;
    W218xI2c i2c;
    Clock *vip0clko;
    W218xCp cp;
    W218xCommandFifo command_fifo;
    W218x2d d2;
    W218xEngine engine;
    QEMUTimer cli_timer;
    bool reset_active;

    uint8_t index;
    uint8_t bam;
    int64_t read_ready_ns;
    bool read_fetch_pending;
    uint32_t channel_address[W218X_CHANNELS];
    uint8_t started_address_modes;
    W218xRectangle rectangle;
    bool scratch_high_half;
    W218xMmLatch write_latch;
    W218xMmLatch read_latch;

    uint8_t cfg[W218X_CFG_COUNT];
    uint32_t mm[W218X_MM_COUNT];
    uint32_t active_cif_cntl;
    unsigned long *mm_known;
    uint8_t clock_test_count;
    int64_t clock_test_done_ns;
    int64_t timer_base_ns;
    bool display_running;
    int64_t vblank_ns;
    QEMUTimer vblank_timer;
    uint8_t sram[W218X_SRAM_SIZE];
    bool sdram_started;
    uint8_t sdram[W218X_SDRAM_SIZE];
};

static inline uint8_t w218x_expand_channel_5_to_6(uint8_t value) {
    return (value << 1) | (value >> 4);
}

uint32_t w218x_mm_read(W218xState *s, uint32_t offset);
void w218x_mm_write(W218xState *s, uint32_t offset, uint32_t value, bool is_complete);
void w218x_irq_update(W218xState *s);
uint8_t *w218x_get_memory(W218xState *s, uint32_t address, uint32_t size);

bool w218x_command_fifo_is_full(W218xState *s);
void w218x_command_fifo_write(W218xState *s, uint32_t offset, uint32_t value);
void w218x_command_fifo_write_host(W218xState *s, uint32_t offset, uint32_t value, bool is_complete);
void w218x_command_fifo_wait(W218xState *s, uint32_t conditions);
void w218x_command_fifo_release(W218xState *s, uint32_t conditions);
void w218x_command_fifo_advance(W218xState *s);

void w218x_engine_kick(W218xState *s);
void w218x_engine_sync(W218xState *s);
void w218x_engine_update(W218xState *s);
uint32_t w218x_engine_read_status(W218xState *s);
void w218x_engine_reset(W218xState *s);
void w218x_engine_init(W218xState *s);

bool w218x_2d_has_register(uint32_t offset);
bool w218x_2d_is_blocked(W218xState *s, uint32_t offset);
bool w218x_2d_is_busy(W218xState *s);
void w218x_2d_handle_write(W218xState *s, uint32_t offset, uint32_t value);
void w218x_2d_run(W218xState *s, uint32_t clocks);
void w218x_2d_reset(W218xState *s);
void w218x_2d_draw(W218xState *s, int count);

void w218x_cp_kick(W218xState *s);
void w218x_cp_start_indirect(W218xState *s, uint32_t dwords);
void w218x_cp_update_queue(W218xState *s);
uint32_t w218x_cp_read_status(W218xState *s);
uint32_t w218x_cp_read_control(W218xState *s);
uint32_t w218x_cp_read_ram(W218xState *s, uint32_t offset);
void w218x_cp_write_ram(W218xState *s, uint32_t value);
void w218x_cp_run(W218xState *s, uint32_t clocks);
void w218x_cp_reset(W218xState *s);

uint32_t w218x_clock_get_reference_hz(W218xState *s);
bool w218x_clock_is_fast_mode(W218xState *s);
uint32_t w218x_clock_get_system_hz(W218xState *s);
void w218x_clock_update_camera(W218xState *s);
void w218x_clock_test_write(W218xState *s, uint32_t value);
uint32_t w218x_clock_test_read(W218xState *s);
uint32_t w218x_timer_read(W218xState *s);
void w218x_timer_sync(W218xState *s);

uint32_t w218x_display_get_line_pixels(W218xState *s);
uint32_t w218x_display_get_lines(W218xState *s);
int64_t w218x_display_get_line_ns(W218xState *s);
void w218x_display_handle_vblank(W218xState *s);
void w218x_display_write_latch(W218xState *s, uint32_t offset, uint32_t value, uint32_t groups);
uint32_t w218x_display_read_status(W218xState *s);
void w218x_display_sync(W218xState *s);
void w218x_display_update(W218xState *s);
void w218x_display_init(W218xState *s);

void w218x_tft_cli_trigger(W218xState *s);
void w218x_tft_cli_update(W218xState *s);
bool w218x_tft_cli_sample_bus(W218xState *s, uint8_t *data, bool *strobe);
void w218x_tft_cli_init(W218xState *s);

void w218x_cli_start(W218xState *s);
void w218x_cli_update(W218xState *s);
void w218x_cli_init(W218xState *s);

void w218x_i2c_write_control(W218xState *s, uint32_t value);
void w218x_i2c_write_data(W218xState *s, uint8_t value);
uint8_t w218x_i2c_read_data(W218xState *s);
void w218x_i2c_reset(W218xState *s);
void w218x_i2c_init(W218xState *s);

uint32_t w218x_gpio_read(W218xState *s, enum W218xGpioGroup group);
void w218x_gpio_update(W218xState *s);
void w218x_gpio_init(W218xState *s);

void w218x_lcd_pads_init(W218xState *s);
void w218x_lcd_pads_update(W218xState *s);
uint32_t w218x_lcd_pads_read(W218xState *s);
void w218x_lcd_pads_send(W218xState *s, bool is_command, const uint32_t *bytes, size_t count);
bool w218x_lcd_is_bypassed(W218xState *s);
uint32_t w218x_lcd_bypass_transfer(SSITarget *target, uint32_t data);
void w218x_lcd_bypass_transfer_block(SSITarget *target, const uint32_t *tx, uint32_t *rx, size_t count);

#endif
