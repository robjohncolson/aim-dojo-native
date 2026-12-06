#include "clock.h"
#include "present.h"

#include <stdio.h>

int main(void)
{
    Clock clock;
    long long key_tick = 0;
    int flash = 0;

    if (clock_open(&clock) != 0) {
        return 1;
    }
    if (present_open(960, 600) != 0) {
        return 1;
    }
    while (!present_quit()) {
        if (present_poll_key(&clock, &key_tick)) {
            flash = 1;
        }
        if (present_frame(flash ? 1.0f : 0.08f, flash ? 1.0f : 0.08f, flash ? 1.0f : 0.08f) != 0) {
            present_close();
            return 1;
        }
        flash = 0;
    }
    present_close();
    return 0;
}
