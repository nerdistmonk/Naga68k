# Naga68k plan

A 24-bit Macintosh II emulator for Linux, cut down from Mini vMac. It is its
own project, separate from basilisk68k. Read `claude/CLAUDE.md` first.
Finished work is in `claude/completed.md`; this file holds only what is current.

Scope: what classic Mac software uses. Nothing that only Amiga software needs.

Purpose: run old software that will not run on basilisk68k. New options (screen
sizes and so on) must leave the stock Mac II behaviour as the default.

## Layout

- `src/`: emulator. `src/cfg/` holds the frozen build settings (640x480, 256
  colours, 8MB). `src/drivers/` is driver source, not built.
- `src/fpu/`: basilisk68k's FPU, unchanged; copy fixes straight across.
- `sdl/`: the new frontend (empty so far; `src/OSGLUSDL.c` is used until then).
- `claude/`: rules, plan, completed work, tests.

## Next, in order

1. **Real-world checks:**
   - Through the Looking Glass: quitting bombs (ID 02 or 10), with Command+Q or
     its own QUIT. Cause unknown. Not retested since the CPU fixes.
   - Through the Looking Glass: no sound in about 90 seconds of play, though a
     capture was not confirmed. Not known whether the emulator is at fault.
   - Through the Looking Glass: scrambled screen in 256 colours; it runs with
     Monitors set to 2 colours (System 4.1). Not known whether a real Mac does
     the same.
   - Speed (see Speed calibration): 1x is too slow, and the 16x default
     (`WantInitSpeedValue` 4, `src/cfg/CNFUDOSG.h`) is far too fast for games.
     Hold Ctrl, press S then Z for 1x. New rate and default not yet decided.
   - StuffIt Expander 5.5 on 7.5.3 left files with empty data forks
     (`MacBench_2_0.sit`, the Fortran `.sit`, run at 16x); `unar` on the host
     unpacks both. Not investigated: could be the emulator.
   - Fortran (Absoft MacFortran 2.4, a Disk Copy image): not yet tried. Check
     that a compiled program gives known answers.
2. **basilisk68k's GUI, with all settings changeable:** window, input, sound and
   settings window in `sdl/`, adapted from basilisk68k. Mac model, RAM size,
   screen size and depth change without recompiling (fixed at build time now).
   Keep Mini vMac's 68020 models (Mac II and IIx), so there is only one CPU to
   maintain. A real IIx has a 68030; Mini vMac runs it on the 68020.
   The video ROM (`src/VIDEMDEV.c`) declares only 1-bit and the one built-in
   depth, so 4 and 16 colours are not offered.
3. **Later:** shared folders (basilisk68k's ExtFS, no 24-bit support today),
   networking. Mini vMac's "extension" mechanism (`src/GLOBGLUE.c`) is the
   likely way in. Neither is proven.
4. **Compiler warnings:** build warning-free, as `claude/CLAUDE.md` requires.
   A normal build shows 23: `OSGLUSDL.c` 12, `MINEM68K.c` 8, `M68KITAB.c` 2,
   `SONYEMDV.c` 1.
5. **M bit (master stack):** not emulated; fails the CPU tests.
6. **T0 trace:** not emulated; fails the CPU tests.

## Speed calibration (in progress, 2026-12-31)

Measured with MacBench 2.0 (its Processor test takes about 20 minutes at 1x;
press OK on the "may take a while" box). It bombs with divide by zero at 16x.

| | Processor score |
|---|---|
| Naga68k at 1x | 0.78 |
| Target: real Mac II | about 1.1 (estimate) |
| Real IIci, 68030 25 MHz | 2.05 |
| basilisk68k's 68030 16 MHz target (IIci scaled) | 1.31 |
| Quadra 630 (MacBench's baseline) | 10.00 |

MacBench ships no Mac II result. The target assumes a IIci is 75% to 100%
faster than a Mac II (from the user, via Gemini; not verified). Floating Point
score at 1x: 2.40, very likely far too fast: every FPU opcode is charged the
same flat cost (`DeCodeF`, `src/M68KITAB.c`), whereas a 68881's vary widely. No
real Mac II Floating Point figure yet.

1x is clocked at 15.67 MHz (`kMyClockMult` 2), but instruction costs appear to
be 68000 timings (`src/M68KITAB.c`, `WantCycByPriOp`). The speed keys only
double (1x to 32x), so matching means changing the 1x rate. See basilisk68k
`src/core/cpu_speed.h` for how it was done there.

## Master stack alarm (check finished so far)

Question: does Mac software ever set the M bit? Answer so far: no. A throwaway
copy of the source printed each time `m68k_setSR` turned M on. It fired for
`cputest3` (which sets it on purpose) and never for `cputest`, `fputest2`,
`fputest4`, or System 7.5.3 with its desk accessories, MATLAB, Floating
Fractals and MacBench 2.0 (over 10 million checks). The copy lives in `/tmp`
and is not committed.

## Keep in mind

- The video card must not claim to be Apple's (`drHwTFB`): System 4.3 and 5.1
  then drive hardware that is not emulated, and hang.

## Test state (2026-12-30)

Test programs, on System 6.0.8, all run after the last CPU fix:

- `cputest` to `cputest13` fail only on: 030/040 features (`PMOVE`, `CACR` ED),
  `CALLM`/`RTM` (accepted, but they do nothing), M bit, T0 trace.
- `fputest2` to `fputest8` fail only on `fputest5` check 37 (how 2^-140 is
  stored), as basilisk68k does.
- The tests up to `cputest6` and `fputest7` were written for basilisk68k on a
  68030/040; FS-UAE decides what a 68020 should do.

Against FS-UAE (needs `fs-uae-main.tar.bz2` from MonkDevKit):

    FSUAE=fs-uae-main.tar.bz2 claude/fsuae/run.sh
    PRESETS="BASIC EXTSRC EXTDST AE ODDSTK" FSUAE=... claude/fsuae/run.sh

What still differs (none judged worth fixing for Mac software):

- Flags Motorola leaves undefined: `CHK`, `CHK2`, divide by zero or overflow,
  BCD arithmetic.
- M bit and T0 trace (see above).
- Address errors (only a crashing program sees these): frame contents, the PC
  after `DBcc`/`JMP`, and `BSR`/`JSR` to an odd address still push the return
  address.
- Three `RTE` stack cases: the missing master stack. `MULL.L` with reserved
  bits set: officially undefined. `MOVEC`: a fault in the test tool.
- Two real, rare faults, not fixed (the user has not said whether to):
  `MOVES` stores the wrong value when a register writes itself through its own
  address, and a coprocessor opcode from user mode raises the wrong exception
  (FS-UAE expects privilege violation).

Interrupt, FPU and odd-vector test sets are not set up. An FPU comparison was
judged low priority.

## Set up a new session

Nothing outside the repositories survives a session.

1. Clone `nerdistmonk/Naga68k`, `nerdistmonk/basilisk68k` (FPU source) and
   `nerdistmonk/MonkDevKit`.
2. GCC 16.2.0 and GDB into `/opt`: see `gcc-gdb-bin.md` in MonkDevKit.
3. FS-UAE source: unpack `fs-uae-main.tar.bz2` from MonkDevKit. It is the only
   reference for CPU and FPU behaviour.
4. SDL 3.4.22 from `libsdl-org/SDL`, installed to `/opt/sdl3`.
5. Test packages: `xvfb xdotool imagemagick hfsutils binutils-m68k-linux-gnu`,
   and a user `macemutest`.
6. Ask the user to upload: `MacII.ROM`, a System 6.0.8 startup floppy image,
   and as needed the System 4.3 disks, Through the Looking Glass, *Inside
   Macintosh* Volume V and *Designing Cards and Drivers*. None of these go in
   the repository.
7. For the real-program and speed tests, also: `sys7.7z` (7.5.3 boot disk),
   `MacBench_2_0.sit`, `matlab_student_4_0_0.zip`,
   `FloatingFractals.sea.hqx` and `Absoft_MacFortran_2.4.img.sit`. Make a
   second disk with `hformat`, copy files on with `hcopy`, and attach it as
   `disk2.dsk`. Unpack `.sit` files with `unar` and rebuild MacBinary II
   headers before copying. MacBench 4.0 needs a 68040.

## Build and test

    export PATH=/opt/gcc-16.2.0/bin:$PATH
    export LD_LIBRARY_PATH=/opt/gcc-16.2.0/lib64:/opt/sdl3/lib
    cmake -S . -B build -DCMAKE_PREFIX_PATH=/opt/sdl3 && cmake --build build
    ROM=MacII.ROM DISK=startup.img claude/run.sh cputest cputest2

- `./build_release` makes a clean release build in `build/release/`.
- Checked build: add `-DCMAKE_BUILD_TYPE=Debug`
  `-DCMAKE_C_FLAGS="-g -O1 -fsanitize=address,undefined"`
  `-DCMAKE_EXE_LINKER_FLAGS="-fsanitize=address,undefined"`, then run the tests
  with `EMU=<that build>/naga68k`.
- Add `-fanalyzer` for the analyzer pass.
- `claude/xtest.c` checks the X flag without a ROM (see its header).
- Run emulators as `macemutest`. Never kill one with a Mac running; shut down
  inside the Mac.

## Elsewhere

- basilisk68k's `dev` branch still has two early `src/24bit` commits, older
  than this repository. The user has not said whether to delete the branch.
