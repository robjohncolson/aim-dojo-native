#include "clock.h"

#include <stdio.h>

int clock_open(Clock *c)
{
    (void)c;
    fprintf(stderr, "clock_open: not built\n");
    return 1;
}

long long clock_now(const Clock *c)
{
    (void)c;
    return 0;
}

double clock_seconds(const Clock *c, long long a, long long b)
{
    (void)c;
    (void)a;
    (void)b;
    return 0.0;
}
