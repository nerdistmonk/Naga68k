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
     known, nor whether a real Mac II does it. MAME's Mac II could tell. The
     game disk's own 1984 system was not tried.
   - Disks like basilisk68k (wanted by the user, go-ahead to build not yet
     given). Today every image acts as a floppy: it can be ejected, even the
     startup disk, and only drag and drop puts it back (no use from a terminal
     file manager).
     - Hard disk by default: marked non-ejectable (drive status byte
       `kDiskInPlace` 8 in `src/SONYEMDV.c`; read in the code, not tried).
     - A **Floppy** tick box per disk in the settings window; only those eject.
     - Hard disks stay in after a restart (`DoMacReset` ejects everything,
       including the restart from a program's `RESET`).
     - Airborne! on a disk not ticked Floppy would restart back into the game.
   - The ASan build exited with code 1 when closed at the "?" disk after a
     System 6.0.8 Restart; the log was lost. Cause unknown. Shut Down not tested
     since the `RESET` change.
   - StuffIt Expander 5.5 on 7.5.3 left files with empty data forks
     (`MacBench_2_0.sit`, the Fortran `.sit`, run at 16x); `unar` on the host
     unpacks both. Not investigated: could be the emulator.
2. **Finish the GUI:** see GUI below.
3. **Later:** shared folders (basilisk68k's ExtFS, no 24-bit support today),
   networking, CUPS printing. Mini vMac's "extension" mechanism
   (`src/GLOBGLUE.c`) is the likely way in. Neither sharing nor networking is
   proven.
4. **Compiler warnings:** build warning-free, as `claude/CLAUDE.md` requires.
   A normal build shows 20: `OSGLUSDL.c` 9, `MINEM68K.c` 8, `M68KITAB.c` 2,
   `SONYEMDV.c` 1.

## GUI

Like basilisk68k's (`src/SDL/` there). The settings window and Mac window are
built (see `claude/completed.md`). Do not copy the old frontend's design. Left:

- Gamepad settings and remapping (Input tab), and any other polish.
- With no ROM found, quitting still warns about damaging the disks.
- Mouse wheel page mode is untested (nothing on the test disk uses Page keys).
- Check that Naga rests between frames when idle.
- Hidden until built: Add Folder (needs sharing), Ethernet, tunnelling, port
  forwarding, real serial ports, CUPS.

Remove `src/OSGLUSDL.c` once the new frontend does what it does.

## Keep in mind

- The video card must not claim to be Apple's (`drHwTFB`): System 4.3 and 5.1
  then drive hardware that is not emulated, and hang.

## Test state

Test programs, on System 6.0.8. `cputest` to `cputest13` rerun 2026-12-31: 10
failures, 4 in `cputest2` and 6 in `cputest3`, the other 11 clean. `fputest2`
to `fputest8` last run 2026-12-30.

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
   `MacBench_2_0.sit`), `matlab_student_4_0_0.zip` and
   `FloatingFractals.sea.hqx`. Make a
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

## Test the GUI

Packages: also `tesseract-ocr sway wtype pipewire pipewire-pulse wireplumber`.

- Use Xvfb and `xdotool` for scripted input. Simulated mouse input under
  headless sway does not work.
- `MacII.ROM` is found in the current directory, so run from a scratch folder:

      Xvfb :87 -screen 0 1600x1100x24 &
      DISPLAY=:87 HOME=$PWD XDG_CONFIG_HOME=$PWD/cfg SDL_AUDIO_DRIVER=dummy \
          naga68k --no-gui

- Settings are lines in `cfg/naga68k/settings`, written before starting:
  `nevergrab 1`, `disk 11 /path` (on, boot), `disk 10 /path`, `ram 8`,
  `resolution 640 x 480`, `printerport 1`, `modemport 1`,
  `filewriterdir /path`. Work on copies of disks.
- The Mac window is centred on the screen: 640x480 starts at 480,310. Capture
  with `import -window root`; `tesseract` finds menu text to click.
- `kill -TERM <pid>` opens the quit box.
- Full screen needs a window manager: run headless sway
  (`WLR_BACKENDS=headless WLR_LIBINPUT_NO_DEVICES=1 WLR_RENDERER=pixman`, inside
  `dbus-run-session` with its own `XDG_RUNTIME_DIR`), start the emulator with
  `SDL_VIDEO_DRIVER=wayland`, press Ctrl+Return with `wtype` and check
  `swaymsg -t get_tree`. For sound, start `pipewire`, `wireplumber` and
  `pipewire-pulse` in the same session first.
- To check what is actually played, set `SDL_AUDIO_DRIVER=disk` and
  `SDL_AUDIO_DISK_OUTPUT_FILE=audio.raw` (16-bit stereo, 44100 Hz).
- To print, copy `:Printing Folder:ImageWriter` from the System 6.0.8 Additions
  floppy into the boot copy's `:System Folder:` with `hcopy -m`, then pick it in
  the Chooser.

## Elsewhere

- basilisk68k's `dev` branch still has two early `src/24bit` commits, older
  than this repository. The user has not said whether to delete the branch.
