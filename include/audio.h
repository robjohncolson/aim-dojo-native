#pragma once
#include "clock.h"

/* audio_al.c defines AL_LIBTYPE_STATIC before any OpenAL header.
   third_party/openal-soft is a static library. */

typedef struct AudioInfo {
    char device_name[128];
    int hrtf;            /* 1 headphones, 0 speakers */
    double period_ms;    /* device period, 0 if unknown */
} AudioInfo;

/* headphones != 0 selects the Realtek endpoint and enables HRTF.
   headphones == 0 selects Realtek, disables HRTF, and plays centered.
   Names containing "Bluetooth" are never opened.
   Returns 0 on success. Fails if ALC_SOFT_device_clock is absent. */
int audio_open(int headphones, AudioInfo *info);

/* Play the tick once. The attack is sample 0, so it sits at the mix head
   at alSourcePlay. *attack_tick is a QueryPerformanceCounter value on the
   same clock as the key:
     read ALC_DEVICE_CLOCK_LATENCY_SOFT (two long longs: device clock ns,
     latency ns) in the same breath as clock_now();
     *attack_tick = clock_now() + latency_ns * clock->freq / 1000000000.
   The device clock itself is not QPC. Never subtract it from key_tick.
   Use only the latency, which is a duration. Returns 0 on success. */
int audio_play(const Clock *clock, long long *attack_tick);
void audio_close(void);
