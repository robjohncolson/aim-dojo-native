#include "taplog.h"

#include <stdio.h>

int main(void)
{
    TapLog log;
    int i;

    if (taplog_open(&log) != 0) {
        return 1;
    }
    for (i = 0; i < TAP_CAP; i++) {
        long long key = 1000000LL + i * 1000LL;
        long long attack = key + 200000LL + i * 100LL;
        if (taplog_add(&log, key, attack) != i + 1) {
            fprintf(stderr, "taplog_add returned the wrong count at %d\n", i);
            return 1;
        }
    }
    if (taplog_add(&log, 1, 2) != TAP_CAP) {
        fprintf(stderr, "taplog_add kept writing past 64\n");
        return 1;
    }
    return taplog_report(&log);
}
