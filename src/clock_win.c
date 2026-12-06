#include "clock.h"

#include <stdio.h>

#include <windows.h>

int clock_open(Clock *c)
{
    LARGE_INTEGER freq;

    if (c == NULL) {
        fprintf(stderr, "clock_open: null clock\n");
        return 1;
    }

    if (!QueryPerformanceFrequency(&freq) || freq.QuadPart <= 0) {
        fprintf(stderr, "clock_open: QueryPerformanceFrequency failed\n");
        return 1;
    }

    c->freq = (long long)freq.QuadPart;
    return 0;
}

long long clock_now(const Clock *c)
{
    LARGE_INTEGER now;

    (void)c;

    QueryPerformanceCounter(&now);
    return (long long)now.QuadPart;
}

double clock_seconds(const Clock *c, long long a, long long b)
{
    if (c == NULL || c->freq <= 0) {
        return 0.0;
    }

    return (double)(b - a) / (double)c->freq;
}
