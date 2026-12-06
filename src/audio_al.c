#define AL_LIBTYPE_STATIC
#define AL_ALEXT_PROTOTYPES
#include "audio.h"
#include <AL/al.h>
#include <AL/alc.h>
#include <AL/alext.h>

#define WIN32_LEAN_AND_MEAN
#include <windows.h>

#include <limits.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static ALCdevice *g_device = NULL;
static ALCcontext *g_context = NULL;
static ALuint g_buffer = 0;
static ALuint g_source = 0;
static unsigned char *g_wav_bytes = NULL;

static uint16_t read_u16le(const unsigned char *p)
{
    return (uint16_t)((uint16_t)p[0] | ((uint16_t)p[1] << 8));
}

static uint32_t read_u32le(const unsigned char *p)
{
    return (uint32_t)p[0]
         | ((uint32_t)p[1] << 8)
         | ((uint32_t)p[2] << 16)
         | ((uint32_t)p[3] << 24);
}

/* ASCII case-insensitive substring test, so Bluetooth is rejected in any case. */
static int contains_ci(const char *haystack, const char *needle)
{
    size_t needle_len = strlen(needle);
    const char *h;

    if (needle_len == 0) {
        return 1;
    }

    for (h = haystack; *h != '\0'; ++h) {
        size_t i;

        for (i = 0; i < needle_len; ++i) {
            unsigned char a = (unsigned char)h[i];
            unsigned char b = (unsigned char)needle[i];

            if (a == '\0') {
                break;
            }
            if (a >= 'A' && a <= 'Z') {
                a = (unsigned char)(a - 'A' + 'a');
            }
            if (b >= 'A' && b <= 'Z') {
                b = (unsigned char)(b - 'A' + 'a');
            }
            if (a != b) {
                break;
            }
        }
        if (i == needle_len) {
            return 1;
        }
    }
    return 0;
}

static int readable(const char *path)
{
    FILE *file = fopen(path, "rb");

    if (file == NULL) {
        return 0;
    }
    fclose(file);
    return 1;
}

static void cut_last_component(char *path)
{
    char *slash = strrchr(path, '\\');
    char *fwd = strrchr(path, '/');

    if (fwd != NULL && (slash == NULL || fwd > slash)) {
        slash = fwd;
    }
    if (slash != NULL) {
        *slash = '\0';
    }
}

static int join_tick(char *out, size_t cap, const char *dir)
{
    size_t n = strlen(dir);
    const char *tail = "\\assets\\tick.wav";
    size_t tail_n = strlen(tail);

    if (n + tail_n + 1 > cap) {
        return 1;
    }
    memcpy(out, dir, n);
    memcpy(out + n, tail, tail_n + 1);
    return 0;
}

/* cwd first, then beside the exe, then the repo folder above build/. */
static int locate_tick(char *out, size_t cap)
{
    char exe[MAX_PATH];
    DWORD n;

    if (readable("assets/tick.wav")) {
        snprintf(out, cap, "%s", "assets/tick.wav");
        return 0;
    }

    n = GetModuleFileNameA(NULL, exe, MAX_PATH);
    if (n > 0 && n < MAX_PATH) {
        cut_last_component(exe);
        if (join_tick(out, cap, exe) == 0 && readable(out)) {
            return 0;
        }
        cut_last_component(exe);
        if (join_tick(out, cap, exe) == 0 && readable(out)) {
            return 0;
        }
    }

    fprintf(stderr, "audio_open: cannot find assets/tick.wav\n");
    return 1;
}

static int load_tick_wav(void)
{
    FILE *file = NULL;
    char wav_path[MAX_PATH];
    unsigned char *bytes = NULL;
    long file_len_long;
    size_t file_len;
    size_t pos;
    int have_fmt = 0;
    int have_data = 0;
    uint16_t fmt_tag = 0;
    uint16_t channels = 0;
    uint16_t bits = 0;
    uint32_t sample_rate = 0;
    const unsigned char *pcm = NULL;
    size_t pcm_size = 0;
    ALenum al_error;

    if (locate_tick(wav_path, sizeof(wav_path)) != 0) {
        return 1;
    }
    file = fopen(wav_path, "rb");
    if (file == NULL) {
        perror(wav_path);
        return 1;
    }
    if (fseek(file, 0, SEEK_END) != 0) {
        fprintf(stderr, "audio_open: cannot seek assets/tick.wav\n");
        goto fail;
    }
    file_len_long = ftell(file);
    if (file_len_long <= 0) {
        fprintf(stderr, "audio_open: assets/tick.wav is empty or unreadable\n");
        goto fail;
    }
    file_len = (size_t)file_len_long;
    if (fseek(file, 0, SEEK_SET) != 0) {
        fprintf(stderr, "audio_open: cannot rewind assets/tick.wav\n");
        goto fail;
    }

    bytes = (unsigned char *)malloc(file_len);
    if (bytes == NULL) {
        fprintf(stderr, "audio_open: out of memory reading assets/tick.wav\n");
        goto fail;
    }
    if (fread(bytes, 1, file_len, file) != file_len) {
        fprintf(stderr, "audio_open: short read on assets/tick.wav\n");
        goto fail;
    }
    fclose(file);
    file = NULL;

    if (file_len < 12
        || memcmp(bytes, "RIFF", 4) != 0
        || memcmp(bytes + 8, "WAVE", 4) != 0) {
        fprintf(stderr, "audio_open: assets/tick.wav is not a RIFF WAVE file\n");
        goto fail;
    }

    pos = 12;
    while (pos + 8 <= file_len) {
        const unsigned char *chunk = bytes + pos;
        uint32_t chunk_size = read_u32le(chunk + 4);
        size_t data_pos = pos + 8;
        size_t next;

        if ((size_t)chunk_size > file_len - data_pos) {
            fprintf(stderr, "audio_open: malformed chunk in assets/tick.wav\n");
            goto fail;
        }

        if (memcmp(chunk, "fmt ", 4) == 0) {
            if (chunk_size < 16) {
                fprintf(stderr, "audio_open: short fmt chunk in assets/tick.wav\n");
                goto fail;
            }
            fmt_tag = read_u16le(bytes + data_pos);
            channels = read_u16le(bytes + data_pos + 2);
            sample_rate = read_u32le(bytes + data_pos + 4);
            bits = read_u16le(bytes + data_pos + 14);
            have_fmt = 1;
        } else if (memcmp(chunk, "data", 4) == 0) {
            pcm = bytes + data_pos;
            pcm_size = (size_t)chunk_size;
            have_data = 1;
        }

        next = data_pos + (size_t)chunk_size;
        if (((size_t)chunk_size & 1u) != 0) {
            if (next < file_len) {
                ++next;
            } else {
                next = file_len;
            }
        }
        pos = next;
    }

    if (!have_fmt || !have_data) {
        fprintf(stderr, "audio_open: assets/tick.wav lacks fmt or data\n");
        goto fail;
    }
    if (fmt_tag != 1 || channels != 1 || bits != 16 || sample_rate != 48000) {
        fprintf(stderr, "audio_open: assets/tick.wav must be mono 16-bit PCM at 48000 Hz\n");
        goto fail;
    }
    if (pcm_size == 0 || pcm_size > (size_t)INT_MAX) {
        fprintf(stderr, "audio_open: assets/tick.wav has an invalid data size\n");
        goto fail;
    }

    g_wav_bytes = bytes;
    bytes = NULL;

    while (alGetError() != AL_NO_ERROR) {
    }

    alGenBuffers(1, &g_buffer);
    al_error = alGetError();
    if (al_error != AL_NO_ERROR || g_buffer == 0) {
        fprintf(stderr, "audio_open: alGenBuffers failed\n");
        return 1;
    }

    alBufferData(g_buffer, AL_FORMAT_MONO16, pcm, (ALsizei)pcm_size, 48000);
    al_error = alGetError();
    if (al_error != AL_NO_ERROR) {
        fprintf(stderr, "audio_open: alBufferData failed\n");
        return 1;
    }

    alGenSources(1, &g_source);
    al_error = alGetError();
    if (al_error != AL_NO_ERROR || g_source == 0) {
        fprintf(stderr, "audio_open: alGenSources failed\n");
        return 1;
    }

    alSourcei(g_source, AL_BUFFER, (ALint)g_buffer);
    alSourcei(g_source, AL_SOURCE_RELATIVE, AL_TRUE);
    alSource3f(g_source, AL_POSITION, 0.0f, 0.0f, 0.0f);
    al_error = alGetError();
    if (al_error != AL_NO_ERROR) {
        fprintf(stderr, "audio_open: configuring source failed\n");
        return 1;
    }

    return 0;

fail:
    if (file != NULL) {
        fclose(file);
    }
    free(bytes);
    return 1;
}

int audio_open(int headphones, AudioInfo *info)
{
    const ALCchar *list;
    const ALCchar *p;
    const ALCchar *first_realtek = NULL;
    const ALCchar *preferred = NULL;
    const ALCchar *chosen;
    char *opened_name = NULL;
    ALCdevice *device;
    ALCenum err;
    ALCint attrs[5];
    ALCint hrtf_status = ALC_HRTF_DISABLED_SOFT;
    ALCint refresh = 0;
    size_t name_len;

    if (info == NULL) {
        fprintf(stderr, "audio_open: info is NULL\n");
        return 1;
    }
    memset(info, 0, sizeof(*info));

    list = alcGetString(NULL, ALC_ALL_DEVICES_SPECIFIER);
    if (list == NULL) {
        fprintf(stderr, "audio_open: no playback device list\n");
        return 1;
    }

    for (p = list; *p != '\0'; p += strlen(p) + 1) {
        if (contains_ci(p, "realtek") && !contains_ci(p, "bluetooth")) {
            if (first_realtek == NULL) {
                first_realtek = p;
            }
            if (headphones != 0) {
                if (contains_ci(p, "headphone") && preferred == NULL) {
                    preferred = p;
                }
            } else {
                if (contains_ci(p, "speaker") && preferred == NULL) {
                    preferred = p;
                }
            }
        }
    }

    chosen = preferred != NULL ? preferred : first_realtek;
    if (chosen == NULL) {
        fprintf(stderr, "audio_open: no Realtek playback device found\n");
        return 1;
    }

    name_len = strlen(chosen);
    opened_name = (char *)malloc(name_len + 1);
    if (opened_name == NULL) {
        fprintf(stderr, "audio_open: out of memory copying device name\n");
        return 1;
    }
    memcpy(opened_name, chosen, name_len + 1);

    (void)alcGetError(NULL);
    device = alcOpenDevice(opened_name);
    if (device == NULL) {
        err = alcGetError(NULL);
        fprintf(stderr, "audio_open: alcOpenDevice failed (0x%04x)\n",
                (unsigned int)err);
        free(opened_name);
        return 1;
    }
    err = alcGetError(device);
    if (err != ALC_NO_ERROR) {
        fprintf(stderr, "audio_open: alcOpenDevice error (0x%04x)\n",
                (unsigned int)err);
        alcCloseDevice(device);
        free(opened_name);
        return 1;
    }
    g_device = device;

    if (!alcIsExtensionPresent(g_device, "ALC_SOFT_device_clock")) {
        fprintf(stderr, "audio_open: ALC_SOFT_device_clock is not available\n");
        goto fail;
    }

    if (headphones != 0) {
        attrs[0] = ALC_HRTF_SOFT;
        attrs[1] = ALC_TRUE;
        attrs[2] = ALC_OUTPUT_MODE_SOFT;
        attrs[3] = ALC_STEREO_HRTF_SOFT;
        attrs[4] = 0;
    } else {
        attrs[0] = ALC_HRTF_SOFT;
        attrs[1] = ALC_FALSE;
        attrs[2] = ALC_OUTPUT_MODE_SOFT;
        attrs[3] = ALC_STEREO_BASIC_SOFT;
        attrs[4] = 0;
    }

    g_context = alcCreateContext(g_device, attrs);
    if (g_context == NULL) {
        err = alcGetError(g_device);
        fprintf(stderr, "audio_open: alcCreateContext failed (0x%04x)\n",
                (unsigned int)err);
        goto fail;
    }
    if (alcMakeContextCurrent(g_context) == ALC_FALSE) {
        err = alcGetError(g_device);
        fprintf(stderr, "audio_open: alcMakeContextCurrent failed (0x%04x)\n",
                (unsigned int)err);
        goto fail;
    }

    alcGetIntegerv(g_device, ALC_HRTF_SOFT, 1, &hrtf_status);
    err = alcGetError(g_device);
    if (err != ALC_NO_ERROR) {
        fprintf(stderr, "audio_open: could not query HRTF status (0x%04x)\n",
                (unsigned int)err);
        goto fail;
    }
    if (headphones != 0 && hrtf_status != ALC_HRTF_ENABLED_SOFT) {
        fprintf(stderr, "audio_open: HRTF requested but not enabled (status 0x%04x)\n",
                (unsigned int)hrtf_status);
        goto fail;
    }
    info->hrtf = (headphones != 0 && hrtf_status == ALC_HRTF_ENABLED_SOFT) ? 1 : 0;

    snprintf(info->device_name, sizeof(info->device_name), "%s", opened_name);

    alcGetIntegerv(g_device, ALC_REFRESH, 1, &refresh);
    info->period_ms = refresh > 0 ? 1000.0 / (double)refresh : 0.0;

    if (load_tick_wav() != 0) {
        goto fail;
    }

    free(opened_name);
    return 0;

fail:
    free(opened_name);
    audio_close();
    return 1;
}

int audio_play(const Clock *clock, long long *attack_tick)
{
    ALCint64SOFT vals[2];

    if (g_device == NULL || g_context == NULL || g_source == 0) {
        fprintf(stderr, "audio_play: audio_open has not succeeded\n");
        return 1;
    }
    if (clock == NULL || attack_tick == NULL) {
        fprintf(stderr, "audio_play: clock or attack_tick is NULL\n");
        return 1;
    }

    alSourceStop(g_source);
    alSourcei(g_source, AL_SAMPLE_OFFSET, 0);
    alSourcePlay(g_source);

    vals[0] = 0;
    vals[1] = 0;
    alcGetInteger64vSOFT(g_device, ALC_DEVICE_CLOCK_LATENCY_SOFT, 2, vals);
    *attack_tick = clock_now(clock) + vals[1] * clock->freq / 1000000000LL;

    if (alGetError() != AL_NO_ERROR) {
        fprintf(stderr, "audio_play: OpenAL error after play\n");
        return 1;
    }
    return 0;
}

void audio_close(void)
{
    if (g_source != 0) {
        alSourceStop(g_source);
        alDeleteSources(1, &g_source);
        g_source = 0;
        (void)alGetError();
    }
    if (g_buffer != 0) {
        alDeleteBuffers(1, &g_buffer);
        g_buffer = 0;
        (void)alGetError();
    }
    if (g_context != NULL) {
        (void)alcMakeContextCurrent(NULL);
        alcDestroyContext(g_context);
        g_context = NULL;
    }
    if (g_device != NULL) {
        alcCloseDevice(g_device);
        g_device = NULL;
    }
    free(g_wav_bytes);
    g_wav_bytes = NULL;
}
