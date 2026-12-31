# CPU bench (`tools/cpu_bench/`)

Host build of the real render path (`mixer_calcNextSampleBlock`: voices,
filters, Effect, bus compressor) on a RAM FAT32 card, built like
`tools/fs_test` with `-O2` and host saturation intrinsics
(`host_intrinsics.h`). Count instructions with callgrind: they are
deterministic, unlike wall-clock time on a shared host.

    tools/cpu_bench/build.sh
    tools/fs_test/mkimg.sh <card dir> card.img 600
    valgrind --tool=callgrind --toggle-collect=mixer_calcNextSampleBlock \
      build/cpu_bench/harness card.img <bank> <blocks> <scene> <fx 0|1> pat
    callgrind_annotate --inclusive=yes callgrind.out.*

Modes: `... <scene> <fx> pat` plays the Scene's pattern at 130 BPM;
`... <scene> <fx> <voice mask> [every]` retriggers the masked voices every
`every` blocks; `... peaks` renders after rumble edits, pattern changes and
RANDOM draws in separate wrappers. `BENCH_DUMP=file` writes the stereo
output, `BENCH_NOSLEEP=1` disables the silent-voice sleep (for A/B checks).
`BENCH_PLAITS=1` plays the Scene in PLAITS mode (its kit converted to the
Plaits engines; `2` builds the conversion tables first, as after boot).
`BENCH_FX="key=val,..."` sets Effect rows by storage key, `BENCH_COMP` and
`BENCH_COMPT` the bus compressor amount and time (rumble A/B renders).
`BENCH_OUT="slot:route,..."` sets per-voice outputs (0 St1, 1 St2, 2 L1, 3 R1,
4 L2, 5 R2); `BENCH_SLIDERS="0.8,..."` sets the six faders.
`BENCH_MAIN=1` puts the cables in MAIN: without it St1 goes to OUT2, past the
`dst` insert and the bus compressor. `BENCH_COMPOFF=1` turns the compressor off.
`<scene> <fx> solo <mask> [period] [offset]` plays DRUM1 with the masked voices
triggered beside it (faders at 0: heard only if they disturb the kick).
`<bank> <blocks per pattern> chain 1,5,9 [plaits]` plays patterns in turn
through the LIVE pattern change (Effect tails carry over) into BENCH_DUMP.
`... plaits` runs the PLAITS scenario: toggle, pattern changes, KIT swap,
`fixe`, toggle off, own kits intact, and sample p-lock redirections.

Budget: 216 MHz / 44,108 Hz x 32 frames = 156,700 cycles per block. Host
instructions are not device cycles; the device `cpu` reading of 94 % on a
comparable kit + DlyVerb suggests about 1.3 cycles per host instruction.

## Foreground and interrupts (`fg_bench.c`, `build_fg.sh`)

Everything except the DSP render: TIM3 sequencer and TIM7 LCD at their real
rates, one main-loop pass per ms, the render-side control work per block,
with an optional gesture script (effect page, pot turns, pattern changes,
RANDOM, KIT page). Peripheral ranges are mapped as memory so the real LCD,
LED and trigger-jack drivers run. Read the `isr_*`, `svc_*`, `ctl_*`, `ev_*`
wrappers in callgrind (`--threshold=100 --auto=no`).

    tools/cpu_bench/build_fg.sh
    valgrind --tool=callgrind build/cpu_bench_fg/harness card.img 108 15 1

`FG_PLAITS=1`, `FG_FXOFF=1` set the Scene mode; `FG_CLEAR=mask` empties tracks,
`FG_MUTE=mask` mutes them; `FG_DUMP=file` writes the audio (muted against empty
tracks must give the same bytes).
