/* SPDX-License-Identifier: GPL-2.0-or-later */
#ifndef HW_GPU_W218X_H
#define HW_GPU_W218X_H

#include "qemu/timer.h"
#include "hw/audio/i2s.h"
#include "hw/core/memory-bus.h"
#include "hw/core/pin-net.h"
#include "hw/gpu/ati-dsp.h"
#include "hw/i2c/i2c.h"
#include "hw/power/power-pin.h"
#include "hw/sensor/camera-bus.h"
#include "hw/ssi/ssi-port.h"
#include "system/debug-channel.h"

#include "2d.h"

#define TYPE_W218X "w218x"
OBJECT_DECLARE_SIMPLE_TYPE(W218xState, W218X)

#define W218X_MM_SIZE 0x10000
#define W218X_MM_COUNT (W218X_MM_SIZE / 4)
#define W218X_SRAM_SIZE 0x20000
#define W218X_SRAM_BLOCKS 2
#define W218X_SRAM_BLOCK_SIZE 0x10000
#define W218X_RTDMA_BUFFERS 4
#define W218X_SDRAM_SIZE 0x200000
#define W218X_DSPS 2
#define W218X_GPIO_GROUP_PINS 16
#define W218X_CFG_COUNT 32
#define W218X_CP_RAM_WORDS 256
#define W218X_CP_CALL_DEPTH 2
#define W218X_CP_QUEUE_DWORDS 16
#define W218X_DMA_TABLES 2
#define W218X_DMA_WAITING_TABLES 10
#define W218X_IDCT_BLOCK_SIZE 8
#define W218X_IDCT_COEFFICIENTS (W218X_IDCT_BLOCK_SIZE * W218X_IDCT_BLOCK_SIZE)
#define W218X_IDCT_BLOCKS 18
#define W218X_HELD_WORKS 7
#define W218X_COMMAND_FIFO_ENTRIES 16
#define W218X_HOST_FIFO_ENTRIES 18
#define W218X_I2C_FIFO_BYTES 16
#define W218X_VIP_FIFO_DWORDS 16
#define W218X_JPEG_BLOCK_SIZE 8
#define W218X_JPEG_COEFFICIENTS 64
#define W218X_JPEG_BURST_BYTES 16
#define W218X_RTDMA_PLANES 3
/* Channel 2 keeps the camera buffer that it reads and three waiting ones. */
#define W218X_RTDMA_SEGMENTS 4
#define W218X_MCU_PIXELS 16
#define W218X_MCU_CHROMAS 2
#define W218X_OVERLAY_BUFFERS 3
#define W218X_CURSORS 2
#define W218X_COLOR_CHANNELS 3
#define W218X_PANEL_DATA_LINES 8
/* The registers from GRAPHIC_CNTL to OV1_VIDEO_KEY. */
#define W218X_LAYER_REGISTERS 114
#define W218X_LAYER_QUEUE_BYTES 256
#define W218X_AUDIO_QUEUE_ENTRIES 16
#define W218X_AUDIO_FIFO_WORDS 16
/* Audio time counts the reference clock with this many fractional bits. */
#define W218X_AUDIO_TIME_BITS 16
#define W218X_AUDIO_LINE_FRAMES 512
#define W218X_SD_CORE_SIZE 0x200

enum W218xChannelId {
    W218X_CHANNEL_A,
    W218X_CHANNEL_B,
    W218X_CHANNELS,
};

/* Channel 0 writes the camera frames, channel 1 writes the output of the JPEG block and channel 2 reads its input. */
enum W218xRtdmaChannel {
    W218X_RTDMA_VIP,
    W218X_RTDMA_VP_WR,
    W218X_RTDMA_VP_RD,
    W218X_RTDMA_CHANNELS,
};

/* The first plane also holds the pixels of the formats with one plane. */
enum W218xSurfacePlane {
    W218X_SURFACE_Y,
    W218X_SURFACE_U,
    W218X_SURFACE_V,
    W218X_SURFACE_PLANES,
};

/* The codes of GRAPHIC_ROTATE.ROTATE and OV1_ROTATE.ROTATION in degrees. */
enum W218xRotation {
    W218X_ROTATION_0,
    W218X_ROTATION_90,
    W218X_ROTATION_270,
    W218X_ROTATION_180,
};

enum W218xJpegTable {
    W218X_JPEG_TABLE_LUMA,
    W218X_JPEG_TABLE_CHROMA,
    W218X_JPEG_TABLES,
};

enum W218xJpegComponent {
    W218X_JPEG_Y,
    W218X_JPEG_CB,
    W218X_JPEG_CR,
    W218X_JPEG_COMPONENTS,
};

enum W218xGpioGroup {
    W218X_GPIO_GROUP_0,
    W218X_GPIO_GROUP_16,
    W218X_GPIO_GROUP_20,
    W218X_GPIO_GROUP_36,
    W218X_GPIO_GROUP_C,
    W218X_GPIO_GROUPS,
};

/* With STREAM_EN the scan paces the frames of the TFT-CLI port, continuously or one per trigger. */
enum W218xScanMode {
    W218X_SCAN_OFF,
    W218X_SCAN_FREE,
    W218X_SCAN_CONTINUOUS,
    W218X_SCAN_TRIGGERED,
};

typedef struct W218xAudio W218xAudio;
typedef struct W218xAudioLines W218xAudioLines;
typedef struct W218xAudioRoutes W218xAudioRoutes;
typedef struct W218xAudioRx W218xAudioRx;
typedef struct W218xAudioTx W218xAudioTx;
typedef struct W218xAudioTxBuffer W218xAudioTxBuffer;
typedef struct W218xBusSample W218xBusSample;
typedef struct W218xBypassLine W218xBypassLine;
typedef struct W218xCli W218xCli;
typedef struct W218xColor W218xColor;
typedef struct W218xCommand W218xCommand;
typedef struct W218xCommandFifo W218xCommandFifo;
typedef struct W218xCp W218xCp;
typedef struct W218xCpQueue W218xCpQueue;
typedef struct W218xCpRegs W218xCpRegs;
typedef struct W218xCrtcPoint W218xCrtcPoint;
typedef struct W218xCrtcSignals W218xCrtcSignals;
typedef struct W218xCursor W218xCursor;
typedef struct W218xDma W218xDma;
typedef struct W218xEngine W218xEngine;
typedef struct W218xFlash W218xFlash;
typedef struct W218xGpio W218xGpio;
typedef struct W218xGpioPin W218xGpioPin;
typedef struct W218xGraphic W218xGraphic;
typedef struct W218xHeldWork W218xHeldWork;
typedef struct W218xI2c W218xI2c;
typedef struct W218xIdct W218xIdct;
typedef struct W218xImagePath W218xImagePath;
typedef struct W218xImagePathConfig W218xImagePathConfig;
typedef struct W218xJpeg W218xJpeg;
typedef struct W218xLayers W218xLayers;
typedef struct W218xLcdFormat W218xLcdFormat;
typedef struct W218xLcdPads W218xLcdPads;
typedef struct W218xMcu W218xMcu;
typedef struct W218xMemoryMap W218xMemoryMap;
typedef struct W218xMmLatch W218xMmLatch;
typedef struct W218xOverlay W218xOverlay;
typedef struct W218xOverlayFrame W218xOverlayFrame;
typedef struct W218xPanel W218xPanel;
typedef struct W218xPower W218xPower;
typedef struct W218xReadBuffer W218xReadBuffer;
typedef struct W218xRectangle W218xRectangle;
typedef struct W218xReducedMcu W218xReducedMcu;
typedef struct W218xRtdmaConfig W218xRtdmaConfig;
typedef struct W218xRtdmaFifo W218xRtdmaFifo;
typedef struct W218xRtdmaSegment W218xRtdmaSegment;
typedef struct W218xRtdmaTransfer W218xRtdmaTransfer;
typedef struct W218xScaler W218xScaler;
typedef struct W218xScan W218xScan;
typedef struct W218xScanPosition W218xScanPosition;
typedef struct W218xSd W218xSd;
typedef struct W218xSurface W218xSurface;
typedef struct W218xTftCli W218xTftCli;
typedef struct W218xVip W218xVip;
typedef struct W218xWindow W218xWindow;
typedef struct W218xZoomInput W218xZoomInput;

/* A 32-bit register is accessed in two halfword cycles; the latch holds it between them. */
struct W218xMmLatch {
    uint32_t offset;
    uint32_t value;
    uint8_t halves;
};

/*
 * The read buffer of an indirect channel: one slot for the even and one for the odd dwords. An open dword is still
 * read from the buffer half by half. is_high_half selects the half of an address that does not advance.
 */
struct W218xReadBuffer {
    uint32_t dwords[2];
    uint32_t dword_address;
    uint8_t unread_slot;
    bool is_unread;
    bool is_open;
    bool is_high_half;
    bool is_hung;
};

/* Where the registers of the memory controller put the SRAM and the SDRAM in the address space of the chip. */
struct W218xMemoryMap {
    uint32_t sram_start;
    uint32_t sram_size;
    uint32_t sram_offset_mask;
    uint32_t sram_block;
    uint32_t sdram_size;
    uint32_t sdram_extra_column_bits;
    uint32_t sdram_bank_and_row_mask;
    uint32_t sdram_column_mask;
};

/* BAM 3 sets RECTANGLE_ACCESS without enabling the rectangle. */
struct W218xRectangle {
    bool is_enabled;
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
    /* The levels that the pins have or keep while the chip does not drive them. */
    uint16_t released_levels[W218X_GPIO_GROUPS];
    uint8_t interrupt_levels;
    QEMUTimer pwm_timer;
};

/* One of the lines DQ7:0, which the CLI bypass can pass to the panel. */
struct W218xBypassLine {
    W218xState *owner;
    uint8_t index;
};

struct W218xLcdPads {
    SSIBus *cli_bus;
    SSITargetPort host_port;
    W218xBypassLine host_lines[W218X_PANEL_DATA_LINES];
    qemu_irq dclk_out;
    qemu_irq ls_out;
    qemu_irq gs_out;
    qemu_irq gclk_out;
    qemu_irq lcdd16_out;
    uint32_t levels;
    /* The levels that the pads have or keep while the chip does not drive them. */
    uint32_t released_levels;
    uint8_t host_low_data;
    bool ad0;
    bool ad2;
    bool ad20;
};

/*
 * The CRTC scan. @line started at line_start_ns; a triggered port has frames_left to scan. is_stopping lasts until the
 * port has sent the last frame of the continuous mode.
 */
struct W218xScan {
    QEMUTimer timer;
    enum W218xScanMode mode;
    bool is_running;
    bool is_stopping;
    bool is_status_frozen;
    uint32_t frozen_line;
    uint32_t frames_left;
    uint64_t frame;
    uint32_t line;
    int64_t line_start_ns;
    int64_t line_ns;
};

/* The place of the scan in a display frame; time_ns is the time since the line started. */
struct W218xScanPosition {
    bool is_active;
    uint32_t active_line;
    int64_t time_ns;
    int64_t line_ns;
    uint32_t line_pixels;
};

/* The pixel that the CRTC scans. The first half of a pixel is the high phase of DCLK. */
struct W218xCrtcPoint {
    uint64_t frame;
    uint32_t lines;
    uint32_t line_pixels;
    uint32_t line;
    uint32_t pixel;
    bool is_first_half;
};

/* The levels of the CRTC signals at one moment: the LCD pads, then the panel signals of the GPIO pins. */
struct W218xCrtcSignals {
    bool dclk;
    bool ss;
    bool ls;
    bool gs;
    bool gclk;
    bool goe;
    bool frame;
    bool ps1;
    bool rev;
    bool eck;
    bool cv4;
    bool serial_clock;
    bool serial_data;
};

/* The partial refresh and the serial port of the panel. */
struct W218xPanel {
    uint64_t first_refresh_frame;
    bool has_serial_start;
    bool is_serial_started;
    uint32_t serial_value;
    int64_t serial_start_ns;
};

/* The signals of the panel port at one moment. */
struct W218xBusSample {
    uint8_t data;
    bool is_strobe_high;
    bool is_image;
};

/*
 * What LCD_FORMAT keeps between lines: the number of the frame since the start of the stream, the last group of an STN
 * panel and the last word for DATA_INV.
 */
struct W218xLcdFormat {
    uint32_t frame;
    uint32_t group_lines;
    uint32_t sent_lines;
};

/* The display frame on the TFT-CLI port; without a frame there are no lines_left. */
struct W218xTftCli {
    W218xLcdFormat lcd_format;
    uint32_t lines_left;
    bool is_overrun;
};

/* A transfer of the CLI core. The panel takes its bytes when the timer ends it. */
struct W218xCli {
    QEMUTimer timer;
    int64_t start_ns;
    uint32_t data_address;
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

/* The dwords that the CP has read ahead from the ring or an indirect buffer. */
struct W218xCpQueue {
    uint32_t dwords[W218X_CP_QUEUE_DWORDS];
    uint32_t read_index;
    uint32_t count;
};

/*
 * The queues feed the body dwords of a packet one by one into body_dword, also while the CP is halted. A start pointer
 * replaces the read pointer of the ring when the CP reads the ring next.
 */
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
    bool is_stepping;
    bool is_output_blocked;
    uint32_t body_left;
    uint32_t body_dword;
    bool has_body_dword;
    uint32_t indirect_address;
    W218xCpQueue ring_queue;
    W218xCpQueue indirect_queue;
    uint32_t start_pointer;
    bool has_start_pointer;
    bool is_counting_host_writes;
    uint32_t host_writes;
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
    bool is_keeping_awake;
    bool is_advancing;
    bool has_work;
};

/* The memory DMA. The queue holds the tables behind the running one. */
struct W218xDma {
    int clocks_left;
    uint32_t tables[W218X_DMA_TABLES + W218X_DMA_WAITING_TABLES];
    uint32_t queued_tables;
    uint32_t last_table_number;
    bool is_active;
    bool is_blocked;
    bool has_descriptor;
};

/* The codes of STATUS.SYSTEM_PWM_MODE and PWRMGT_CNTL.PWM_MODE_REQ. */
enum W218xPowerMode {
    W218X_POWER_FAST,
    W218X_POWER_NORMAL,
    W218X_POWER_TURBO,
    W218X_POWER_SUSPEND,
};

/* A block whose next event comes with @timer; its event_ns is kept here during Suspend. */
struct W218xHeldWork {
    QEMUTimer *timer;
    int64_t *start_ns;
    int64_t event_ns;
    bool is_held;
};

/*
 * The reference clock of the chip stands still from sleep_ns on, which an automatic Suspend sets in advance; slept_ns
 * is the length of the earlier sleeps.
 */
struct W218xPower {
    QEMUTimer timer;
    enum W218xPowerMode mode;
    enum W218xPowerMode reported_mode;
    bool is_automatic;
    bool is_suspend_blocked;
    bool is_access_watched;
    int64_t report_ns;
    int64_t activity_ns;
    int64_t sleep_ns;
    int64_t slept_ns;
    W218xHeldWork held_works[W218X_HELD_WORKS];
};

/* A blocked transfer waits for a free bus, a stuck one ends only with the time limit or a reset. */
enum W218xI2cState {
    W218X_I2C_IDLE,
    W218X_I2C_BLOCKED,
    W218X_I2C_STUCK,
    W218X_I2C_RUNNING,
};

/*
 * The I2C master. The host and the transfer have their own FIFO indexes. timer ends every byte of a transfer, its stop
 * phase and the time limit; result holds the status bits that the stop phase sets.
 */
struct W218xI2c {
    I2CBus *bus;
    QEMUTimer timer;
    bool scl_level;
    bool sda_level;
    uint8_t fifo[W218X_I2C_FIFO_BYTES];
    uint8_t write_index;
    uint8_t read_index;
    enum W218xI2cState state;
    bool is_aborted;
    uint8_t bytes_done;
    uint32_t result;
};

/*
 * The SD core with its pins, which no card is connected to, so that the shared pull of CD and WP gives both one level.
 * The core sees CD only after card_timer, and CMD and DAT0 as the clock pin sampled them. dat3_timer runs while DAT3 is
 * high until it counts as a card.
 */
struct W218xSd {
    DebugChannel dbg;
    uint32_t regs[W218X_SD_CORE_SIZE / 4];
    uint32_t info1_events;
    uint32_t info2_events;
    QEMUTimer command_timer;
    QEMUTimer card_timer;
    QEMUTimer dat3_timer;
    uint32_t command_errors;
    /* The SD clock that the command timer counts, and the clocks left when it last changed. */
    uint32_t clock_hz;
    uint32_t clocks_left;
    bool is_busy;
    bool has_card;
    bool has_dat3_card;
    bool has_spare_status;
    bool has_range_error;
    bool cd_wp_level;
    bool cmd_level;
    bool cmd_sample;
    bool dat0_level;
    bool dat0_sample;
    bool dat3_level;
};

/*
 * The ring of receive buffers. busy counts the filled buffers, done those whose entry was not read; both are 4 bits.
 * time is the end of the last received frame, or of the last received bit while the port samples a line without its
 * clock; line_frame holds the line_bits bits of the frame so far.
 */
struct W218xAudioRx {
    bool is_enabled;
    bool is_muted;
    bool was_full;
    uint64_t time;
    uint64_t line_frame;
    uint32_t line_bits;
    uint32_t events;
    uint32_t buffer;
    uint32_t words;
    uint32_t busy;
    uint32_t done;
    uint32_t read_index;
    bool has_buffer_time;
    uint64_t buffer_time;
    bool has_lost_burst;
    uint32_t held;
    uint32_t held_words[W218X_AUDIO_FIFO_WORDS];
    uint32_t entries[W218X_AUDIO_QUEUE_ENTRIES];
    uint32_t times[W218X_AUDIO_QUEUE_ENTRIES];
};

struct W218xAudioTxBuffer {
    uint32_t address;
    bool is_timed;
};

/*
 * The queue of transmit buffers, the playing buffer and the next one, whose fetch starts when the FIFO holds the rest
 * of the playing buffer. time is the start of the next frame, line_frame the one before it.
 */
struct W218xAudioTx {
    bool is_enabled;
    bool is_muted;
    bool is_playing;
    bool has_next;
    bool is_next_blocked;
    bool has_second_sample;
    uint16_t second_sample;
    uint64_t time;
    uint64_t line_frame;
    uint32_t events;
    W218xAudioTxBuffer playing;
    W218xAudioTxBuffer next;
    uint32_t words;
    uint32_t position;
    uint32_t fetched;
    uint32_t fifo[W218X_AUDIO_FIFO_WORDS];
    uint32_t waiting;
    uint32_t read_index;
    W218xAudioTxBuffer queue[W218X_AUDIO_QUEUE_ENTRIES];
    uint32_t start_time;
    uint32_t start_delay;
};

/* The port routes that the last write of AUDIO_ROUTE_CNTL applied. */
struct W218xAudioRoutes {
    uint32_t gates;
    uint32_t to_host;
    uint32_t to_chip;
    uint32_t to_receiver;
    uint32_t ssi;
};

/*
 * The lines of the ports. A frame holds the left slot in the upper half. host_frames are the frames on their way back
 * to the host, *_shift_frame the last frame of a line whose receiver starts its frame at another bit.
 */
struct W218xAudioLines {
    I2SSinkPort host_in;
    I2SSourcePort host_out;
    I2STxBus *chip_out;
    I2SRxBus *chip_in;
    qemu_irq chip_data_out;
    I2SFormat host_in_format;
    I2SFormat host_out_format;
    I2SFormat chip_out_format;
    I2SFormat chip_in_format;
    uint32_t host_frames[W218X_AUDIO_LINE_FRAMES];
    uint32_t host_frames_start;
    uint32_t host_frames_count;
    uint64_t host_shift_frame;
    uint64_t host_edge_frame;
    uint64_t receiver_shift_frame;
    uint32_t slot;
    uint32_t ssi_frame;
    uint32_t ssi_phase;
};

/* The audio ports; all times are audio time. */
struct W218xAudio {
    QEMUTimer timer;
    W218xAudioRx rx;
    W218xAudioTx tx;
    W218xAudioRoutes routes;
    W218xAudioLines lines;
};

/* The buffers of an RTDMA channel that are finished and not read yet. */
struct W218xRtdmaFifo {
    uint8_t entries[W218X_RTDMA_BUFFERS];
    uint32_t read_index;
};

/* The registers of a channel that a running image does not follow. */
struct W218xRtdmaConfig {
    uint32_t control;
    uint32_t pointers[W218X_RTDMA_BUFFERS][W218X_RTDMA_PLANES];
    uint32_t width;
    uint32_t lines;
    uint32_t block_width;
    uint32_t block_lines;
};

/* Lines of a plane that lie in @buffer. A segment with first_line 0 starts the next plane. */
struct W218xRtdmaSegment {
    uint32_t buffer;
    uint32_t first_line;
    uint32_t lines;
};

/* A channel moves its planes block by block: all lines of a block in every plane, then the next block. */
struct W218xRtdmaTransfer {
    enum W218xRtdmaChannel channel;
    W218xRtdmaConfig config;
    W218xRtdmaSegment segments[W218X_RTDMA_SEGMENTS];
    uint32_t segment_count;
    uint32_t block_x;
    uint32_t block_y;
    uint32_t plane;
    uint32_t line;
    uint32_t column;
    uint32_t padding;
    bool is_done;
    bool is_discarded;
    bool has_lost_data;
};

/*
 * The camera port and its capture into RTDMA channel 0. is_started is the last START bit, is_capturing ends with the
 * last frame. line counts the lines of the window; the line timer ends the next event_lines of them.
 */
struct W218xVip {
    CameraBus *camera;
    QEMUTimer line_timer;
    bool has_source;
    CameraSignals signals;
    const uint8_t *data;
    int64_t frame_start_ns;
    bool is_started;
    bool is_capturing;
    bool is_stopping;
    bool has_captured_frame;
    uint32_t seen_frames;
    bool is_frame_open;
    uint32_t vertical_window;
    uint32_t first_line;
    uint32_t lines;
    uint32_t first_byte;
    uint32_t line_bytes;
    uint32_t line;
    uint32_t event_lines;
    uint32_t event_bytes;
    uint8_t last_luma[4];
    uint32_t fifo[W218X_VIP_FIFO_DWORDS];
    uint32_t buffer;
    uint32_t pointers[W218X_RTDMA_BUFFERS][W218X_RTDMA_PLANES];
    bool has_held_frame;
    uint32_t held_buffer;
    bool is_buffer_open;
    uint32_t written_bytes;
    W218xRtdmaTransfer transfer;
};

/*
 * The camera flash: trigger edges count the steps of a sequence, the edge timer ends the pulses and the pauses of the
 * running flash, whose timing is in pulse_register.
 */
struct W218xFlash {
    QEMUTimer edge_timer;
    bool is_started;
    bool is_running;
    bool input_level;
    uint32_t trigger_edge;
    bool is_capture_held;
    uint32_t frames_to_capture;
    uint32_t pulse_register;
    uint32_t pulses_left;
    bool is_on;
    int64_t next_edge_ns;
};

/* A macroblock of 16x16 pixels; the chroma blocks have 8 pixels and @chroma_lines lines. */
struct W218xMcu {
    uint8_t luma[W218X_MCU_PIXELS * W218X_MCU_PIXELS];
    uint8_t chroma[W218X_MCU_CHROMAS][W218X_MCU_PIXELS * W218X_MCU_PIXELS / 2];
    uint32_t chroma_lines;
};

struct W218xReducedMcu {
    uint8_t luma[W218X_MCU_PIXELS * W218X_MCU_PIXELS];
    uint8_t chroma[W218X_MCU_CHROMAS][W218X_MCU_PIXELS * W218X_MCU_PIXELS / 2];
    uint32_t luma_size;
    uint32_t chroma_size;
};

/* The last columns of the macroblock on the left, which the filters of the next one need. */
struct W218xScaler {
    uint8_t left_luma[W218X_MCU_PIXELS];
    uint8_t left_chroma[W218X_MCU_CHROMAS][W218X_MCU_PIXELS];
};

/* The digital zoom enlarges @pixels input pixels and lines to 16; @control is DZ_CNTL. */
struct W218xZoomInput {
    const W218xRtdmaTransfer *source;
    uint32_t control;
    uint32_t pixels;
    uint32_t end_line;
};

/*
 * The levels of the block that the host writes, and the decoded blocks by their number. The 2D engine takes a block
 * when its clocks are over; the lines of a taken block are still needed for the rest of its macroblock.
 */
struct W218xIdct {
    uint32_t control;
    uint32_t runs;
    uint8_t runs_left;
    uint32_t position;
    int16_t levels[W218X_IDCT_COEFFICIENTS];
    int32_t blocks[W218X_IDCT_BLOCKS][W218X_IDCT_COEFFICIENTS];
    uint8_t block_clocks[W218X_IDCT_BLOCKS];
    uint32_t received_blocks;
    uint32_t finished_blocks;
    uint32_t taken_blocks;
    uint32_t count;
    int64_t count_start_ns;
    uint32_t count_clock_hz;
};

/* The JPEG encoder: its quantizer tables, the bits of the next byte and the bytes of the next burst. */
struct W218xJpeg {
    uint8_t reciprocals[W218X_JPEG_TABLES][W218X_JPEG_COEFFICIENTS];
    uint8_t latched_reciprocals[W218X_JPEG_TABLES][W218X_JPEG_COEFFICIENTS];
    uint32_t table_index;
    int previous_dc[W218X_JPEG_COMPONENTS];
    int held_coefficients[W218X_JPEG_BLOCK_SIZE];
    uint32_t bits;
    uint32_t bit_count;
    uint8_t burst[W218X_JPEG_BURST_BYTES];
    uint32_t burst_bytes;
    uint32_t stream_bytes;
};

struct W218xImagePathConfig {
    uint32_t control;
    uint32_t output_options;
    uint32_t zoom;
    uint32_t zoom_route;
    uint32_t image_size;
    W218xRtdmaConfig source;
    W218xRtdmaConfig output;
};

/*
 * Channel 2 reads source planes, the JPEG block turns every macroblock into scaled pixels or a stream, and channel 1
 * writes them. The three stages have their own image sizes. The source is one plane, a chain of images or the buffers
 * of the VIP as they fill. next_config replaces config when a source plane starts. mcu counts the macroblocks of the
 * image in the JPEG block; the one in progress ends at mcu_end_ns.
 */
struct W218xImagePath {
    QEMUTimer timer;
    int64_t mcu_end_ns;
    bool is_active;
    bool is_processing;
    bool is_broken;
    bool is_following_vip;
    bool is_vip_ended;
    W218xImagePathConfig config;
    W218xImagePathConfig next_config;
    W218xRtdmaTransfer source;
    W218xRtdmaTransfer output;
    W218xScaler scaler;
    uint32_t filled_lines;
    uint32_t mcu;
    bool has_finished_image;
    uint32_t output_buffer;
    bool is_first_output;
    bool is_output_started;
    bool has_lost_output;
    bool has_held_image;
    uint32_t held_buffer;
};

/*
 * A layer in a YUV format has Y in red, U in green and V in blue until its conversion.
 * low_bits are the bits of a channel that the pixel format does not have. The chip sets them for the gamma correction,
 * the blending and the modulation of the panel port.
 */
struct W218xColor {
    uint8_t red;
    uint8_t green;
    uint8_t blue;
    uint8_t low_bits;
};

static inline uint8_t w218x_expand_channel_5_to_6(uint8_t value) {
    return (value << 1) | (value >> 4);
}

/* right and bottom are the first pixel and line after the window. */
struct W218xWindow {
    int left;
    int right;
    int top;
    int bottom;
};

/*
 * The source of a layer, with the @lines memory lines that it reads. line_bytes is what the first plane takes from
 * every memory line, step_bytes what a layer line takes from that stream, skipped_bytes what is lost at its start.
 */
struct W218xSurface {
    uint32_t format;
    bool swaps_red_blue;
    bool swaps_bytes;
    uint32_t rotate;
    uint32_t pointers[W218X_SURFACE_PLANES];
    uint32_t pitches[W218X_SURFACE_PLANES];
    uint32_t line_bytes;
    uint32_t step_bytes;
    uint32_t lines;
    uint32_t skipped_bytes;
    const uint8_t *queue;
};

struct W218xGraphic {
    bool is_enabled;
    W218xWindow window;
    W218xSurface surface;
    bool loses_first_line;
};

struct W218xCursor {
    bool is_enabled;
    W218xWindow window;
    uint32_t address;
    uint32_t image_x;
    uint32_t image_y;
    W218xColor colors[2];
};

/* The overlay registers of the current frame. The source size is the one after the rotation. */
struct W218xOverlayFrame {
    bool is_enabled;
    bool is_scaled;
    uint32_t control;
    W218xWindow window;
    W218xSurface surface;
    uint32_t first_source_line;
    uint32_t scale_control;
    uint32_t pixel_step;
    uint32_t line_step;
    uint32_t source_pixels;
    uint32_t source_lines;
    uint32_t stream_pixels;
    uint32_t graphic_key;
    uint32_t video_key;
    uint32_t blend;
    uint32_t yuv_control;
};

/* queue keeps the last source bytes of the last frame with a known format. */
struct W218xOverlay {
    W218xOverlayFrame frame;
    uint32_t filled_buffer;
    bool is_image_count_odd;
    uint8_t queue[W218X_LAYER_QUEUE_BYTES];
};

/* latched holds the registers of the last applied requests, registers and the rest what the current frame shows. */
struct W218xLayers {
    uint32_t latched[W218X_LAYER_REGISTERS];
    uint32_t registers[W218X_LAYER_REGISTERS];
    W218xColor background;
    W218xGraphic graphic;
    W218xOverlay overlay;
    W218xCursor cursors[W218X_CURSORS];
    uint32_t gamma_control;
    uint8_t gamma[W218X_COLOR_CHANNELS][256];
};

struct W218xState {
    DeviceState parent_obj;
    DebugChannel dbg;
    MemoryRegion host;
    MemoryBusPort host_port;
    qemu_irq waitb_out;
    qemu_irq int0b_out;
    int int0b_level;
    QEMUTimer int0b_timer;
    qemu_irq int1b_out;
    W218xLcdPads lcd_pads;
    W218xGpio gpio;
    W218xScan scan;
    W218xPanel panel;
    W218xTftCli tft_cli;
    W218xLayers layers;
    W218xVip vip;
    W218xFlash flash;
    W218xImagePath image_path;
    W218xJpeg jpeg;
    W218xIdct idct;
    W218xI2c i2c;
    W218xAudio audio;
    W218xSd sd;
    W218xRtdmaFifo rtdma_done;
    /* Cleared by a start: the next filled buffer applies BUSY_INIT. */
    bool rtdma_has_filled[W218X_RTDMA_CHANNELS];
    bool rtdma_has_finished[W218X_RTDMA_CHANNELS];
    uint8_t rtdma_interrupt_counts[W218X_RTDMA_CHANNELS];
    Clock *vip0clko;
    W218xCp cp;
    W218xDma dma;
    W218xCommandFifo command_fifo;
    W218x2d d2;
    W218xEngine engine;
    W218xPower power;
    W218xCli cli;
    PowerInput vddc;
    PowerInput vddr1;
    PowerInput i_vdd;
    bool is_powered;
    bool reset_active;

    uint8_t index;
    uint8_t bam;
    uint32_t read_polls_left;
    uint32_t channel_address[W218X_CHANNELS];
    uint8_t started_address_modes;
    uint8_t bam_rings;
    W218xRectangle rectangle;
    bool scratch_high_half;
    W218xMmLatch write_latch;
    W218xReadBuffer read_buffers[W218X_CHANNELS];
    bool is_status_read_last;
    bool is_fetch_blocked;

    /* A silent chip answers no memory and register access; its configuration space still works. */
    bool is_silent;
    bool is_silent_until_resetb;
    bool has_cp_reset;
    bool has_host_reset;
    uint32_t held_resets;
    uint32_t pending_interrupts;

    uint8_t cfg[W218X_CFG_COUNT];
    uint32_t mm[W218X_MM_COUNT];
    uint32_t active_cif_cntl;
    unsigned long *mm_known;
    bool is_counting_accesses;
    uint32_t clock_test_count;
    int64_t clock_test_done_ns;
    int64_t reference_base_ns;
    uint64_t reference_base_ticks;
    uint64_t timer_base_tick;
    uint32_t timer_stopped_phase;
    bool is_pll2_running;
    int64_t pll2_start_ns;
    bool sdram_started;
    bool sdram_is_32bit;
    bool sdram_is_cfg24;
    W218xMemoryMap memory_map;

    /* The address space of the chip, which the media DSPs access directly */
    MemoryRegion memory;
    MemoryRegion memory_map_region;
    MemoryRegion sram_blocks[W218X_SRAM_BLOCKS];
    MemoryRegion sdram_linear;
    MemoryRegion sram_region;
    MemoryRegion sdram_region;
    uint8_t *sram;
    uint8_t *sdram;

    MemoryRegion dsp_registers;
    AtiDsp *dsps[W218X_DSPS];
    bool dsp_in_reset[W218X_DSPS];
    Clock *sclk;
};

uint32_t w218x_mm_read(W218xState *s, uint32_t offset);
bool w218x_is_blocking_write(uint32_t offset, uint32_t value, bool is_host);
void w218x_mm_write(W218xState *s, uint32_t offset, uint32_t value, bool is_complete);
void w218x_irq_update(W218xState *s);

/* After a write of a register of the memory controller. */
void w218x_memory_update(W218xState *s);
uint8_t *w218x_get_memory(W218xState *s, uint32_t address, uint32_t size);
/* Measured on a W2182: reads outside of the memories give the start of the SRAM. */
const uint8_t *w218x_get_unmapped_memory(W218xState *s, uint32_t address);
/* The counters of the host accesses in the windows of MMREG_1D4 to MMREG_1EC. */
void w218x_memory_update_counter(W218xState *s, uint32_t offset);
void w218x_memory_count_access(W218xState *s, uint32_t address, bool is_write);
/* Must follow every write through a pointer of w218x_get_memory(): the media DSPs execute code from this memory. */
void w218x_memory_written(W218xState *s, const uint8_t *memory, uint32_t size);
void w218x_memory_clear(W218xState *s);
void w218x_sdram_clear(W218xState *s);
bool w218x_memory_realize(W218xState *s, Error **errp);
void w218x_memory_init(W218xState *s);

bool w218x_command_fifo_is_full(W218xState *s);
bool w218x_command_fifo_holds_host(W218xState *s);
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
bool w218x_2d_is_host_data(uint32_t offset);
bool w218x_2d_is_blocked(W218xState *s, uint32_t offset);
bool w218x_2d_is_busy(W218xState *s);
void w218x_2d_handle_write(W218xState *s, uint32_t offset, uint32_t value);
void w218x_2d_run(W218xState *s, uint32_t clocks);
void w218x_2d_reset(W218xState *s);
void w218x_2d_draw(W218xState *s, int count);

void w218x_cp_kick(W218xState *s);
void w218x_cp_start_indirect(W218xState *s, uint32_t dwords);
void w218x_cp_update_queue(W218xState *s);
void w218x_cp_restart_ring(W218xState *s);
void w218x_cp_write_start_pointer(W218xState *s, uint32_t value);
void w218x_cp_write_control(W218xState *s, uint32_t value);
void w218x_cp_update_write_counter(W218xState *s);
bool w218x_cp_ignores_write_pointer(W218xState *s);
void w218x_cp_count_host_write(W218xState *s, uint32_t address);
bool w218x_cp_is_above_watermark(W218xState *s);
void w218x_cp_copy_scratch(W218xState *s, uint32_t offset);
uint32_t w218x_cp_read_queue_control(W218xState *s);
uint32_t w218x_cp_read_queue_positions(W218xState *s);
uint32_t w218x_cp_read_status(W218xState *s);
uint32_t w218x_cp_read_control(W218xState *s);
uint32_t w218x_cp_read_ram(W218xState *s, uint32_t offset);
void w218x_cp_write_ram(W218xState *s, uint32_t value);
void w218x_cp_run(W218xState *s, uint32_t clocks);
void w218x_cp_reset(W218xState *s);

bool w218x_dma_holds_host(W218xState *s);
void w218x_dma_run(W218xState *s, uint32_t clocks);
void w218x_dma_queue_table(W218xState *s, uint32_t address);
void w218x_dma_write_status(W218xState *s, uint32_t value);
uint32_t w218x_dma_read(W218xState *s, uint32_t offset);
/* The busy flags in CP_STAT and MC_STATUS. */
uint32_t w218x_dma_get_busy_units(W218xState *s);
uint32_t w218x_dma_get_busy_memory(W218xState *s);
void w218x_dma_reset(W218xState *s);

/* Before every access of the host. */
void w218x_power_handle_host_access(W218xState *s, bool is_status_read);
/* The CP and the 2D engine started to work or went idle. */
void w218x_power_handle_engine(W218xState *s);
/* After a write of a register that selects the mode, SCLK or a PLL. */
void w218x_power_handle_write(W218xState *s, uint32_t offset);
enum W218xPowerMode w218x_power_get_reported_mode(W218xState *s);
void w218x_power_reset(W218xState *s);
void w218x_power_init(W218xState *s);

/* The time of the chip, which stands still in Suspend. */
int64_t w218x_clock_virtual_to_chip_ns(W218xState *s, int64_t virtual_ns);
int64_t w218x_clock_get_ns(W218xState *s);
/* The time of the running register access; a media DSP executes behind the virtual clock. */
int64_t w218x_clock_get_access_ns(W218xState *s);
uint32_t w218x_clock_get_reference_hz(W218xState *s);
bool w218x_clock_is_pll2_running(W218xState *s);
bool w218x_clock_is_system_from_pll2(W218xState *s);
uint32_t w218x_clock_get_system_hz(W218xState *s);
uint64_t w218x_clock_get_vclk_hz(W218xState *s);
/* PLL_32_I2S, 0 while it does not run. */
uint32_t w218x_clock_get_audio_pll_hz(W218xState *s);
uint32_t w218x_clock_get_panel_port_hz(W218xState *s);
/* 0 while the source of the pixel clock is stopped. */
uint32_t w218x_clock_get_pixel_hz(W218xState *s);
void w218x_clock_update_camera(W218xState *s);
void w218x_clock_handle_pll2_write(W218xState *s);
void w218x_clock_test_write(W218xState *s, uint32_t value);
uint32_t w218x_clock_test_read(W218xState *s);
uint32_t w218x_clock_test_read_status(W218xState *s);
/* Applies a change of the clocks to everything that runs on them. */
void w218x_clock_update(W218xState *s);
/* The ticks of the reference clock since the reset; the clock must be synced before its rate changes. */
uint64_t w218x_clock_get_reference_ticks(W218xState *s);
/* The time of QEMU_CLOCK_VIRTUAL; the chip must not be in Suspend. */
int64_t w218x_clock_get_tick_ns(W218xState *s, uint64_t tick);
void w218x_clock_sync_reference(W218xState *s);
/* The value of TIMER_COUNT at the reference clock tick @tick. */
uint32_t w218x_timer_get_count(W218xState *s, uint64_t tick);
/* The reference clocks since the last count. */
uint32_t w218x_timer_get_phase(W218xState *s);
void w218x_timer_sync(W218xState *s);

void w218x_display_write_latch(W218xState *s, uint32_t offset, uint32_t value);
uint32_t w218x_display_read_status(W218xState *s);
uint32_t w218x_display_read_clock_control(W218xState *s);
/* Brings the scan to the current guest time; must precede every change of its settings and clocks. */
void w218x_display_sync(W218xState *s);
/* Applies a change of the settings, clocks or awaited events. */
void w218x_display_update(W218xState *s);
void w218x_display_trigger_frame(W218xState *s);
/* False if no frame is on the TFT-CLI port. */
bool w218x_display_get_stream_position(W218xState *s, W218xScanPosition *position);
/* The pixel at @time_ns, now or shortly before. False while the CRTC does not scan. */
bool w218x_display_get_crtc_point(W218xState *s, int64_t time_ns, W218xCrtcPoint *point);
void w218x_display_init(W218xState *s);

W218xCrtcSignals w218x_crtc_get_signals(W218xState *s);
/* The levels without the scan. */
W218xCrtcSignals w218x_crtc_get_idle_signals(W218xState *s);
/* A new refresh setting starts with a refreshed frame. */
void w218x_crtc_write_refresh_control(W218xState *s);
void w218x_crtc_write_serial_port(W218xState *s, uint32_t value);

void w218x_lcd_format_start(W218xLcdFormat *format);
/* Turns the colours of the active line @line into words of the 18 port lines; @control is LCD_FORMAT. */
void w218x_lcd_format_encode_line(
    uint32_t control,
    uint32_t line_order,
    W218xLcdFormat *format,
    uint32_t line,
    const W218xColor *colors,
    uint32_t pixels,
    uint32_t *words
);

void w218x_tft_cli_start_stream(W218xState *s);
/* Starts a frame of the next @lines active lines of the scan. */
void w218x_tft_cli_begin_frame(W218xState *s, uint32_t lines);
/* Ignores the active line @line without a frame. True for the last line of the frame. */
bool w218x_tft_cli_send_line(W218xState *s, uint32_t line, int64_t line_ns);
/* False if the port did not send the frame completely. */
bool w218x_tft_cli_end_frame(W218xState *s);
/* False if the scan does not run for the port. */
bool w218x_tft_cli_sample_bus(W218xState *s, W218xBusSample *sample);

/* False for a code that shows the queue instead of reading the memory. */
bool w218x_surface_has_format(const W218xSurface *surface);
bool w218x_surface_is_yuv(const W218xSurface *surface);
bool w218x_surface_is_scaled_from_half_words(const W218xSurface *surface);
uint32_t w218x_surface_get_line_pixels(const W218xSurface *surface);
/* The bytes of the first plane that @pixels take, in whole words. */
uint32_t w218x_surface_get_line_bytes(const W218xSurface *surface, uint32_t pixels);
/* Reads the first @count pixels of a layer line; @raw_pixels can be NULL. */
void w218x_surface_read_line(
    W218xState *s,
    const W218xSurface *surface,
    uint32_t line,
    uint32_t count,
    W218xColor *colors,
    uint16_t *raw_pixels
);
/* Leaves the last bytes of @surface in @queue. */
void w218x_surface_fill_queue(W218xState *s, const W218xSurface *surface, uint8_t *queue);

/* Applies the requested latches and takes the registers that the frame shows. */
void w218x_layers_begin_frame(W218xState *s);
void w218x_layers_handle_write(W218xState *s, uint32_t offset);
/* Draws the pixels from 0 to @count of the CRTC line @line. */
void w218x_layers_draw_line(W218xState *s, int line, W218xColor *colors, int count);
/* The register of a layer in the current frame. */
uint32_t w218x_layers_get_register(W218xState *s, uint32_t offset);
W218xWindow w218x_layers_get_window(W218xState *s, uint32_t horizontal_offset, uint32_t vertical_offset);
void w218x_layers_reset(W218xState *s);
W218xColor w218x_color_from_register(uint32_t value);

void w218x_gamma_update(W218xState *s);
void w218x_gamma_correct(W218xState *s, W218xColor *colors, uint32_t count);

void w218x_cursor_begin_frame(W218xState *s);
void w218x_cursor_update_colors(W218xState *s);
void w218x_cursor_draw(W218xState *s, int line, W218xColor *colors, int count);

/* After a change of the image counts. */
void w218x_overlay_update_buffer(W218xState *s);
void w218x_overlay_begin_frame(W218xState *s);
void w218x_overlay_update_frame(W218xState *s);
/* Combines the overlay with the graphics in @colors; @keys are the pixels of the graphics before their conversion. */
void w218x_overlay_draw(W218xState *s, int line, W218xColor *colors, const uint16_t *keys, int count);
void w218x_overlay_end_frame(W218xState *s);

/* Reads the register of @channel that corresponds to the channel 0 register @vip_offset. */
uint32_t w218x_rtdma_get_register(W218xState *s, enum W218xRtdmaChannel channel, uint32_t vip_offset);
uint32_t w218x_rtdma_get_first_buffer(W218xState *s, enum W218xRtdmaChannel channel);
uint32_t w218x_rtdma_get_next_buffer(W218xState *s, enum W218xRtdmaChannel channel, uint32_t buffer);
uint32_t w218x_rtdma_get_last_filled_buffer(W218xState *s, enum W218xRtdmaChannel channel);
uint32_t w218x_rtdma_get_frame_count(W218xState *s, enum W218xRtdmaChannel channel);
void w218x_rtdma_set_idle(W218xState *s, enum W218xRtdmaChannel channel, bool is_idle);
void w218x_rtdma_count_frame(W218xState *s, enum W218xRtdmaChannel channel);
/* Reports a finished buffer in the status, the interrupts and DONE_FIFO. */
void w218x_rtdma_publish_buffer(W218xState *s, enum W218xRtdmaChannel channel, uint32_t buffer);
void w218x_rtdma_mark_busy(W218xState *s, enum W218xRtdmaChannel channel, uint32_t buffer);
bool w218x_rtdma_is_busy(W218xState *s, enum W218xRtdmaChannel channel, uint32_t buffer);
W218xRtdmaConfig w218x_rtdma_read_config(W218xState *s, enum W218xRtdmaChannel channel);
/* Moves @buffer to the first free one from there on; false, with @buffer unchanged, if the frame is dropped. */
bool w218x_rtdma_find_capture_buffer(W218xState *s, uint32_t *buffer);
void w218x_rtdma_release_buffers(W218xState *s, enum W218xRtdmaChannel channel, uint32_t buffers);
bool w218x_rtdma_has_free_buffer(W218xState *s, enum W218xRtdmaChannel channel, uint32_t buffer);
void w218x_rtdma_mark_unread(W218xState *s, uint32_t buffer);
void w218x_rtdma_mark_read(W218xState *s, uint32_t buffer);
/* A new channel configuration releases every buffer and applies its BUSY_INIT to the first filled one. */
void w218x_rtdma_release_all(W218xState *s, enum W218xRtdmaChannel channel);
/* Removes the oldest finished buffer of the write channel. */
uint32_t w218x_rtdma_pop_done(W218xState *s);
void w218x_rtdma_acknowledge(W218xState *s, enum W218xRtdmaChannel channel, uint32_t value);
void w218x_rtdma_reset(W218xState *s, enum W218xRtdmaChannel channel);
void w218x_rtdma_reset_counters(W218xState *s);

void w218x_rtdma_transfer_start(
    W218xRtdmaTransfer *transfer,
    enum W218xRtdmaChannel channel,
    const W218xRtdmaConfig *config
);
void w218x_rtdma_transfer_finish(W218xState *s, W218xRtdmaTransfer *transfer);
/* Return the bytes moved, less than @size when the planes end. */
uint32_t w218x_rtdma_transfer_write(W218xState *s, W218xRtdmaTransfer *transfer, const uint8_t *data, uint32_t size);
uint32_t w218x_rtdma_transfer_read(W218xState *s, W218xRtdmaTransfer *transfer, uint8_t *data, uint32_t size);
/* Reads a part of a line without moving the transfer. */
void w218x_rtdma_transfer_read_line(
    W218xState *s,
    const W218xRtdmaTransfer *transfer,
    uint32_t plane,
    uint32_t line,
    uint32_t first_byte,
    uint8_t *data,
    uint32_t size
);
void w218x_rtdma_transfer_advance_block(W218xRtdmaTransfer *transfer);

void w218x_vip_write_capture_control(W218xState *s, uint32_t value);
/* A frame that lost its input goes on when the input returns. */
void w218x_vip_handle_port_write(W218xState *s);
void w218x_vip_write_table_control(W218xState *s, uint32_t value);
uint32_t w218x_vip_read_table(W218xState *s);
void w218x_vip_reset(W218xState *s);
void w218x_vip_init(W218xState *s);

void w218x_flash_write_start(W218xState *s, uint32_t value);
void w218x_flash_update(W218xState *s);
void w218x_flash_handle_frame(W218xState *s, bool is_capturing);
void w218x_flash_handle_input(W218xState *s, bool level);
/* Puts the flash outputs over the @levels that @group drives. */
uint32_t w218x_flash_override_levels(W218xState *s, enum W218xGpioGroup group, uint32_t levels);
void w218x_flash_reset(W218xState *s);
void w218x_flash_init(W218xState *s);

void w218x_scaler_enlarge(W218xState *s, const W218xZoomInput *input, W218xMcu *mcu);
void w218x_scaler_halve_chroma(W218xMcu *mcu, bool is_enlarged);
W218xReducedMcu w218x_scaler_reduce(W218xScaler *scaler, const W218xMcu *mcu, uint32_t shift, bool is_line_start);

void w218x_image_path_start(W218xState *s);
/* Whether the path is behind the current guest time. May be called without the BQL. */
bool w218x_image_path_is_due(W218xState *s);
/* Brings the path to the current guest time; must precede every access that a running image can observe. */
void w218x_image_path_sync(W218xState *s);
void w218x_image_path_write_output(W218xState *s, const uint8_t *data, uint32_t size);
void w218x_image_path_handle_vip_start(W218xState *s);
void w218x_image_path_handle_vip_frame(W218xState *s);
void w218x_image_path_handle_vip_end(W218xState *s);
bool w218x_image_path_has_unread_lines(W218xState *s, uint32_t buffer, uint32_t lines);
void w218x_image_path_handle_vip_buffer(W218xState *s, uint32_t buffer);
void w218x_image_path_reset_codec(W218xState *s);
void w218x_image_path_reset(W218xState *s);
void w218x_image_path_init(W218xState *s);

void w218x_jpeg_write_table(W218xState *s, uint32_t value);
/* Takes the written tables for the next macroblock. */
void w218x_jpeg_latch_tables(W218xState *s);
void w218x_jpeg_encode_mcu(W218xState *s, uint32_t index, const W218xMcu *mcu);
/* False if the mode never ends an image. */
bool w218x_jpeg_finish_image(W218xState *s);
void w218x_jpeg_reset_stream(W218xState *s);
void w218x_jpeg_reset(W218xState *s);

void w218x_idct_write_runs(W218xState *s, uint32_t value);
void w218x_idct_write_levels(W218xState *s, uint32_t value);
void w218x_idct_write_control(W218xState *s, uint32_t value);
void w218x_idct_write_counter(W218xState *s, uint32_t value);
uint32_t w218x_idct_read_counter(W218xState *s);
void w218x_idct_update_clock(W218xState *s);
bool w218x_idct_has_block(W218xState *s);
bool w218x_idct_is_busy(W218xState *s);
int w218x_idct_get_pixel(W218xState *s, int x, int y);
int w218x_idct_get_intra_bias(W218xState *s);
void w218x_idct_take_block(W218xState *s);
void w218x_idct_run(W218xState *s, uint32_t clocks);
void w218x_idct_reset(W218xState *s);

void w218x_cli_trigger(W218xState *s);
/* An RTDMA image is complete in @buffer. */
void w218x_cli_handle_image(W218xState *s, uint32_t buffer);
void w218x_cli_update(W218xState *s);
/* False if no transfer is on the panel port. */
bool w218x_cli_sample_bus(W218xState *s, W218xBusSample *sample);
void w218x_cli_init(W218xState *s);

void w218x_i2c_write_control(W218xState *s, uint32_t value);
void w218x_i2c_write_data(W218xState *s, uint8_t value);
uint8_t w218x_i2c_read_data(W218xState *s);
uint32_t w218x_i2c_read_pad(W218xState *s);
void w218x_i2c_update(W218xState *s);
void w218x_i2c_reset(W218xState *s);
void w218x_i2c_init(W218xState *s);

uint32_t w218x_gpio_read(W218xState *s, enum W218xGpioGroup group);
/* The input of GPIO@gpio without the signals of a running scan. */
bool w218x_gpio_get_input(W218xState *s, uint32_t gpio);
int w218x_gpio_get_waveform_level(PinLevelSource *source, const char *line, int n, int64_t now_ns);
void w218x_gpio_update(W218xState *s);
void w218x_gpio_init(W218xState *s);

/* The window of the SD core in the chip memory; w218x_get_memory() must have refused the address. */
bool w218x_sd_has_address(W218xState *s, uint32_t address);
uint32_t w218x_sd_read(W218xState *s, uint32_t address);
void w218x_sd_write(W218xState *s, uint32_t address, uint32_t value, uint32_t size);
uint32_t w218x_sd_read_status(W218xState *s);
void w218x_sd_write_status(W218xState *s, uint32_t value);
/* Applies the pulls of the pins. */
void w218x_sd_update_pins(W218xState *s);
void w218x_sd_update_clock(W218xState *s);
/* Sets SD_INT while the core has an unmasked event. */
void w218x_sd_update_interrupt(W218xState *s);
void w218x_sd_reset_core(W218xState *s);
void w218x_sd_reset(W218xState *s);
void w218x_sd_power_on(W218xState *s);
void w218x_sd_init(W218xState *s);
void w218x_sd_realize(W218xState *s);
void w218x_sd_unrealize(W218xState *s);

/* Brings the audio ports to the current guest time; must precede every change of their settings and clocks. */
void w218x_audio_sync(W218xState *s);
/* Applies a change of the port enables, the reset, the formats, the routes or the clocks. */
void w218x_audio_update(W218xState *s);
/* Receives @count frames of two slots with @slot_bits each that ended at @time, one every @frame_time. */
void w218x_audio_receive(
    W218xState *s,
    const uint64_t *frames,
    uint32_t count,
    uint64_t time,
    uint64_t frame_time,
    uint32_t slot_bits
);
void w218x_audio_receive_ssi(W218xState *s, uint32_t word, uint64_t time, uint64_t word_time);
/* Makes @count frames that start at @time; an idle transmitter sends zeros. */
void w218x_audio_transmit(
    W218xState *s,
    uint64_t *frames,
    uint32_t count,
    uint64_t time,
    uint64_t frame_time,
    uint32_t slot_bits
);
/* The word that the transmitter sends at @time, 0 without one. */
uint32_t w218x_audio_take_word(W218xState *s, uint64_t time);
bool w218x_audio_is_ssi_enabled(W218xState *s);
/* The sample rates of the ports on the clock of the chip, 0 without that clock. */
uint32_t w218x_audio_get_receive_hz(W218xState *s);
uint32_t w218x_audio_get_transmit_hz(W218xState *s);
uint32_t w218x_audio_read(W218xState *s, uint32_t offset);
void w218x_audio_write(W218xState *s, uint32_t offset, uint32_t value);
void w218x_audio_reset(W218xState *s);
void w218x_audio_init(W218xState *s);

void w218x_audio_route_apply(W218xState *s);
/* Applies a change of the ports to the formats and clocks of the lines. */
void w218x_audio_route_update(W218xState *s);
/* The transmitter runs on the clock of the port that takes its words. */
bool w218x_audio_route_is_transmitter_external(W218xState *s);
bool w218x_audio_route_has_receiver_clock(W218xState *s);
bool w218x_audio_route_is_receiver_external(W218xState *s);
bool w218x_audio_route_plays_transmitter(W218xState *s);
bool w218x_audio_route_feeds_receiver(W218xState *s);
/* The receiver takes the data of the transmitter without its clock. */
bool w218x_audio_route_samples_transmitter(W218xState *s);
/* Applies the format of the receive route to a frame of its source. */
uint64_t w218x_audio_route_align_received(W218xState *s, uint64_t frame, uint32_t slot_bits);
/* The frames from @time on that the receiver takes on the clock of the chip. */
void w218x_audio_route_receive(
    W218xState *s,
    uint64_t *frames,
    uint32_t count,
    uint64_t time,
    uint64_t frame_time,
    uint32_t slot_bits
);
/* The words that the SSI receiver samples on the clock of the chip. */
void w218x_audio_route_receive_ssi(W218xState *s, uint32_t *words, uint32_t count);
/* Sends @count frames that ended at @time on the clock of the transmitter. */
void w218x_audio_route_send(
    W218xState *s,
    const uint64_t *frames,
    uint32_t count,
    uint64_t time,
    uint64_t frame_time,
    uint32_t slot_bits
);
uint32_t w218x_audio_route_get_ssi_frame_bits(W218xState *s);
/* Sends the @word of the SSI frame that ended at @time on the clock of the transmitter. */
void w218x_audio_route_send_ssi(W218xState *s, uint32_t word, uint64_t time, uint64_t frame_time);
void w218x_audio_route_reset(W218xState *s);
void w218x_audio_route_init(W218xState *s);
void w218x_audio_route_class_init(ObjectClass *klass);

void w218x_lcd_pads_init(W218xState *s);
void w218x_lcd_pads_update(W218xState *s);
uint32_t w218x_lcd_pads_read(W218xState *s);
void w218x_lcd_pads_send(W218xState *s, bool is_command, const uint32_t *bytes, size_t count);
bool w218x_lcd_is_bypassed(W218xState *s);
uint32_t w218x_lcd_bypass_transfer(SSITarget *target, uint32_t data);
void w218x_lcd_bypass_transfer_block(SSITarget *target, const uint32_t *tx, uint32_t *rx, size_t count);

#endif
