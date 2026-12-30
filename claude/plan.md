# Naga68k plan

A 24-bit Macintosh II emulator for Linux, cut down from Mini vMac. It is its
own project, separate from basilisk68k. Read `claude/CLAUDE.md` first.
Finished work is in `claude/completed.md`; this file holds only what is current.

Scope: what classic Mac software uses. Nothing that only Amiga software needs.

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
   - Speed: it starts at 16x (`WantInitSpeedValue` 4, `src/cfg/CNFUDOSG.h`),
     far too fast for games. Ctrl+S then Z gives 1x. Changing the default is
     not yet decided.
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
- Rare, not investigated: `MOVES`, `MOVEC`, `MULL.L` with reserved bits set,
  three `RTE` stack cases, and one coprocessor opcode in user mode.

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
