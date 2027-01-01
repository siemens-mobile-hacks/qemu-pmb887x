/* SPDX-License-Identifier: GPL-2.0-or-later */
#include "qemu/osdep.h"
#include <zlib.h>
#include "qemu/timer.h"

#include "firmware-jpeg.h"
#include "firmware-player.h"
#include "firmware-synth.h"
#include "firmware-voice.h"
#include "firmware.h"
#include "tone.h"

#define ADSP_START_DELAY_NS (100 * SCALE_US)
#define ADSP_COMMAND_DELAY_NS (20 * SCALE_US)
#define ADSP_COMMAND_PARAMS 7
/* In the first parameter of ADSP_COMMAND_CONFIGURE_CODEC. */
#define ADSP_CODEC_STEREO BIT(13)

enum AdspCommand {
    ADSP_COMMAND_NONE = 0x0000,
    ADSP_COMMAND_RESTART = 0x0002,
    ADSP_COMMAND_STOP_VOCODER = 0x0007,
    ADSP_COMMAND_START_VOCODER = 0x0100,
    ADSP_COMMAND_SET_VOCODER_TIMING = 0x0101,
    ADSP_COMMAND_CONFIGURE_CODEC = 0x0301,
    ADSP_COMMAND_PLAY_TONE = 0x0302,
    ADSP_COMMAND_RESET_STREAMS = 0x0308,
};

enum AdspFirmwareState {
    ADSP_FIRMWARE_STOPPED,
    ADSP_FIRMWARE_STARTING,
    ADSP_FIRMWARE_RUNNING,
};

enum AdspProgramType {
    ADSP_PROGRAM_VOICE,
    ADSP_PROGRAM_SYNTH,
    ADSP_PROGRAM_PLAYER,
    ADSP_PROGRAM_JPEG_DECODER,
};

typedef struct AdspProgram AdspProgram;

/*
 * A known program: the checksum of its largest segment and the cells of the shared memory it uses. The JPEG decoder has
 * no state cell, only the synthesizers have @synth and only the players have @player. A synthesizer restarts a PCM
 * channel by its restart cell, which the ARM sets after ADSP_COMMAND_RESET_STREAMS.
 */
struct AdspProgram {
    const char *name;
    enum AdspProgramType type;
    uint32_t segment_addr;
    uint32_t segment_size;
    uint32_t segment_crc;
    uint32_t state_cell;
    uint32_t command_cell;
    AdspSynthCells synth;
    AdspPlayerCells player;
};

struct AdspFirmware {
    QcomAdsp *dsp;
    QEMUTimer *timer;
    AdspVoice *voice;
    AdspSynth *synth;
    AdspPlayer *player;
    AdspJpegDecoder *jpeg_decoder;
    const AdspProgram *program;
    enum AdspFirmwareState state;
    bool is_command_pending;
};

static const AdspProgram ADSP_PROGRAMS[] = {
    { "00", ADSP_PROGRAM_VOICE, 0x802BB0, 0x2450, 0x868845FC, 0x08CE, 0x20005E },
    { "01", ADSP_PROGRAM_VOICE, 0x800400, 0x1830, 0x31F93EBA, 0x08CE, 0x20005E },
    { "01", ADSP_PROGRAM_VOICE, 0x800400, 0x1828, 0x393A112D, 0x08CE, 0x20005E },
    { "03", ADSP_PROGRAM_VOICE, 0x803088, 0x1F40, 0xC6466660, 0x08CE, 0x20005E },
    { "05", ADSP_PROGRAM_VOICE, 0x802A28, 0x2598, 0x69DADBB0, 0x08CE, 0x20005E },
    { "07", ADSP_PROGRAM_VOICE, 0x802A28, 0x2408, 0x090C361D, 0x08CE, 0x20005E },
    { "09", ADSP_PROGRAM_VOICE, 0x800400, 0x2828, 0x0B2D6D48, 0x08CE, 0x20005E },
    { "0A", ADSP_PROGRAM_VOICE, 0x800400, 0x2828, 0xE8C64FF5, 0x08CE, 0x20005E },
    { "0B", ADSP_PROGRAM_VOICE, 0x801DC8, 0x3238, 0x7ED61CD1, 0x08CE, 0x20005E },
    {
        "0C", ADSP_PROGRAM_SYNTH, 0x800200, 0x3948, 0x5DF5EC7C, 0x7B72, 0x206D5A,
        .synth = {
            .packet_cell = 0x206842,
            .midi_volume_cell = 0x2012AE,
            .output_volume_cell = 0x2012B2,
            .output_pan_cell = 0x7B6C,
            .bank = {
                .address_cell = 0x400FDC,
                .size = 0xC0000,
                .mode_cell = 0x5D6C,
                .voice_table = 0x200914,
                .hp_program_table = 0x20040C,
                .hp_regions = 0xB8F74,
                .hp_drums = 0xBC734,
                .hp_waves = 0xBE754,
                .hp_sample_bytes = 2,
                .hp_rate_hz = 32000,
                .effects = 0x7F4D8,
                .hq_program_table = 0x20020C,
                .hq_layer_table = 0x20030C,
                .hq_regions = 0x793D8,
                .hq_waves = 0x821D8,
                .hq_smaf_volumes = 0x82F48,
                .has_one_shot_drums = true,
                .smaf_cell = 0x2012B8,
                .dls_drums_cell = 0x400FC8,
                .dls_programs_cell = 0x400FC4,
                .dls_waves_cell = 0x400FC0,
                .smaf_drums_cell = 0x400FB0,
                .smaf_programs_cell = 0x400FB4,
                .smaf_waves_cell = 0x400FBC,
            },
            .sampler = {
                .channel_addrs = { 0x203080, 0x203150, 0x203220, 0x2032F0 },
                .settings_addr = 0x20126C,
                .mode_cell = 0x206E06,
                .volume_cell = 0x2012B0,
                .request_flag_cell = 0x206D6E,
                .interrupt_reason_cell = 0x5D4A,
            },
        },
    },
    {
        "0C", ADSP_PROGRAM_SYNTH, 0x800400, 0x37F0, 0xFBE2D3EA, 0x7B80, 0x206DBA,
        .synth = {
            .packet_cell = 0x2068A2,
            .midi_volume_cell = 0x2012D6,
            .output_volume_cell = 0x2012DA,
            .output_pan_cell = 0x7B7C,
            .bank = {
                .address_cell = 0x401004,
                .size = 0xC0000,
                .mode_cell = 0x5D70,
                .voice_table = 0x200914,
                .hp_program_table = 0x20040C,
                .hp_regions = 0xB9154,
                .hp_drums = 0xBC914,
                .hp_waves = 0xBE934,
                .hp_sample_bytes = 2,
                .hp_rate_hz = 32000,
                .effects = 0x7F6B8,
                .hq_program_table = 0x20020C,
                .hq_layer_table = 0x20030C,
                .hq_regions = 0x795B8,
                .hq_waves = 0x823B8,
                .hq_smaf_volumes = 0x83128,
                .has_one_shot_drums = true,
                .smaf_cell = 0x2012E0,
                .dls_drums_cell = 0x400FF0,
                .dls_programs_cell = 0x400FEC,
                .dls_waves_cell = 0x400FE8,
                .smaf_drums_cell = 0x400FD8,
                .smaf_programs_cell = 0x400FDC,
                .smaf_waves_cell = 0x400FE4,
            },
            .sampler = {
                .channel_addrs = { 0x203048, 0x203118, 0x2031E8, 0x2032B8 },
                .settings_addr = 0x201294,
                .mode_cell = 0x206E66,
                .volume_cell = 0x2012D8,
                .request_flag_cell = 0x206DCE,
                .interrupt_reason_cell = 0x5D4E,
            },
        },
    },
    {
        "0D", ADSP_PROGRAM_PLAYER, 0x800400, 0x2250, 0x6E3AED4D, 0x6CB0, 0x206DD6,
        .player = {
            .codec = ADSP_CODEC_MP3,
            .buffer_addr = 0x205C50,
            .buffer_words = 0x068C,
            .buffer_words_cell = 0x206E24,
            .write_position_cell = 0x206E22,
            .request_threshold_cell = 0x6CB2,
            .request_words_cell = 0x6CB4,
            .request_flag_cell = 0x6834,
            .pause_cell = 0x2CBC,
            .drained_flag_cell = 0x683A,
            .error_cell = 0x2CB8,
            .stream_volume_cell = 0x6CA8,
            .output_volume_cell = 0x6CAC,
            .output_pan_cell = 0x6CAA,
            .time_flag_cell = 0x206F8A,
            .time_period_cell = 0x403FDC,
            .time_samples_cell = 0x403FD8,
            .time_samples_high_cell = 0x206F88,
        },
    },
    {
        "0E", ADSP_PROGRAM_PLAYER, 0x800000, 0x1600, 0xF69C74CE, 0x6DFE, 0x206F08,
        .player = {
            .codec = ADSP_CODEC_AAC,
            .buffer_addr = 0x205CC8,
            .buffer_words = 0x060A,
            .buffer_words_cell = 0x206F30,
            .write_position_cell = 0x206F2E,
            .request_threshold_cell = 0x6DE8,
            .request_words_cell = 0x6DEA,
            .request_flag_cell = 0x6F24,
            .reset_flag_cell = 0x6F40,
            .pause_cell = 0x16D0,
            .drained_flag_cell = 0x6F2A,
            .error_cell = 0x56D4,
            .stream_volume_cell = 0x204BBA,
            .output_volume_cell = 0x6DF2,
            .output_pan_cell = 0x204BBC,
            .time_flag_cell = 0x204B52,
            .time_period_cell = 0x403CF4,
            .time_samples_cell = 0x403CF0,
            .time_samples_high_cell = 0x204B50,
            .aac_format_cell = 0x16D2,
            .aac_rate_index_cell = 0x56E0,
            .aac_object_type_cell = 0x202BD4,
            .aac_channels_cell = 0x202BD6,
            .aac_resilient_sections_cell = 0x202BD8,
            .aac_resilient_scalefactors_cell = 0x202BDA,
            .aac_resilient_spectrum_cell = 0x202BDC,
            .has_aac_upsampling = true,
        },
    },
    {
        "0F", ADSP_PROGRAM_PLAYER, 0x800400, 0x0D48, 0x925F4E09, 0x7DFC, 0x207EC8,
        .player = {
            .codec = ADSP_CODEC_AAC,
            .buffer_addr = 0x206CC8,
            .buffer_words = 0x060A,
            .buffer_words_cell = 0x207EE0,
            .write_position_cell = 0x207EDE,
            .request_threshold_cell = 0x7DE4,
            .request_words_cell = 0x7DE6,
            .request_flag_cell = 0x7EF6,
            .reset_flag_cell = 0x7F12,
            .pause_cell = 0x38EC,
            .drained_flag_cell = 0x7EFC,
            .error_cell = 0x78F0,
            .stream_volume_cell = 0x205BBA,
            .output_volume_cell = 0x7DF0,
            .output_pan_cell = 0x205BBC,
            .time_flag_cell = 0x205B52,
            .time_period_cell = 0x407CF4,
            .time_samples_cell = 0x407CF0,
            .time_samples_high_cell = 0x205B50,
            .aac_format_cell = 0x38EE,
            .aac_rate_index_cell = 0x78FC,
            .aac_object_type_cell = 0x2053C8,
            .aac_channels_cell = 0x2053CA,
            .aac_resilient_sections_cell = 0x2053CC,
            .aac_resilient_scalefactors_cell = 0x2053CE,
            .aac_resilient_spectrum_cell = 0x2053D0,
            .has_aac_upsampling = true,
        },
    },
    {
        "0F", ADSP_PROGRAM_PLAYER, 0x800400, 0x0D40, 0xB5C9FA8F, 0x7DFC, 0x207EC8,
        .player = {
            .codec = ADSP_CODEC_AAC,
            .buffer_addr = 0x206CC8,
            .buffer_words = 0x060A,
            .buffer_words_cell = 0x207EE0,
            .write_position_cell = 0x207EDE,
            .request_threshold_cell = 0x7DE4,
            .request_words_cell = 0x7DE6,
            .request_flag_cell = 0x7EF6,
            .reset_flag_cell = 0x7F12,
            .pause_cell = 0x38EC,
            .drained_flag_cell = 0x7EFC,
            .error_cell = 0x7910,
            .stream_volume_cell = 0x205BBA,
            .output_volume_cell = 0x7DF0,
            .output_pan_cell = 0x205BBC,
            .time_flag_cell = 0x205B52,
            .time_period_cell = 0x407CF4,
            .time_samples_cell = 0x407CF0,
            .time_samples_high_cell = 0x205B50,
            .aac_format_cell = 0x38EE,
            .aac_rate_index_cell = 0x791C,
            .aac_object_type_cell = 0x2053C8,
            .aac_channels_cell = 0x2053CA,
            .aac_resilient_sections_cell = 0x2053CC,
            .aac_resilient_scalefactors_cell = 0x2053CE,
            .aac_resilient_spectrum_cell = 0x2053D0,
            .has_aac_upsampling = true,
        },
    },
    { "10", ADSP_PROGRAM_PLAYER, 0x801A40, 0x1790, 0xCDA24AA3, 0x5CCA, 0x204D88 },
    { "12", ADSP_PROGRAM_JPEG_DECODER, 0x800400, 0x0BA8, 0x6018087D, 0, 0x200000 },
    {
        "1B", ADSP_PROGRAM_PLAYER, 0x801EE8, 0x2F80, 0x2FE8CFC6, 0x6282, 0x2045C2,
        .player = {
            .codec = ADSP_CODEC_AAC,
            .buffer_addr = 0x202800,
            .buffer_words = 0x0602,
            .buffer_words_cell = 0x204602,
            .write_position_cell = 0x204600,
            .request_threshold_cell = 0x627A,
            .request_words_cell = 0x627C,
            .request_flag_cell = 0x61B8,
            .reset_flag_cell = 0x61E8,
            .pause_cell = 0x6274,
            .drained_flag_cell = 0x61BE,
            .error_cell = 0x6198,
            .stream_volume_cell = 0x627E,
            .output_pan_cell = 0x6280,
            .time_flag_cell = 0x20464A,
            .time_period_cell = 0x403B7C,
            .time_samples_cell = 0x403B78,
            .time_samples_high_cell = 0x204648,
            .aac_format_cell = 0x6276,
            .aac_rate_index_cell = 0x61A6,
        },
    },
    {
        "1C", ADSP_PROGRAM_PLAYER, 0x801EE8, 0x2AA8, 0xAA2604C9, 0x6348, 0x202804,
        .player = {
            .codec = ADSP_CODEC_MP3,
            .buffer_addr = 0x200000,
            .buffer_words = 0x068C,
            .buffer_words_cell = 0x20281C,
            .write_position_cell = 0x20281A,
            .request_threshold_cell = 0x6338,
            .request_words_cell = 0x633A,
            .request_flag_cell = 0x5E18,
            .reset_flag_cell = 0x5E74,
            .pause_cell = 0x633C,
            .drained_flag_cell = 0x5E40,
            .error_cell = 0x5E3C,
            .stream_volume_cell = 0x6344,
            .output_pan_cell = 0x6346,
        },
    },
    {
        "21", ADSP_PROGRAM_PLAYER, 0x800F50, 0x0EB8, 0xBADF9ACE, 0x6DFE, 0x206EC8,
        .player = {
            .codec = ADSP_CODEC_AAC,
            .buffer_addr = 0x205CC8,
            .buffer_words = 0x060A,
            .buffer_words_cell = 0x206EE0,
            .write_position_cell = 0x206EDE,
            .request_threshold_cell = 0x6DE8,
            .request_words_cell = 0x6DEA,
            .request_flag_cell = 0x6EF6,
            .reset_flag_cell = 0x6F12,
            .pause_cell = 0x16D0,
            .drained_flag_cell = 0x6EFC,
            .error_cell = 0x56D4,
            .stream_volume_cell = 0x204BBA,
            .output_volume_cell = 0x6DF2,
            .output_pan_cell = 0x6DF4,
            .time_flag_cell = 0x204B52,
            .time_period_cell = 0x403CF4,
            .time_samples_cell = 0x403CF0,
            .time_samples_high_cell = 0x204B50,
            .aac_format_cell = 0x16D2,
            .aac_rate_index_cell = 0x56E0,
            .has_aac_upsampling = true,
        },
    },
    {
        "25", ADSP_PROGRAM_SYNTH, 0x800400, 0x1AC0, 0xA3E9A0AC, 0x058E, 0x201E3C,
        .synth = {
            .packet_cell = 0x201AC2,
            .midi_volume_cell = 0x201E66,
            .output_volume_cell = 0x20076A,
            .output_pan_cell = 0x057A,
            .bank = {
                .address_cell = 0x401080,
                .size = 0x9A00,
                .hp_voices = 20,
                .hp_program_table = 0x200200,
                .hp_regions = 0x5584,
                .hp_drums = 0x70A4,
                .hp_waves = 0x9384,
                .hp_sample_bytes = 1,
                .hp_rate_hz = 24000,
                .effects = 0x7A84,
                .game_drums = 0x7684,
            },
            .sampler = {
                .channel_addrs = { 0x201BFA, 0x201CA2, 0x201D14, 0x201D86 },
                .settings_addr = 0x200704,
                .mode_cell = 0x201E50,
                .volume_cell = 0x201E68,
                .request_flag_cell = 0x201E52,
                .interrupt_reason_cell = 0x3860,
                .has_only_ima_adpcm = true,
            },
        },
    },
    {
        "26", ADSP_PROGRAM_PLAYER, 0x800400, 0x2508, 0xF4D7BF4C, 0x6DFE, 0x206EC8,
        .player = {
            .codec = ADSP_CODEC_AAC,
            .buffer_addr = 0x205CC8,
            .buffer_words = 0x060A,
            .buffer_words_cell = 0x206EE0,
            .write_position_cell = 0x206EDE,
            .request_threshold_cell = 0x6DE8,
            .request_words_cell = 0x6DEA,
            .request_flag_cell = 0x6EF6,
            .reset_flag_cell = 0x6F12,
            .pause_cell = 0x16D0,
            .drained_flag_cell = 0x6EFC,
            .error_cell = 0x56D4,
            .stream_volume_cell = 0x204BBA,
            .output_volume_cell = 0x6DF2,
            .output_pan_cell = 0x204BBC,
            .time_flag_cell = 0x204B52,
            .time_period_cell = 0x403CF4,
            .time_samples_cell = 0x403CF0,
            .time_samples_high_cell = 0x204B50,
            .aac_format_cell = 0x16D2,
            .aac_rate_index_cell = 0x56E0,
            .aac_object_type_cell = 0x202BD4,
            .aac_channels_cell = 0x202BD6,
            .aac_resilient_sections_cell = 0x202BD8,
            .aac_resilient_scalefactors_cell = 0x202BDA,
            .aac_resilient_spectrum_cell = 0x202BDC,
            .has_aac_upsampling = true,
        },
    },
};

static const AdspProgram *firmware_find_program(AdspFirmware *fw) {
    for (size_t i = 0; i < ARRAY_SIZE(ADSP_PROGRAMS); i++) {
        const AdspProgram *program = &ADSP_PROGRAMS[i];
        const void *segment = adsp_get_memory(fw->dsp, program->segment_addr, program->segment_size);

        if (crc32(0, segment, program->segment_size) == program->segment_crc)
            return program;
    }
    return NULL;
}

static void firmware_schedule(AdspFirmware *fw) {
    int64_t now = qemu_clock_get_ns(QEMU_CLOCK_VIRTUAL);

    if (timer_pending(fw->timer))
        return;
    if (fw->state == ADSP_FIRMWARE_STARTING) {
        timer_mod_ns(fw->timer, now + ADSP_START_DELAY_NS);
    } else if (fw->state == ADSP_FIRMWARE_RUNNING && fw->is_command_pending) {
        timer_mod_ns(fw->timer, now + ADSP_COMMAND_DELAY_NS);
    }
}

static void firmware_set_state(AdspFirmware *fw, enum AdspState state) {
    adsp_write16(fw->dsp, fw->program->state_cell, state);
}

static void firmware_run_program(AdspFirmware *fw) {
    fw->program = firmware_find_program(fw);
    if (!fw->program) {
        DEBUG_UNIMP(&fw->dsp->dbg, "unknown program, the DSP does not answer\n");
        fw->state = ADSP_FIRMWARE_STOPPED;
        return;
    }

    DEBUG_LOG(&fw->dsp->dbg, "program %s\n", fw->program->name);
    if (fw->program->type == ADSP_PROGRAM_PLAYER && fw->program->player.codec == ADSP_CODEC_NONE)
        DEBUG_UNIMP(&fw->dsp->dbg, "program %s only accepts its commands\n", fw->program->name);
    fw->state = ADSP_FIRMWARE_RUNNING;
    adsp_write16(fw->dsp, fw->program->command_cell, ADSP_COMMAND_NONE);
    if (fw->program->type == ADSP_PROGRAM_JPEG_DECODER) {
        adsp_jpeg_decoder_start(fw->jpeg_decoder);
        return;
    }
    if (fw->program->type == ADSP_PROGRAM_SYNTH) {
        adsp_synth_configure(fw->synth, &fw->program->synth);
    } else if (fw->program->type == ADSP_PROGRAM_PLAYER) {
        adsp_player_configure(fw->player, &fw->program->player, fw->program->state_cell);
    }
    firmware_set_state(fw, ADSP_STATE_INIT);
}

/* A running program takes a new format of the codec and keeps its state. */
static void firmware_configure_codec(AdspFirmware *fw, const uint16_t *params) {
    uint32_t output_channels = (params[0] & ADSP_CODEC_STEREO) ? ADSP_MAX_CHANNELS : 1;

    if (fw->program->type == ADSP_PROGRAM_VOICE) {
        if (!adsp_voice_is_running(fw->voice)) {
            adsp_voice_start(fw->voice);
            firmware_set_state(fw, ADSP_STATE_STANDBY);
        }
        return;
    }
    if (fw->program->type == ADSP_PROGRAM_SYNTH) {
        adsp_synth_start(fw->synth, output_channels);
    } else if (fw->program->player.codec != ADSP_CODEC_NONE) {
        adsp_player_start(fw->player, output_channels);
    }
    firmware_set_state(fw, ADSP_STATE_IDLE);
}

static void firmware_execute_voice_command(AdspFirmware *fw, uint16_t command, const uint16_t *params) {
    switch (command) {
        case ADSP_COMMAND_STOP_VOCODER:
            adsp_voice_stop_vocoder(fw->voice);
            firmware_set_state(fw, ADSP_STATE_STANDBY);
            break;
        case ADSP_COMMAND_START_VOCODER:
            adsp_voice_start_vocoder(fw->voice, params);
            break;
        case ADSP_COMMAND_SET_VOCODER_TIMING:
            adsp_voice_set_timing(fw->voice, params);
            firmware_set_state(fw, ADSP_STATE_VOCODER);
            break;
        case ADSP_COMMAND_PLAY_TONE:
            adsp_voice_play_tone(fw->voice, params);
            break;
        default:
            DEBUG_UNIMP(&fw->dsp->dbg, "command %04X\n", command);
            break;
    }
}

static void firmware_execute_command(AdspFirmware *fw) {
    uint32_t params_cell = fw->program->command_cell + sizeof(uint16_t);
    uint16_t command = adsp_read16(fw->dsp, fw->program->command_cell);
    uint16_t params[ADSP_COMMAND_PARAMS];

    fw->is_command_pending = false;
    for (size_t i = 0; i < ARRAY_SIZE(params); i++)
        params[i] = adsp_read16(fw->dsp, params_cell + i * sizeof(uint16_t));
    DEBUG_LOG(&fw->dsp->dbg, "command %04X: %04X %04X %04X %04X %04X %04X %04X\n",
        command, params[0], params[1], params[2], params[3], params[4], params[5], params[6]);

    if (fw->program->type == ADSP_PROGRAM_JPEG_DECODER) {
        adsp_jpeg_decoder_execute_command(fw->jpeg_decoder, command, params);
    } else if (command == ADSP_COMMAND_RESTART) {
        adsp_voice_stop_vocoder(fw->voice);
        adsp_voice_stop(fw->voice);
        adsp_synth_stop(fw->synth);
        adsp_player_stop(fw->player);
        if (fw->program->type == ADSP_PROGRAM_PLAYER)
            adsp_player_configure(fw->player, &fw->program->player, fw->program->state_cell);
        firmware_set_state(fw, ADSP_STATE_INIT);
    } else if (command == ADSP_COMMAND_CONFIGURE_CODEC) {
        firmware_configure_codec(fw, params);
    } else if (fw->program->type == ADSP_PROGRAM_VOICE) {
        firmware_execute_voice_command(fw, command, params);
    } else if (command != ADSP_COMMAND_RESET_STREAMS) {
        DEBUG_UNIMP(&fw->dsp->dbg, "command %04X of program %s\n", command, fw->program->name);
    } else if (fw->program->type == ADSP_PROGRAM_PLAYER && fw->program->player.codec != ADSP_CODEC_NONE) {
        adsp_player_reset(fw->player);
    }
    adsp_write16(fw->dsp, fw->program->command_cell, ADSP_COMMAND_NONE);
}

static void firmware_handle_timer(void *opaque) {
    AdspFirmware *fw = opaque;

    if (fw->state == ADSP_FIRMWARE_STARTING) {
        firmware_run_program(fw);
    } else {
        firmware_execute_command(fw);
    }
    firmware_schedule(fw);
}

AdspFirmware *adsp_firmware_new(QcomAdsp *dsp) {
    AdspFirmware *fw = g_new0(AdspFirmware, 1);

    fw->dsp = dsp;
    fw->voice = adsp_voice_new(dsp);
    fw->synth = adsp_synth_new(dsp);
    fw->player = adsp_player_new(dsp);
    fw->jpeg_decoder = adsp_jpeg_decoder_new(dsp);
    fw->timer = timer_new_ns(QEMU_CLOCK_VIRTUAL, firmware_handle_timer, fw);
    return fw;
}

void adsp_firmware_free(AdspFirmware *fw) {
    timer_free(fw->timer);
    adsp_voice_free(fw->voice);
    adsp_synth_free(fw->synth);
    adsp_player_free(fw->player);
    adsp_jpeg_decoder_free(fw->jpeg_decoder);
    g_free(fw);
}

void adsp_firmware_stop(AdspFirmware *fw) {
    timer_del(fw->timer);
    adsp_voice_stop(fw->voice);
    adsp_synth_stop(fw->synth);
    adsp_player_stop(fw->player);
    adsp_jpeg_decoder_stop(fw->jpeg_decoder);
    fw->state = ADSP_FIRMWARE_STOPPED;
    fw->is_command_pending = false;
}

void adsp_firmware_start(AdspFirmware *fw) {
    fw->state = ADSP_FIRMWARE_STARTING;
    firmware_schedule(fw);
}

void adsp_firmware_pause(AdspFirmware *fw) {
    timer_del(fw->timer);
    adsp_voice_pause(fw->voice);
    adsp_synth_pause(fw->synth);
    adsp_player_pause(fw->player);
    adsp_jpeg_decoder_pause(fw->jpeg_decoder);
}

void adsp_firmware_resume(AdspFirmware *fw) {
    firmware_schedule(fw);
    adsp_voice_resume(fw->voice);
    adsp_synth_resume(fw->synth);
    adsp_player_resume(fw->player);
    adsp_jpeg_decoder_resume(fw->jpeg_decoder);
}

void adsp_firmware_handle_vfr(AdspFirmware *fw, int64_t vfr_ns) {
    adsp_voice_handle_vfr(fw->voice, vfr_ns);
}

void adsp_firmware_handle_command_interrupt(AdspFirmware *fw) {
    if (fw->state != ADSP_FIRMWARE_RUNNING)
        return;
    fw->is_command_pending = true;
    firmware_schedule(fw);
}
