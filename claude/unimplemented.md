# Naga68k: deliberately not implemented

Things left out on purpose. Reopen one only if Mac software turns out to need it.

## M bit (master stack)

The 68020's second supervisor stack is not emulated. It fails some CPU tests
(`cputest3`, part of FS-UAE's `BASIC` set, and three `RTE` stack cases).

Checked 2026-12-31: a throwaway copy of the source printed each time
`m68k_setSR` turned M on. It fired for `cputest3` (which sets it on purpose)
and never for `cputest`, `fputest2`, `fputest4`, or System 7.5.3 with its desk
accessories, MATLAB, Floating Fractals and MacBench 2.0 (15 million checks).
The user is satisfied that the CPU and FPU behave well enough for Mac use.
