/*
 * QEMU WAV audio driver
 *
 * Copyright (c) 2004-2005 Vassili Karpov (malc)
 *
 * Permission is hereby granted, free of charge, to any person obtaining a copy
 * of this software and associated documentation files (the "Software"), to deal
 * in the Software without restriction, including without limitation the rights
 * to use, copy, modify, merge, publish, distribute, sublicense, and/or sell
 * copies of the Software, and to permit persons to whom the Software is
 * furnished to do so, subject to the following conditions:
 *
 * The above copyright notice and this permission notice shall be included in
 * all copies or substantial portions of the Software.
 *
 * THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR
 * IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY,
 * FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. IN NO EVENT SHALL
 * THE AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER
 * LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING FROM,
 * OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS IN
 * THE SOFTWARE.
 */

#include "qemu/osdep.h"
#include "qemu/bswap.h"
#include "qemu/module.h"
#include "qemu/error-report.h"
#include "qemu/audio.h"
#include "qom/object.h"

#include "audio_int.h"

#define TYPE_AUDIO_WAV "audio-wav"
OBJECT_DECLARE_SIMPLE_TYPE(AudioWav, AUDIO_WAV)

struct AudioWav {
    AudioMixengBackend parent_obj;
};

typedef struct WAVVoiceOut {
    HWVoiceOut hw;
    FILE *f;
    RateCtl rate;
    int total_samples;
    bool burst_gap;
} WAVVoiceOut;

typedef struct WAVVoiceIn {
    HWVoiceIn hw;
    int fd;
    off_t data_offset;
    RateCtl rate;
} WAVVoiceIn;

static size_t wav_write_out(HWVoiceOut *hw, void *buf, size_t len)
{
    WAVVoiceOut *wav = (WAVVoiceOut *) hw;
    int64_t bytes;

    if (hw->draining_burst && hw->s->dev->u.wav.preserve_burst_gaps) {
        bytes = len;
        audio_rate_add_bytes(&wav->rate, bytes);
    } else {
        bytes = audio_rate_get_bytes(&wav->rate, &hw->info, len);
    }
    assert(bytes % hw->info.bytes_per_frame == 0);

    if (bytes && fwrite(buf, bytes, 1, wav->f) != 1) {
        error_report("wav: fwrite of %" PRId64 " bytes failed: %s",
                     bytes, strerror(errno));
    }

    if (bytes) {
        wav->burst_gap = false;
    }
    wav->total_samples += bytes / hw->info.bytes_per_frame;
    return bytes;
}

/* VICE code: Store number as little endian. */
static void le_store (uint8_t *buf, uint32_t val, int len)
{
    int i;
    for (i = 0; i < len; i++) {
        buf[i] = (uint8_t) (val & 0xff);
        val >>= 8;
    }
}

static int wav_init_out(HWVoiceOut *hw, struct audsettings *as)
{
    WAVVoiceOut *wav = (WAVVoiceOut *) hw;
    int bits16 = 0, stereo = 0;
    uint8_t hdr[] = {
        0x52, 0x49, 0x46, 0x46, 0x00, 0x00, 0x00, 0x00, 0x57, 0x41, 0x56,
        0x45, 0x66, 0x6d, 0x74, 0x20, 0x10, 0x00, 0x00, 0x00, 0x01, 0x00,
        0x02, 0x00, 0x44, 0xac, 0x00, 0x00, 0x10, 0xb1, 0x02, 0x00, 0x04,
        0x00, 0x10, 0x00, 0x64, 0x61, 0x74, 0x61, 0x00, 0x00, 0x00, 0x00
    };
    Audiodev *dev = hw->s->dev;
    AudiodevWavOptions *wopts = &dev->u.wav;
    struct audsettings wav_as = audiodev_to_audsettings(dev->u.wav.out);
    const char *wav_path = wopts->path ?: "qemu.wav";

    stereo = wav_as.nchannels == 2;
    switch (wav_as.fmt) {
    case AUDIO_FORMAT_S8:
    case AUDIO_FORMAT_U8:
        bits16 = 0;
        break;

    case AUDIO_FORMAT_S16:
    case AUDIO_FORMAT_U16:
        bits16 = 1;
        break;

    case AUDIO_FORMAT_S32:
    case AUDIO_FORMAT_U32:
        error_report("wav: WAVE files cannot handle 32-bit formats");
        return -1;

    case AUDIO_FORMAT_F32:
        error_report("wav: WAVE files cannot handle float formats");
        return -1;

    default:
        abort();
    }

    hdr[34] = bits16 ? 0x10 : 0x08;

    wav_as.big_endian = false;
    audio_pcm_init_info (&hw->info, &wav_as);

    hw->samples = 1024;
    le_store (hdr + 22, hw->info.nchannels, 2);
    le_store (hdr + 24, hw->info.freq, 4);
    le_store (hdr + 28, hw->info.freq << (bits16 + stereo), 4);
    le_store (hdr + 32, 1 << (bits16 + stereo), 2);

    wav->f = fopen(wav_path, "wb");
    if (!wav->f) {
        error_report("wav: failed to open wave file '%s': %s",
                     wav_path, strerror(errno));
        return -1;
    }

    if (fwrite (hdr, sizeof (hdr), 1, wav->f) != 1) {
        error_report("wav: failed to write header: %s", strerror(errno));
        return -1;
    }

    audio_rate_start(&wav->rate);
    return 0;
}

static void wav_fini_out (HWVoiceOut *hw)
{
    WAVVoiceOut *wav = (WAVVoiceOut *) hw;
    uint8_t rlen[4];
    uint8_t dlen[4];
    uint32_t datalen = wav->total_samples * hw->info.bytes_per_frame;
    uint32_t rifflen = datalen + 36;

    if (!wav->f) {
        return;
    }

    le_store (rlen, rifflen, 4);
    le_store (dlen, datalen, 4);

    if (fseek (wav->f, 4, SEEK_SET)) {
        error_report("wav: fseek to rlen failed: %s", strerror(errno));
        goto doclose;
    }
    if (fwrite (rlen, 4, 1, wav->f) != 1) {
        error_report("wav: failed to write rlen: %s", strerror(errno));
        goto doclose;
    }
    if (fseek (wav->f, 32, SEEK_CUR)) {
        error_report("wav: fseek to dlen failed: %s", strerror(errno));
        goto doclose;
    }
    if (fwrite (dlen, 4, 1, wav->f) != 1) {
        error_report("wav: failed to write dlen: %s", strerror(errno));
        goto doclose;
    }

 doclose:
    if (fclose (wav->f))  {
        error_report("wav: fclose failed: %s", strerror(errno));
    }
    wav->f = NULL;
}

static void wav_enable_out(HWVoiceOut *hw, bool enable)
{
    WAVVoiceOut *wav = (WAVVoiceOut *) hw;

    if (wav->burst_gap) {
        uint16_t silence[2048];
        size_t stride = hw->info.bytes_per_frame;
        size_t frames = audio_rate_peek_bytes(&wav->rate, &hw->info) / stride;

        audio_pcm_info_clear_buf(&hw->info, silence, sizeof(silence) / stride);
        while (frames) {
            size_t n = MIN(frames, sizeof(silence) / stride);
            if (fwrite(silence, stride, n, wav->f) != n) {
                error_report("wav: writing silence failed: %s", strerror(errno));
                break;
            }
            wav->total_samples += n;
            frames -= n;
        }
    }
    if (enable || wav->burst_gap) {
        audio_rate_start(&wav->rate);
    }
}

static void wav_flush_burst(HWVoiceOut *hw)
{
    WAVVoiceOut *wav = (WAVVoiceOut *)hw;

    if (hw->s->dev->u.wav.preserve_burst_gaps) {
        audio_generic_run_buffer_out(hw);
        wav->burst_gap = true;
    }
}

static size_t wav_start_burst(HWVoiceOut *hw)
{
    WAVVoiceOut *wav = (WAVVoiceOut *)hw;

    if (wav->burst_gap) {
        wav_enable_out(hw, true);
        return 0;
    }
    if (!hw->burst_pending || !hw->s->dev->u.wav.preserve_burst_gaps) {
        return 0;
    }

    size_t elapsed = audio_rate_peek_bytes(&wav->rate, &hw->info);
    if (elapsed <= hw->pending_emul) {
        return 0;
    }
    return (elapsed - hw->pending_emul) / hw->info.bytes_per_frame;
}

static bool wav_read_exact(int fd, void *buf, size_t len)
{
    return read(fd, buf, len) == (ssize_t) len;
}

static off_t wav_read_header(int fd, struct audsettings *as)
{
    uint8_t riff[12];
    bool have_format = false;

    if (!wav_read_exact(fd, riff, sizeof(riff)) ||
        memcmp(riff, "RIFF", 4) || memcmp(riff + 8, "WAVE", 4)) {
        return -1;
    }
    for (;;) {
        uint8_t chunk[8];
        uint8_t format[16];
        uint32_t size;
        uint32_t freq;
        uint16_t channels;

        if (!wav_read_exact(fd, chunk, sizeof(chunk))) {
            return -1;
        }
        size = ldl_le_p(chunk + 4);
        if (!memcmp(chunk, "data", 4)) {
            return have_format ? lseek(fd, 0, SEEK_CUR) : -1;
        }
        if (memcmp(chunk, "fmt ", 4)) {
            if (lseek(fd, (off_t) size + (size & 1), SEEK_CUR) < 0) {
                return -1;
            }
            continue;
        }
        if (size < sizeof(format) ||
            !wav_read_exact(fd, format, sizeof(format)) ||
            lduw_le_p(format) != 1 || lduw_le_p(format + 14) != 16) {
            return -1;
        }
        channels = lduw_le_p(format + 2);
        freq = ldl_le_p(format + 4);
        if (channels < 1 || channels > 2 || freq < 1 || freq > INT_MAX) {
            return -1;
        }
        *as = (struct audsettings) {
            .freq = freq,
            .nchannels = channels,
            .fmt = AUDIO_FORMAT_S16,
        };
        have_format = true;
        if (lseek(fd, size - sizeof(format) + (size & 1), SEEK_CUR) < 0) {
            return -1;
        }
    }
}

static int wav_init_in(HWVoiceIn *hw, struct audsettings *as)
{
    WAVVoiceIn *wav = (WAVVoiceIn *) hw;
    AudiodevWavOptions *wopts = &hw->s->dev->u.wav;
    struct audsettings wav_as = audiodev_to_audsettings(wopts->in);

    wav->fd = -1;
    if (wopts->in_path) {
        wav->fd = qemu_open_old(wopts->in_path, O_RDONLY | O_BINARY);
        if (wav->fd < 0) {
            error_report("wav: failed to open capture input '%s': %s",
                         wopts->in_path, strerror(errno));
            return -1;
        }
        wav->data_offset = wav_read_header(wav->fd, &wav_as);
        if (wav->data_offset < 0) {
            error_report("wav: capture input '%s' is not mono or stereo 16-bit PCM WAV",
                         wopts->in_path);
            close(wav->fd);
            wav->fd = -1;
            return -1;
        }
    }
    wav_as.big_endian = false;
    audio_pcm_init_info(&hw->info, &wav_as);
    hw->samples = 1024;
    audio_rate_start(&wav->rate);
    return 0;
}

static void wav_fini_in(HWVoiceIn *hw)
{
    WAVVoiceIn *wav = (WAVVoiceIn *) hw;

    if (wav->fd >= 0) {
        close(wav->fd);
        wav->fd = -1;
    }
}

static size_t wav_read_in(HWVoiceIn *hw, void *buf, size_t size)
{
    WAVVoiceIn *wav = (WAVVoiceIn *) hw;
    size_t stride = hw->info.bytes_per_frame;
    int64_t bytes = audio_rate_get_bytes(&wav->rate, &hw->info, size);
    ssize_t got = 0;

    if (wav->fd >= 0 && bytes > 0) {
        got = MAX(read(wav->fd, buf, bytes), 0);
        if (got % stride) {
            lseek(wav->fd, -(off_t) (got % stride), SEEK_CUR);
            got -= got % stride;
        }
    }
    audio_pcm_info_clear_buf(&hw->info, (uint8_t *) buf + got,
                             (bytes - got) / stride);
    return bytes;
}

static void wav_enable_in(HWVoiceIn *hw, bool enable)
{
    WAVVoiceIn *wav = (WAVVoiceIn *) hw;

    if (!enable) {
        return;
    }
    if (wav->fd >= 0) {
        size_t stride = hw->info.bytes_per_frame;
        off_t end = lseek(wav->fd, 0, SEEK_END);
        off_t data = MAX(end, wav->data_offset) - wav->data_offset;

        lseek(wav->fd, wav->data_offset + data / stride * stride, SEEK_SET);
    }
    audio_rate_start(&wav->rate);
}

static void audio_wav_class_init(ObjectClass *klass, const void *data)
{
    AudioMixengBackendClass *k = AUDIO_MIXENG_BACKEND_CLASS(klass);

    k->max_voices_out = 1;
    k->max_voices_in = 1;
    k->voice_size_out = sizeof(WAVVoiceOut);
    k->voice_size_in = sizeof(WAVVoiceIn);

    k->init_out = wav_init_out;
    k->fini_out = wav_fini_out;
    k->write = wav_write_out;
    k->buffer_get_free = audio_generic_buffer_get_free;
    k->run_buffer_out = audio_generic_run_buffer_out;
    k->enable_out = wav_enable_out;
    k->start_burst = wav_start_burst;
    k->flush_burst = wav_flush_burst;

    k->init_in = wav_init_in;
    k->fini_in = wav_fini_in;
    k->read = wav_read_in;
    k->run_buffer_in = audio_generic_run_buffer_in;
    k->enable_in = wav_enable_in;
}

static const TypeInfo audio_types[] = {
    {
        .name = TYPE_AUDIO_WAV,
        .parent = TYPE_AUDIO_MIXENG_BACKEND,
        .instance_size = sizeof(AudioWav),
        .class_init = audio_wav_class_init,
    }
};

DEFINE_TYPES(audio_types)
module_obj(TYPE_AUDIO_WAV);
