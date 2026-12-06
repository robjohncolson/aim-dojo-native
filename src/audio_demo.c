#include "audio.h"
#include "clock.h"

#include <stdio.h>
#include <string.h>
#include <windows.h>

int main(int argc, char **argv)
{
    Clock clock;
    AudioInfo info;
    long long attack = 0;
    int headphones = 1;
    int i;

    for (i = 1; i < argc; i++) {
        if (strcmp(argv[i], "--speakers") == 0) {
            headphones = 0;
        }
    }
    if (clock_open(&clock) != 0) {
        return 1;
    }
    if (audio_open(headphones, &info) != 0) {
        return 1;
    }
    fprintf(stdout, "device %s hrtf %d period_ms %.3f\n", info.device_name, info.hrtf, info.period_ms);
    if (audio_play(&clock, &attack) != 0) {
        audio_close();
        return 1;
    }
    fprintf(stdout, "attack_tick %lld\n", attack);
    Sleep(1000);
    audio_close();
    return 0;
}
