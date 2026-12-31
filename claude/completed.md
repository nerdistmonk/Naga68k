# Naga68k: completed work

What is done and checked. Open work is in `claude/plan.md`. Commit hashes are
in brackets.

## Project setup (2026-12-30)

- Cut Mini vMac down to a Linux-only Mac II build (02cc0b0), with the emulator
  in `src/`, and `sdl/` and `claude/` added (b26eef0).
- `./build_release` adapted for Naga68k (2380024).

## FPU

- Replaced with basilisk68k's `src/uae_cpu/fpu/`, copied unchanged (GPL 2 or
  later), so fixes copy straight across (c75d168). `src/fpuhost/`,
  `src/FPUBRIDG.h` and `src/FPUGLUE.h` connect it to Mini vMac's CPU. It runs as
  a 68881 and needs x86-64.
- `FTRAPcc` tested the wrong condition; took basilisk68k's fix (5922eda).

## CPU

Decided: fix Mini vMac's 68020 rather than port basilisk68k's CPU, which is
built for the 68030/040. Each fault was reproduced in the emulated Mac, with a
test program for it, before being fixed.

- `BTST Dn,#data` crashed the emulator (b16a22b).
- `MOVEP` did not sign-extend its displacement (4521a04).
- `BFFFO` gave the wrong result for some offsets (f05351c).
- `TST.B` rejected PC-relative and immediate sources (63ca635).
- `RTE` with a bad frame recorded the wrong address (13a66c2).
- 321 invalid opcodes ran instead of raising illegal instruction (c3c999f).
- `LINK` and `UNLK` naming `A7` were off by 4 (b8696b7).

## FS-UAE comparison

- Tools in `claude/fsuae/`: they compare the accepted opcodes, then run the
  tests made by FS-UAE's `cputest` generator on both CPUs (076c7e1).
- Added FS-UAE's `BASIC`, `EXTSRC`, `EXTDST`, `AE` and `ODDSTK` test sets
  (386634b).
- The accepted opcodes match (A-line and F-line are not compared).
- `EXTSRC` and `EXTDST`, the 68020's richer addressing modes, match exactly.
- On the basic set, differences went from about 90,000 to 74,216 of 3,597,028.
  What is left is listed in `claude/plan.md`.
- `MOVES` of a register through its own `(An)+` or `-(An)` now stores the
  stepped value, and a coprocessor save or restore from user mode now raises
  privilege violation for any coprocessor (2026-12-31).
- T0 trace (trace on change of flow) is emulated: taken branches, jumps, calls,
  returns, SR and CCR logic writes, and instruction traps (2026-12-31).

## Real programs on System 7.5.3 (2026-12-31)

- MATLAB 4.0 Student Edition installs and runs: sums match the host to every
  digit shown, a matrix inverse is exact, and a 3D surface draws correctly.
- Floating Fractals 5.1 draws the Mandelbrot set.
- MacBench 2.0 runs at 1x; its built-in scores display correctly.

## Mac behaviour

- The Mac gets the real local date and time, and System 4.3 boots (391af1c).
  System 6.0.8 shows 2026 correctly.
- System 4.3, 5.1, 6.0.8 and 7.5.3 boot and shut down cleanly.
- Monitors on 7.5.3 switches between black and white, 256 colours and 256
  grays.
- `paranoia.c` on System 6, with SANE and with the FPU: no failures, serious
  defects or defects; 1 flaw, as expected.
- Through the Looking Glass runs on System 4.1 with Monitors set to 2 colours.
  Holding the mouse on the score opens its menu.
- Sound output works: the startup sound and the System 4.1 beep were recorded
  with `SDL_AUDIO_DRIVER=disk`.
