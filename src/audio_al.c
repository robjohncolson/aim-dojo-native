#include "audio.h"

#include <stdio.h>

int audio_open(int headphones, AudioInfo *info)
{
    (void)headphones;
    (void)info;
    fprintf(stderr, "audio_open: not built\n");
    return 1;
}

int audio_play(const Clock *clock, long long *attack_tick)
{
    (void)clock;
    (void)attack_tick;
    fprintf(stderr, "audio_play: not built\n");
    return 1;
}

void audio_close(void)
{
}
