# Naga68k plan

A 24-bit Macintosh II emulator for Linux, cut down from Mini vMac. It is its
own project, separate from basilisk68k. Read `claude/CLAUDE.md` first.
Finished work is in `claude/completed.md`, and things deliberately left out in
`claude/unimplemented.md`; this file holds only what is current.

Scope: what classic Mac software uses. Nothing that only Amiga software needs.

Purpose: run old software that will not run on basilisk68k. New options (screen
sizes and so on) must leave the stock Mac II behaviour as the default.

## Layout

- `src/`: emulator. `src/cfg/` holds the build settings (256 colours at most;
  resolution and RAM size are chosen at startup). `src/drivers/` is driver
  source, not built.
- `src/fpu/`: basilisk68k's FPU, unchanged; copy fixes straight across.
- `sdl/`: the new frontend: settings window and the Mac's window.
  `src/OSGLUSDL.c` still handles input, sound and disks.
- `claude/`: rules, plan, completed work, tests.

## Next, in order

1. **Real-world checks:**
   - Through the Looking Glass, quit: **parked** (2026-12-31). Use System 4.3:
     its own QUIT and Command+Q both return to the desktop. On System 4.1, QUIT
     bombed (ID 10) once and hung once. Traced: CalcMenuSize on menu 1 (the
     Apple menu) calls a menuProc handle (0x20c4) whose master pointer is then
     the ROM's Sony disk routine (0x831b20). Why the handle is stale is not
     known, nor whether a real Mac II does it. MAME's Mac II could tell.
     System 2.1 and 3.3 do not start on a Mac II (bomb ID 02); the game disk's
     own 1984 system was not tried.
   - Through the Looking Glass: no sound in about 90 seconds of play, though a
     capture was not confirmed. Not known whether the emulator is at fault.
   - Through the Looking Glass: scrambled screen in 256 colours; it runs with
     Monitors set to 2 colours (System 4.1). Not known whether a real Mac does
     the same.
   - Speed: now starts at Macintosh II (see GUI).
   - StuffIt Expander 5.5 on 7.5.3 left files with empty data forks
     (`MacBench_2_0.sit`, the Fortran `.sit`, run at 16x); `unar` on the host
     unpacks both. Not investigated: could be the emulator.
   - Fortran (Absoft MacFortran 2.4, a Disk Copy image): not yet tried. Check
     that a compiled program gives known answers.
2. **basilisk68k's GUI** in `sdl/`: see GUI below. Do not copy the old
   frontend's design.
3. **Later:** shared folders (basilisk68k's ExtFS, no 24-bit support today),
   networking, CUPS printing. Mini vMac's "extension" mechanism
   (`src/GLOBGLUE.c`) is the likely way in. Neither sharing nor networking is
   proven.
4. **Compiler warnings:** build warning-free, as `claude/CLAUDE.md` requires.
   A normal build shows 23: `OSGLUSDL.c` 12, `MINEM68K.c` 8, `M68KITAB.c` 2,
   `SONYEMDV.c` 1.

## GUI

Like basilisk68k's (`src/SDL/` there): a settings window at startup, settings
saved between runs. The Mac's resolution is picked there and sent to the Mac;
the window's size is separate, and resizing it only scales the picture. Colour
depth is set in the Mac's Monitors control panel. Decided with the user, tab by
tab (2026-12-31):

Build order:

1. Window and settings window. **Both done** (2026-12-31): the settings window
   has disks, ROM, speed, full screen, scale factor, integer scaling, nearest,
   renderer, VSync, sound output, show at startup. The Mac's window is
   resizable. The Input tab, click-to-capture and hotkeys are in too: Control
   goes to the Mac, Ctrl+Return full screen, Ctrl+F9 screenshot, Ctrl+F10
   slower, Ctrl+F11 faster, Ctrl+F12 speed limit off/on. Wheel (arrow mode),
   screenshots, full screen with Ctrl+Return, right-click, keycode file and
   both quit box buttons tested; wheel page mode is not (nothing on the test
   disk uses Page keys). Gamepad is in step 5.
   Known: with no ROM found, quitting still warns about damaging the disks.
   A 2047MB disk image works, including writes near its end.
   The PRAM is saved in `~/.config/naga68k/pram` when the Mac shuts down, and
   File > Clear PRAM removes it.
2. Screen resolutions, and 4 and 16 colours. **Done** (2026-12-31): 512x342,
   512x384, 640x360, 640x480, 800x600, 960x540, 1024x576, 1024x768, 1152x864,
   1280x720, all booted on System 6.0.8 and System 4.3. Video memory is 512KB, or 1MB when
   the screen needs more. Black & White, 4, 16 and 256 are chosen in the Mac's
   Monitors control panel; it starts in 256.
3. RAM sizes. **Done** (2026-12-31): 1MB, 4MB, 8MB (default), each booted on
   System 6.0.8, which reports the size chosen.
4. FileWriter. **Done** (2026-12-31): Ports tab, basilisk68k's FileWriter in
   `sdl/` unchanged, fed by the serial chip (`src/SCCEMDEV.c`). Printed a
   TeachText document from System 6.0.8 with Apple's ImageWriter driver on the
   printer port and the modem port. The printer's answers go back to the Mac
   (one byte a tick, with a receive interrupt), so the driver learns there is a
   colour ribbon: a red folder prints in red from the Finder's Print Directory.
5. Polish: gamepad and the rest.

The Mac keeps running when its window loses focus.

Remove `src/OSGLUSDL.c` once the new frontend does what it does.

**Menu:** save settings, clear PRAM, quit, help, about.

**Volumes:** disk list with on/off and drag to reorder (6 drives now), Add,
Create, Remove. The boot tick inserts that disk first. Dropped: floppy tick,
CD-ROM tick and driver, Add CD Drive. Add Folder is hidden until sharing exists.

**Audio/Video:** start as window or full screen; resolution (the list in step
2); scale factor, integer scaling, nearest; VSync; renderer
(OpenGL, Software, Vulkan, falling back if one cannot start); sound output.
Dropped: extra monitors, refresh rate (stays 60Hz), startup chime (the ROM
should play its own; not checked), microphone.

**Input:** keycode file; swap Command and Option; never grab the mouse; mouse
wheel scrolls or moves the cursor; gamepad settings and remapping. The Control
key goes to the Mac: Mini vMac's control mode is removed, its functions moving
to the settings window and hotkeys.

**Ports:** modem and printer port (None or FileWriter) and the FileWriter
folder. Hidden until built: Ethernet, tunnelling, port forwarding, real serial
ports, CUPS. Dropped: scanner, GDB server.
FileWriter is built (step 4); CUPS could follow.

**System:**

- RAM: 1MB, 4MB or 8MB (the most a 24-bit Mac can have). Check 1MB boots.
- Model: "Macintosh II", shown only. CPU: "68020 with FPU", shown only.
- Speed limit: Macintosh 128K, Macintosh II (default), Macintosh IIci,
  Macintosh Llama (4x), Macintosh Cheetah (8x), Macintosh Lightning (16x),
  Unlimited.
- Speed hotkeys, fixed (no setting): Ctrl+F10, F11, F12 as above.
- "Slow down while the Mac is idle" switch.
- ROM file; show the settings window at startup.
- Dropped: ignore illegal memory accesses (Naga emulates all memory), don't use
  CPU when idle (check that Naga rests between frames).

**JIT tab:** gone.

## Speed

The speeds: 1 Mac 128K, 2 Mac II, 3 IIci, 4 to 6 are 4x, 8x and
16x, 7 all out. 1 to 3 change what an instruction costs (`PacedCycleCost`,
`src/PROGMAIN.c`). MacBench 2.0 (bombs with divide by zero at 16x):

| | Processor | Real Mac | Floating Point | Real Mac |
|---|---|---|---|---|
| 128K | 0.32 | 0.33 (estimate; SE 0.37) | | no FPU |
| Mac II | 1.24 | 1.24 | 4.09 | 1.90 |
| IIci | 2.04 | 2.05 | 7.69 | 3.26 |

The real figures are the results MacBench ships. Floating Point is about twice
too fast, because every FPU opcode has the same cost (`DeCodeF`,
`src/M68KITAB.c`). Decided to leave it that way: basilisk68k does not slow the
FPU separately either (its governor only limits instructions per second), and the
FPU is too complicated to slow down arbitrarily. The surcharge that was tried is
dropped.

## Keep in mind

- The video card must not claim to be Apple's (`drHwTFB`): System 4.3 and 5.1
  then drive hardware that is not emulated, and hang.

## Test state (2026-12-30)

Test programs, on System 6.0.8, all run after the last CPU fix:

- `cputest` to `cputest13` fail only on: 030/040 features (`PMOVE`, `CACR` ED),
  `CALLM`/`RTM` (accepted, but they do nothing), M bit.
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
- M bit (see above).
- Address errors (only a crashing program sees these): frame contents, the PC
  after `DBcc`/`JMP`, and `BSR`/`JSR` to an odd address still push the return
  address.
- Three `RTE` stack cases: the missing master stack. `MULL.L` with reserved
  bits set: officially undefined. `MOVEC`: a fault in the test tool.
- One rare leftover, not fixed: a few invalid `F23D` words in user mode raise
  illegal instruction where FS-UAE (no FPU there) expects F-line.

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
7. For the real-program and speed tests, also: the user's own 7.5.3 system disk
   (has MacBench and Apple Personal Diagnostics installed; else `sys7.7z` and
   `MacBench_2_0.sit`), `matlab_student_4_0_0.zip`,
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
