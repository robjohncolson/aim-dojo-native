# Native spike for this PC

Brainstorm settled 2026-12-06. This file is the plan. No code until Robert says to start.

The website at https://aim-dojo.vercel.app stays the game people open on other devices. This port is a single-player instrument for one ThinkPad. It exists to find out whether a native audio clock is obviously steadier than Chrome on this machine. If it is not, stop.

## What this machine is

Measured on the machine, not from a spec sheet.

| | |
|---|---|
| Computer | Lenovo 21MN005SUS (ThinkPad T14s Gen 5 class) |
| CPU | Intel Core Ultra 7 155U, 12 cores, 14 threads. Windows reports a 1.7 GHz base. The chip boosts well above that. |
| RAM | 96 GB |
| GPU | Intel Arc integrated, PCI device 7D45. Driver 32.0.101.9150 (2026-10-07). Chrome reaches it through Direct3D 11. |
| Panel | One screen, 1920×1200, 60 Hz |
| Audio | Realtek High Definition Audio (SST): speakers and the jack. Intel Smart Sound Bluetooth audio. Intel digital mics. |
| OS | Windows 11 Pro, build 26100, 64-bit |
| Compiler already installed | MinGW gcc 15.2.0 (`C:\ProgramData\mingw64\mingw64\bin\gcc.exe`), CMake 4.3.1, Ninja. No Visual Studio C compiler, no Clang, no WSL distro, no OpenAL. |

A 60 Hz panel does not give a native port more frames than the site. Potato already caps at 60, and auto on this PC presents at 60. The only prize is a shorter, steadier gap between the audio clock and the picture.

## Listening

HRTF is a headphone image. It paints a different signal in each ear. Laptop speakers, a phone speaker, and a living-room pair all mix those two signals back together in the air, so the image collapses. Most people are not on a theatre setup or on headphones.

This port treats that as a fact:

- Headphones on the Realtek jack are the instrument. HRTF stays on for that path.
- Bluetooth devices are refused. The Intel Bluetooth adapter adds its own buffer.
- A `--speakers` switch plays a centered click with HRTF off, so the two paths can be heard back to back. Speakers are not a degraded HRTF. They are a different output.

Consequence for the website, recorded here and not built here: the site still defaults to HRTF, and that default stays until a separate decision. The lesson to carry back is that a speaker listener is not hearing the spatial image the code is spending. A later web change would be "if the output is speakers, do not run the HRTF convolver." It is not a switch of the default to equalpower, and it is not part of any DeepSeek parcel below.

## What gets built

A window on this PC. One baked tick. A key. Sixty-four taps. A printed spread.

The number that matters is the spread of those taps, not the average. The Godot Android port already showed a calibratable mean (+35 ms) with a wide jitter (±56 ms over 64 taps). A fixed offset can be subtracted. A wandering offset cannot. Robert's ear is the gate. An agent may not declare the gate passed.

The lag of one tap is the performance-counter time of the attack at the output, minus the performance-counter time of the key-down. OpenAL's device clock is a different nanosecond clock. Those two counters are never subtracted. The conversion is fixed in `audio.h` below. The result is still not the moment the speaker cone moves. It is the latest moment the program can honestly name. The device period is printed beside it.

Out of scope until Robert says the spike won:

- The corridor, orbs, tanks, grading, WASD, the sky, records, share, accounts.
- Emscripten, Chromebooks, a second OS, raylib, miniaudio's panner, Steam Audio, Godot, a port of `aim-dojo-main.js`.
- Exclusive fullscreen. A normal window is enough to hear the clock.

If the spike wins, the next game is still small: one orb, the shot judged when it arrives on the beat, headphones, this PC. Lead plus rhythm. Timing stays arrival, the rule the website uses now. That phase is not dispatched from this file.

## Stack

C11, compiled by the MinGW gcc already on the machine. One static exe.

- Window and picture: Win32 and Direct3D 11, with a DXGI flip swap chain and vsync. This is the API the installed driver already serves to Chrome. OpenGL is the driver's secondary path, so raylib is the wrong window layer here.
- Sound: OpenAL Soft, built once from source into `third_party/`, speaking WASAPI. HRTF on when the output is headphones. OpenAL Soft is not installed today. The orchestrator builds it before any audio agent runs. Agents do not download alternate audio libraries.
- Clock: `QueryPerformanceCounter` for the key and for the attack. `ALC_SOFT_device_clock` supplies only a duration, the latency between the mix head and the output, read at `alSourcePlay`. That duration is added to a performance-counter sample taken in the same breath. If the extension is missing, the build fails and says so. No silent fallback to "time since I called play."

The tick is a WAV in the repo, generated once, 48 kHz, one channel, a short click with a known attack sample. The realtime path only plays it. Opus decode belongs to a later phase.

## Who does what

Robert decides the gate. Grok watches. DeepSeek 4.1 flash writes the C inside the parcels below.

Grok, before any flash agent:

- Creates the repo at `C:\Users\rober\Downloads\Projects\not-school\aim-dojo-native` (this file's folder). Does not put files in the dirty `aim-dojo` checkout.
- Builds OpenAL Soft with the installed gcc, CMake, and Ninja.
- Writes the frozen headers and a CMake build that already lists every `.c` file. Agents fill bodies. They do not edit headers, CMake, or `third_party/`.
- Compiles after every agent, reads the diff, and rejects a parcel that wandered.

Flash agents run at most three at once, and only when their files do not overlap. More than three collides on the clock, which is the thing being measured. A failed agent is retried once with the compiler error pasted back. A second failure comes back to Grok, not to a fourth agent.

No agent commits, pushes, or touches the website. Git for this folder starts only if Robert asks.

## Frozen contracts

These headers exist before Wave 1. Agents include them. Agents do not change them.

Every header starts with `#pragma once`. `present.h`, `audio.h`, and `taplog.h` include `clock.h`. `clock.h` includes nothing of ours.

`include/clock.h`

```c
#pragma once

/* Monotonic ticks from QueryPerformanceCounter. freq is ticks per second. */
typedef struct Clock {
    long long freq;
} Clock;

int clock_open(Clock *c);
long long clock_now(const Clock *c);
/* seconds = (b - a) / freq. Both values came from clock_now on this clock. */
double clock_seconds(const Clock *c, long long a, long long b);
```

`include/present.h`

```c
#pragma once
#include "clock.h"

/* A window on this GPU. vsync on. Returns 0 on success.
   The .c file defines COBJMACROS before d3d11.h and dxgi.h. */
int present_open(int width, int height);
/* Draw one solid frame. rgb is 0..1. Returns 0 on success.
   Does not consume key messages. */
int present_frame(float r, float g, float b);
void present_close(void);
/* 1 after Escape or WM_CLOSE. */
int present_quit(void);

/* Pumps window messages. Returns at most one key.
   1: a non-Escape key went down, and *key_tick is clock_now() at the
      moment that WM_KEYDOWN was dequeued. Auto-repeat is ignored.
   0: no new key. Escape sets present_quit() and returns 0.
   Present owns the message pump. main.c does not call PeekMessage. */
int present_poll_key(const Clock *clock, long long *key_tick);
```

`include/audio.h`

```c
#pragma once
#include "clock.h"

/* audio_al.c defines AL_LIBTYPE_STATIC before any OpenAL header.
   third_party/openal-soft is a static library. */

typedef struct AudioInfo {
    char device_name[128];
    int hrtf;            /* 1 headphones, 0 speakers */
    double period_ms;    /* device period, 0 if unknown */
} AudioInfo;

/* headphones != 0 selects the Realtek endpoint and enables HRTF.
   headphones == 0 selects Realtek, disables HRTF, and plays centered.
   Names containing "Bluetooth" are never opened.
   Returns 0 on success. Fails if ALC_SOFT_device_clock is absent. */
int audio_open(int headphones, AudioInfo *info);

/* Play the tick once. The attack is sample 0, so it sits at the mix head
   at alSourcePlay. *attack_tick is a QueryPerformanceCounter value on the
   same clock as the key:
     read ALC_DEVICE_CLOCK_LATENCY_SOFT (two long longs: device clock ns,
     latency ns) in the same breath as clock_now();
     *attack_tick = clock_now() + latency_ns * clock->freq / 1000000000.
   The device clock itself is not QPC. Never subtract it from key_tick.
   Use only the latency, which is a duration. Returns 0 on success. */
int audio_play(const Clock *clock, long long *attack_tick);
void audio_close(void);
```

`include/taplog.h`

```c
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
```

`assets/tick.wav` is one click. Its attack is sample 0. Agents do not replace it with a synthesizer.

## Waves

### Wave 0 — orchestrator only

Grok writes the headers above, stub `.c` files that compile and return "not built", CMake, the tick WAV, and a built OpenAL Soft. CMake compiles C11 with `-Wall -Wextra -Werror` and links `d3d11`, `dxgi`, and `uuid`.

Before the stubs are called done, one throwaway file must compile and link under those flags. It defines `COBJMACROS`, includes `d3d11.h` and `dxgi.h`, and has a `WndProc` whose unused parameters are void-cast. MinGW's COM headers do not compile as C without `COBJMACROS`, and `-Werror` will reject an unused `WndProc` parameter. That smoke file is deleted after it compiles. It is not a fourth source in the build.

`cmake --build` succeeds before any flash agent starts. Three demo targets exist and do nothing useful yet:

- `present_demo`
- `audio_demo`
- `taplog_test`

### Wave 1 — three flash agents, parallel

Disjoint files. No agent edits `src/main.c`.

| Agent | Writes | Done when |
|---|---|---|
| Present | `src/present_d3d11.c` only | `present_demo` opens a 960×600 window on this GPU, clears a solid color, and vsyncs. Escape and the window close button end it. A letter key, read through `present_poll_key`, flashes the clear color once. Holding the key does not flash again. |
| Audio | `src/audio_al.c` only | `audio_demo` plays `assets/tick.wav` once through Realtek with HRTF on, prints the device name and period, and refuses a Bluetooth name. `--speakers` plays it centered with HRTF off. |
| Tap log | `src/taplog.c` and `src/clock_win.c` | `taplog_test` feeds 64 synthetic pairs and prints mean, stdev, min, max, and spread. No window and no audio. |

Each agent is told the frozen header, the file it owns, and this compile check:

```
cmake -S . -B build -G Ninja -DCMAKE_C_COMPILER=gcc
cmake --build build
build\present_demo.exe
build\audio_demo.exe
build\taplog_test.exe
```

An agent runs only its own demo. Grok runs all three.

### Wave 2 — one flash agent

After Wave 1 compiles and the three demos behave. One agent writes `src/main.c` and nothing else.

The program opens the window and the headphones path. It learns about keys only from `present_poll_key`. Each new key-down turns the frame white for one present, plays the tick, and appends one tap. At 64 taps it prints the report and closes. Escape closes earlier and still prints whatever was recorded. `main.c` does not include `d3d11.h` and does not pump messages itself.

Grok compiles and runs it. Robert listens on headphones plugged into the Realtek jack, then runs the same 64 taps in the browser on this PC with the same headphones. He compares the two spreads. That comparison is the result of the project.

### Stop line

If Robert does not find the native spread obviously tighter, the folder stays as a measurement and no corridor work starts. If he does, a new plan is written for one orb judged at arrival. That plan is not this file with the scope quietly widened.

## Rules for every flash agent

- C11. `gcc -Wall -Wextra -Werror`. No C++, no new libraries, no network.
- Edit only the file named in the assignment. Do not reformat a frozen header to make a call compile. If the header cannot express the job, stop and report that.
- A function that can fail returns 0 on success and a non-zero code on failure. Print the reason to stderr. Do not exit inside a library function.
- Do not invent a frame-time number and call it latency. The only lag in the report is `attack_tick - key_tick` through `clock_seconds`.
- Do not read or edit `C:\Users\rober\Downloads\Projects\not-school\aim-dojo`.

## Watch

Grok after each agent, before the next wave:

1. The diff touches only the assigned files.
2. The build command above succeeds.
3. The assigned demo does what its "done when" line says, on this PC.
4. The device printed by the audio demo is the Realtek device, and a Bluetooth-named endpoint was not opened.

A red build is not waved through. A green build with the wrong device is not waved through.
