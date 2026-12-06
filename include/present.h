#pragma once
#include "clock.h"

/* A window on this GPU. vsync on. Returns 0 on success.
   The .c file defines COBJMACROS before d3d11.h and dxgi.h. */
int present_open(int width, int height);
/* Draw one frame. r > 0.5 lights the center mark. Returns 0 on success.
   Does not consume key messages. */
int present_frame(float r, float g, float b);
/* How many of the 64 bottom marks are filled. */
void present_taps(int count);
void present_close(void);
/* 1 after Escape or WM_CLOSE. */
int present_quit(void);

/* Pumps window messages. Returns at most one key.
   1: a non-Escape key went down, and *key_tick is clock_now() at the
      moment that WM_KEYDOWN was dequeued. Auto-repeat is ignored.
   0: no new key. Escape sets present_quit() and returns 0.
   Present owns the message pump. main.c does not call PeekMessage. */
int present_poll_key(const Clock *clock, long long *key_tick);
