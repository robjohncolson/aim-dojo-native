#include "taplog.h"

#include <stdio.h>

int taplog_open(TapLog *log)
{
    (void)log;
    fprintf(stderr, "taplog_open: not built\n");
    return 1;
}

int taplog_add(TapLog *log, long long key_tick, long long attack_tick)
{
    (void)log;
    (void)key_tick;
    (void)attack_tick;
    fprintf(stderr, "taplog_add: not built\n");
    return 0;
}

int taplog_report(const TapLog *log)
{
    (void)log;
    fprintf(stderr, "taplog_report: not built\n");
    return 1;
}
