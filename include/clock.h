#pragma once

/* Monotonic ticks from QueryPerformanceCounter. freq is ticks per second. */
typedef struct Clock {
    long long freq;
} Clock;

int clock_open(Clock *c);
long long clock_now(const Clock *c);
/* seconds = (b - a) / freq. Both values came from clock_now on this clock. */
double clock_seconds(const Clock *c, long long a, long long b);
