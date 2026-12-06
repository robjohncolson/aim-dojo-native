#include <stdio.h>

#include "audio.h"
#include "clock.h"
#include "present.h"
#include "taplog.h"

int main(void)
{
    Clock clock;
    AudioInfo info;
    TapLog log;
    int white_frames = 0;

    if (clock_open(&clock) != 0) {
        fprintf(stderr, "main: clock_open failed\n");
        return 1;
    }

    if (present_open(960, 600) != 0) {
        fprintf(stderr, "main: present_open failed\n");
        return 1;
    }

    /* Regular speakers: centered click, HRTF off. */
    if (audio_open(0, &info) != 0) {
        fprintf(stderr, "main: audio_open failed\n");
        present_close();
        return 1;
    }

    printf("device %s hrtf %d period_ms %.3f\n",
           info.device_name, info.hrtf, info.period_ms);
    printf("press any key, or click the window. escape closes.\n");
    fflush(stdout);

    if (taplog_open(&log) != 0) {
        fprintf(stderr, "main: taplog_open failed\n");
        audio_close();
        present_close();
        return 1;
    }

    while (!present_quit() && log.count < TAP_CAP) {
        long long key_tick = 0;

        if (present_poll_key(&clock, &key_tick) == 1) {
            long long attack_tick = 0;

            if (audio_play(&clock, &attack_tick) != 0) {
                fprintf(stderr, "main: audio_play failed\n");
                audio_close();
                present_close();
                return 1;
            }

            taplog_add(&log, key_tick, attack_tick);
            white_frames = 12;
        }

        present_taps(log.count);
        if (present_frame(white_frames > 0 ? 1.0f : 0.08f,
                          white_frames > 0 ? 1.0f : 0.08f,
                          white_frames > 0 ? 1.0f : 0.08f) != 0) {
            fprintf(stderr, "main: present_frame failed\n");
            audio_close();
            present_close();
            return 1;
        }

        if (white_frames > 0) {
            white_frames--;
        }
    }

    if (log.count > 0) {
        if (taplog_report(&log) != 0) {
            fprintf(stderr, "main: taplog_report failed\n");
            audio_close();
            present_close();
            return 1;
        }
    } else {
        printf("taps 0\n");
    }

    audio_close();
    present_close();
    return 0;
}
