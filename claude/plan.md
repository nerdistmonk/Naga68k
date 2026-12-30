# Naga68k plan

A 24-bit Macintosh II emulator for Linux, cut down from Mini vMac. It is its
own project, separate from basilisk68k. Read `claude/CLAUDE.md` first.

## Layout

- `src/`: emulator. `src/cfg/` holds the frozen build settings (640x480, 256
  colours, 8MB). `src/drivers/` is driver source, not built.
- `sdl/`: the new frontend (empty so far; `src/OSGLUSDL.c` is used until then).
- `claude/`: rules, this plan, tests.

## Next, in order

1. **FPU: done.** `src/fpu/` is basilisk68k's `src/uae_cpu/fpu/`, copied
   unchanged (GPL 2 or later), so fixes copy straight across.
   `src/fpuhost/`, `src/FPUBRIDG.h` and `src/FPUGLUE.h` connect it to Mini
   vMac's CPU. It runs as a 68881 and needs x86-64.
2. **Real-world checks:** open items (see Test state):
   - Speed: it starts at 16x (`WantInitSpeedValue` 4, `src/cfg/CNFUDOSG.h`),
     far too fast for games. Ctrl+S then Z gives 1x. Changing the default is
     not yet decided.
   - Through the Looking Glass: quitting bombs (ID 02 or 10), with Command+Q or
     its own QUIT. Cause unknown.
   - Through the Looking Glass: no sound in about 90 seconds of play, though a
     capture was not confirmed. Not known whether the emulator is at fault.
3. **basilisk68k's GUI, with all settings changeable:** window, input, sound and
   settings window in `sdl/`, adapted from basilisk68k. Mac model, RAM size,
   screen size and depth change without recompiling (fixed at build time now).
   Keep Mini vMac's 68020 models (Mac II and IIx), so there is only one CPU to
   maintain. A real IIx has a 68030; Mini vMac runs it on the 68020.
4. **Later:** shared folders (basilisk68k's ExtFS, no 24-bit support today),
   networking. Mini vMac's "extension" mechanism (`src/GLOBGLUE.c`) is the
   likely way in. Neither is proven.
5. **Compiler warnings:** build warning-free, as `claude/CLAUDE.md` requires.
6. **M bit (master stack):** not emulated; fails the CPU tests.
7. **T0 trace:** not emulated; fails the CPU tests.

## Test state (2026-12-30)

Real-world checks:

- System 4.3, 5.1, 6.0.8 and 7.5.3 boot and shut down cleanly.
- Monitors on 7.5.3 switches between black and white, 256 colours and 256
  grays. 4 and 16 are not offered: the video ROM (`src/VIDEMDEV.c`) declares
  only 1-bit and the one built-in depth. Step 3 has to allow for that.
- `paranoia.c` on System 6, with SANE and with the FPU: no failures, serious
  defects or defects; 1 flaw, as expected.
- Through the Looking Glass runs on System 4.1 with Monitors set to 2 colours;
  in 256 colours the screen is scrambled. Holding the mouse on the score opens
  its menu.
- Sound output works: the startup sound and the System 4.1 beep were recorded
  with `SDL_AUDIO_DRIVER=disk`.
- The Mac gets the real local date and time. System 6.0.8 shows 2026 correctly.
- The video card must not claim to be Apple's (`drHwTFB`): System 4.3 and 5.1
  then drive hardware that is not emulated, and hang.

Test programs, on System 6.0.8:

- `cputest` to `cputest13` fail only on: 030/040/060 features (`PMOVE`, `CACR`
  ED), `CALLM`/`RTM` (valid on a 68020), M bit, T0 trace.
- `fputest2` to `fputest8` fail only on `fputest5` check 37 (how 2^-140 is
  stored), as basilisk68k does.
- No memory or undefined-behaviour reports.
- The tests were written for basilisk68k on a 68030/040; FS-UAE decides what a
  68020 should do.
- To compare the CPU against FS-UAE's (needs `fs-uae-main.tar.bz2` from
  MonkDevKit): `FSUAE=fs-uae-main.tar.bz2 claude/fsuae/run.sh`. Other test
  sets: `PRESETS="BASIC EXTSRC EXTDST AE ODDSTK"`. `EXTSRC` and `EXTDST`
  match. `BASIC` adds only M bit and T0 trace differences. `AE` and `ODDSTK`
  differ in address-error details: frame contents, the PC after `DBcc`/`JMP`,
  and `BSR`/`JSR` to an odd address still push the return address. Only a
  crashing program would see these. Interrupt, FPU and odd-vector sets are not
  set up.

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
