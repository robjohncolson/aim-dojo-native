#pragma once
#include "clock.h"

typedef struct Tap {
    long long key_tick;
    long long attack_tick;
    double lag_ms;
} Tap;

enum { TAP_CAP = 64 };

typedef struct TapLog {
    Clock clock;
    Tap taps[TAP_CAP];
    int count;
} TapLog;

int taplog_open(TapLog *log);
/* Records one row. Ignores calls after 64. Returns the new count. */
int taplog_add(TapLog *log, long long key_tick, long long attack_tick);
/* Writes mean, stdev, min, max, and max-min to stdout. Returns 0. */
int taplog_report(const TapLog *log);
