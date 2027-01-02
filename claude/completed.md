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

## Old games and sound (2027-01-01)

System 4.3, Monitors at 2 colours, audio recorded to a file. No extra "old Mac
sound" option is needed.

- Lode Runner 1.0: sound in a real game (not heard in the demo). The game writes
  neither the sound chip nor the VIA itself; the ROM drives the chip.
- Airborne!: sound on its title screen.
- Airborne! froze on Quit: it runs `RESET` to restart the Mac, which brought the
  ROM overlay back over the running game. A `RESET` from RAM now restarts the
  Mac (all disks ejected, as with the emulator's own reset).
- Disks now work like basilisk68k: hard disks by default (the Mac cannot eject
  them), a **Floppy** tick per disk, an ejected floppy goes back after five
  seconds, and disks stay in over a restart. Checked on 6.0.8: floppy to Trash
  came back, Eject left the hard disk usable, Restart and Shut Down worked.
- Hard disks have their own icon, drawn for Naga: an open drive seen from above
  (`my_hd_icon`, `src/ROMEMDEV.c`). Floppy-ticked disks look as before. Checked
  on 6.0.8 and 7.5.3.
- Floppies have a **Locked** tick box, as in basilisk68k. The image is opened
  read-only; a file Linux won't let us write shows ticked and greyed out.
  Checked on 6.0.8 with the ASan build. A locked floppy with no Desktop file
  (a new blank one) makes the Finder ask to unlock it every time it goes back
  in.
- Through the Looking Glass: plays correctly; wrote nothing to the sound chip
  during several moves, so probably silent there. Garbled in colour, as
  expected of a 1984 program.

## Fortran on Absoft MacFortran 2.4 (2027-01-01)

Run on System 6.0.8 at Mac II speed, compiled with no options.

- Integer answers exact; double precision good to about 14 digits.
- A single-precision running sum of 1/I to 10000 gives 9.78664, not 9.78761.
  This is the compiler's library (`f77.rl`), not the emulator: its addition
  rounds on the first two dropped bits only and ignores the rest.
- Not tested: the 68881 option. "Overlay not found: SPOOL.SUB" appears when a
  program exits; cause not checked (`00000000` holds the output).
- The upload is a compressed Disk Copy 6 image (ADC): convert it on the host.
- Absoft Fortran 77 4.2 installs from its four floppies on 7.5.3, but its MPW
  Shell and compiler are PowerPC only.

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
- System 2.1 and 3.3 do not start on a Mac II (bomb ID 02).

## GUI (2026-12-31)

Like basilisk68k's (`src/SDL/` there): a settings window at startup, settings
saved between runs. The Mac's resolution is picked there; the window's size is
separate, and resizing it only scales the picture. Colour depth is set in the
Mac's Monitors control panel. The Mac keeps running when its window loses
focus. Design decided with the user, tab by tab.

- **Menu:** start, save settings, clear PRAM, quit, keyboard shortcuts, about.
  The PRAM is saved in `~/.config/naga68k/pram` when the Mac shuts down.
- **Volumes:** disk list (6 drives) with on/off and drag to reorder, Add,
  Create, Remove. The boot tick inserts that disk first. A 2047MB disk image
  works, including writes near its end.
- **Audio/Video:** window or full screen, resolution, integer scaling, nearest,
  renderer (falls back if one cannot start), VSync, sound output.
- **Resolutions:** 512x342, 512x384, 640x360, 640x480, 800x600, 960x540,
  1024x576, 1024x768, 1152x864, 1280x720, all booted on System 6.0.8 and 4.3.
  Video memory is 512KB, or 1MB when the screen needs more. Black & White, 4,
  16 and 256 colours; the Mac starts in 256.
- **Input:** keycode file, swap Command and Option, never grab the mouse, wheel
  scrolls or moves the cursor, click to capture. Control goes to the Mac: Mini
  vMac's control mode is gone.
- **Hotkeys, fixed:** Ctrl+Return full screen, Ctrl+F9 screenshot, Ctrl+F10
  slower, Ctrl+F11 faster, Ctrl+F12 speed limit off/on.
- Tested: wheel arrow mode, screenshots, Ctrl+Return, right-click, keycode
  file, both quit box buttons.
- **Ports:** modem and printer port (None or FileWriter) and the FileWriter
  folder.
- **System:** RAM 1MB, 4MB or 8MB (default; the most a 24-bit Mac can have),
  each booted on System 6.0.8; model and CPU shown only; speed limit; slow down
  while idle; ROM file; show settings at startup.

## Gamepad

Ported from basilisk68k (`src/SDL/gamepad_*`): `sdl/gamepad*.{h,cpp}`, with the
Gamepad section of the Input tab and the Remap Controller window. A gamepad
sends Mac keys, the mouse button or Control-click; a stick or the D-pad can move
the pointer, by speed or by position. Bindings are saved per controller.

The user tried a real SNES pad (2027-01-02): works well.

Tested with an SDL virtual pad on System 6.0.8: remap and save,
face buttons and D-pad keys in Key Caps, mouse button, Control-click, all three
uses of the pointer, release on focus loss and on unplugging.

## FileWriter printing (2026-12-31)

basilisk68k's FileWriter, copied unchanged into `sdl/`, fed by the serial chip
(`src/SCCEMDEV.c`). Printed a TeachText document from System 6.0.8 with Apple's
ImageWriter driver on both ports. The printer's answers go back to the Mac (one
byte a tick, with a receive interrupt), so the driver learns there is a colour
ribbon: a red folder prints in red from the Finder's Print Directory.

## Print to CUPS (2027-01-02)

As basilisk68k: the pages of a job are sent with `lp`, one job per page, to the
printer chosen on the Ports tab, then deleted; a page `lp` refuses stays in the
FileWriter folder. The job ends when the ImageWriter driver drops DTR (WR5);
a channel reset or quitting also ends it. `lp` runs on its own thread.
Tested with Print Directory from 608 to a cups-pdf printer (also under ASan),
and with CUPS stopped (page kept).

## Speed (2026-12-31)

1 Mac 128K, 2 Mac II (default), 3 IIci, 4 to 6 are 4x, 8x and 16x, 7 all out.
1 to 3 change what an instruction costs (`PacedCycleCost`, `src/PROGMAIN.c`).
MacBench 2.0 (bombs with divide by zero at 16x); the real figures are the
results it ships:

| | Processor | Real Mac | Floating Point | Real Mac |
|---|---|---|---|---|
| 128K | 0.32 | 0.33 (estimate; SE 0.37) | | no FPU |
| Mac II | 1.24 | 1.24 | 4.09 | 1.90 |
| IIci | 2.04 | 2.05 | 7.69 | 3.26 |

## Error pop-ups

Messages are shown in their own window (`Alert_Show`, `sdl/imgui_app.cpp`)
instead of being drawn on the Mac's screen. A missing or short ROM offers only
Quit, so a ROM can no longer be dropped on the window. ROM checksum messages
cannot appear while `CheckRomCheckSum` is 0.

## Shared folder (2027-01-02)

A Linux folder appears as an ejectable HFS floppy named after it ("Add
Folder..." in the disks pane, or `folder /path` in the settings). It is built
at startup, sized to its contents plus 100MB, up to 6000 items and under 2GB.
Code: `sdl/hfs.c` (writes and reads HFS), `sdl/folderdisk.c` (copy-back).

Changes reach Linux only on eject or Shut Down; the disk then comes back with
whatever Linux holds. Safety rules:

- Mac deletes go to `.macos/trash/`.
- Changed on both sides: Linux keeps its file; the Mac's is "name (from Mac)".
- Erased or unreadable disk: nothing changes; it is saved in `.macos/`.
- Copy-back fails: the disk is not rebuilt, so ejecting again retries. A copy
  is saved in `.macos/`, or failing that the home folder.
- Not ejected (window closed or reset): no deletes or renames.

Resource forks and type/creator are kept in `.macos/meta/`, as basilisk68k
does. Checked on System 6.0.8 (mount, Duplicate, Trash, eject, reinsert with a
new Linux file, Shut Down) and by `sh claude/foldertest.sh`.

## Disk and idle checks (2027-01-02)

System 6.0.8, disk tests on the ASan build (leak check off), no errors:

- **Floppy** tick set in the settings window; a blank floppy with the boot tick
  was passed over, mounted, trashed and came back.
- An image dragged onto the window mounted; floppies stayed in over Restart.
- Closed at the "?" disk with only a blank floppy: exit 0. An earlier exit
  code 1 there (old disk code, no log) did not come back.
- Quit without ejecting the shared folder: the warning showed and a duplicated
  file arrived as "(from Mac)".
- Idle at the Finder (release build, one core, on Xvfb): 20-28% at IIci, Mac II,
  4x, 16x and all out; all out with "slow down while idle" off, 101%.

