# Naga68k plan

A 24-bit Macintosh II emulator for Linux, cut down from Mini vMac.

## Layout

- `src/`: emulator. `src/cfg/` holds the frozen build settings.
- `sdl/`: the new frontend (empty so far).
- `claude/`: this plan and test tools.

## Open

- Replace Mini vMac's FPU with basilisk68k's (needs an adapter).
- Frontend and settings window in `sdl/`, replacing `src/OSGLUSDL.c`.
- RAM size, screen size and depth are fixed at build time.
- CPU: M bit (master stack) and T0 trace are not implemented.
- Shared folders and Ethernet: none yet.
- Untested: System 4.3, System 7, Through the Looking Glass, sound, speed.
- Compiler warnings remain.

## Test state (2026-12-30, System 6.0.8)

`cputest` to `cputest6` fail only on: two FPU checks (`FRESTORE`), 030/040/060
features, `CALLM`/`RTM` (valid on a 68020), the M bit and T0 trace.
`fputest2` to `fputest6` fail widely (FPSR bits, rounding, packed decimal).

## Notes

- Build: `cmake -S . -B build && cmake --build build` (needs SDL3).
- Tests: see the top of `claude/run.sh`.
- FS-UAE's source (in `nerdistmonk/MonkDevKit`) is the reference for CPU and
  FPU behaviour.
- No ROMs or Apple disks in the repository.
- Never kill the emulator while a Mac is running; shut down inside the Mac.
