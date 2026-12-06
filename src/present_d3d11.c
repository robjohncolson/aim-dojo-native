#include "present.h"

#include <stdio.h>

int present_open(int width, int height)
{
    (void)width;
    (void)height;
    fprintf(stderr, "present_open: not built\n");
    return 1;
}

int present_frame(float r, float g, float b)
{
    (void)r;
    (void)g;
    (void)b;
    fprintf(stderr, "present_frame: not built\n");
    return 1;
}

void present_close(void)
{
}

int present_quit(void)
{
    return 0;
}

int present_poll_key(const Clock *clock, long long *key_tick)
{
    (void)clock;
    (void)key_tick;
    fprintf(stderr, "present_poll_key: not built\n");
    return 0;
}
