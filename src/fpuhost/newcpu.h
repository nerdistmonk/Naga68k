/* What src/fpu expects from basilisk68k's CPU, mapped onto Mini vMac's. */

#ifndef FPUHOST_NEWCPU_H
#define FPUHOST_NEWCPU_H

#include "sysdeps.h"
#include "FPUBRIDG.h"

struct fpu_cpu_regs {
	uae_u32 *regs;
};
extern struct fpu_cpu_regs regs;

#define m68k_dreg(r, num) ((r).regs[(num)])
#define m68k_areg(r, num) (((r).regs + 8)[(num)])

static inline uaecptr m68k_getpc(void) { return CPU_GetPC(); }
static inline void m68k_setpc(uaecptr pc) { CPU_SetPC(pc); }
static inline uae_u32 next_iword(void) { return CPU_NextWord(); }
static inline uae_u32 next_ilong(void) { return CPU_NextLong(); }
static inline uae_u32 get_disp_ea_020(uae_u32 base, uae_u32 dp)
	{ return CPU_IndexedEA(base, dp); }
static inline void op_illg(uae_u32) { CPU_LineF(); }
static inline void Exception(int nr, uaecptr oldpc) { CPU_Exception(nr, oldpc); }
static inline void check_t0_trace(void) { CPU_TraceFlow(); }

#endif
