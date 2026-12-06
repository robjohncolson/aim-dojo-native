#include "taplog.h"

#include <math.h>
#include <stdio.h>

int taplog_open(TapLog *log)
{
    if (log == NULL) {
        return 1;
    }

    if (clock_open(&log->clock) != 0) {
        return 1;
    }

    log->count = 0;
    return 0;
}

int taplog_add(TapLog *log, long long key_tick, long long attack_tick)
{
    Tap *tap;

    if (log == NULL) {
        return 0;
    }

    if (log->count >= TAP_CAP) {
        return TAP_CAP;
    }

    tap = &log->taps[log->count];
    tap->key_tick = key_tick;
    tap->attack_tick = attack_tick;
    tap->lag_ms = clock_seconds(&log->clock, key_tick, attack_tick) * 1000.0;

    log->count++;
    return log->count;
}

int taplog_report(const TapLog *log)
{
    int i;
    double sum = 0.0;
    double mean;
    double variance = 0.0;
    double stdev;
    double min_ms;
    double max_ms;

    if (log == NULL || log->count <= 0) {
        fprintf(stderr, "taplog_report: no taps\n");
        return 1;
    }

    for (i = 0; i < log->count; i++) {
        sum += log->taps[i].lag_ms;
    }
    mean = sum / (double)log->count;

    for (i = 0; i < log->count; i++) {
        double d = log->taps[i].lag_ms - mean;
        variance += d * d;
    }
    variance /= (double)log->count;
    stdev = (log->count == 1) ? 0.0 : sqrt(variance);

    min_ms = log->taps[0].lag_ms;
    max_ms = log->taps[0].lag_ms;
    for (i = 1; i < log->count; i++) {
        if (log->taps[i].lag_ms < min_ms) {
            min_ms = log->taps[i].lag_ms;
        }
        if (log->taps[i].lag_ms > max_ms) {
            max_ms = log->taps[i].lag_ms;
        }
    }

    printf("mean_ms %.6f\n", mean);
    printf("stdev_ms %.6f\n", stdev);
    printf("min_ms %.6f\n", min_ms);
    printf("max_ms %.6f\n", max_ms);
    printf("spread_ms %.6f\n", max_ms - min_ms);

    return 0;
}
