/* Runs one test instruction on Naga68k's CPU. The CPU source is included so
   that its static state can be set and read. Memory is read directly; writes
   go through MMDV_Access, which logs them so that they can be undone. */
#include <stdlib.h>
#include <stdio.h>
#include <string.h>
#include <setjmp.h>
#include <signal.h>
#include "MINEM68K.c"
#include "naga.h"

static uint8_t vecmem[0x10000];
static uint8_t *lowp, *testp;
static uint32_t tstart, tsize;
static struct naga_result *res;
static ATTer att[4];
static ui3b ipl;
static sigjmp_buf crashed;

static void on_crash(int sig) { (void) sig; siglongjmp(crashed, 1); }

static uint8_t *host(uint32_t a)
{
	if (a < 0x8000) return lowp + a;
	if (a - tstart < tsize) return testp + (a - tstart);
	return 0;
}

static void wr(uint32_t a, uint8_t v)
{
	uint8_t *p = host(a);
	int i;
	if (!p) return;
	for (i = 0; i < res->nw && res->waddr[i] != a; i++) {}
	if (i == res->nw) {
		if (res->nw == NAGA_MAXW) return;
		res->waddr[i] = a;
		res->wold[i] = *p;
		res->nw++;
	}
	*p = v;
}

ui5b MMDV_Access(ATTep p, ui5b Data, blnr WriteMem, blnr ByteSize, CPTR addr)
{
	(void) p;
	if (WriteMem) {
		if (ByteSize) {
			wr(addr, Data);
		} else {
			wr(addr, Data >> 8);
			wr(addr + 1, Data);
		}
	}
	return 0;
}

blnr MemAccessNtfy(ATTep p) { (void) p; return falseblnr; }

static void map(int i, uint32_t mask, uint32_t value, uint32_t use, uint8_t *base, int write)
{
	att[i].Next = &att[i + 1];
	att[i].cmpmask = mask;
	att[i].cmpvalu = value;
	att[i].usemask = use;
	att[i].usebase = base;
	att[i].Access = kATTA_readreadymask | (write ? kATTA_mmdvmask : 0);
}

void naga_run(const struct naga_state *in, uint8_t *low, uint8_t *test,
	uint32_t teststart, uint32_t testsize, struct naga_result *out)
{
	static int init;
	int i, step;

	if (!init) {
		MINEM68K_Init(&ipl);
		init = 1;
	}
	lowp = low; testp = test; tstart = teststart; tsize = testsize; res = out;
	out->nw = 0;
	out->exc = -1;

	map(0, 0xFFFF8000, 0, 0x7FFF, low, 1);
	map(1, ~(testsize - 1), teststart, testsize - 1, test, 1);
	map(2, 0xFFFF0000, NAGA_VEC, 0xFFFF, vecmem, 0);
	att[3].Next = 0;
	att[3].cmpmask = 0;
	att[3].cmpvalu = 0;
	att[3].usemask = 0;
	att[3].usebase = vecmem;
	att[3].Access = 0;

	V_pc_p = V_regs.fakeword;
	V_regs.pc_pLo = V_regs.fakeword;
	V_pc_pHi = V_regs.fakeword + 2;
	V_regs.pc = 0;
	SetHeadATTel(&att[0]);

	for (i = 0; i < 16; i++) V_regs.regs[i] = in->r[i];
	V_regs.usp = in->usp;
	V_regs.isp = in->isp;
	V_regs.msp = in->msp;
	V_regs.vbr = 0;
	V_regs.sfc = in->sfc;
	V_regs.dfc = in->dfc;
	V_regs.cacr = in->cacr;
	V_regs.caar = in->caar;
	V_regs.t1 = (in->sr >> 15) & 1;
	V_regs.t0 = (in->sr >> 14) & 1;
	V_regs.s = (in->sr >> 13) & 1;
	V_regs.m = (in->sr >> 12) & 1;
	V_regs.intmask = (in->sr >> 8) & 7;
	m68k_setCR(in->sr);
	m68k_areg(7) = !V_regs.s ? in->usp : V_regs.m ? in->msp : in->isp;
	V_regs.TracePending = falseblnr;
	V_regs.ExternalInterruptPending = falseblnr;
	V_regs.MoreCyclesToGo = 0;
	V_MaxCyclesToGo = 0;
	m68k_setpc(in->pc);

	if (sigsetjmp(crashed, 1)) {
		out->exc = -2; /* the CPU core itself crashed */
		goto done;
	}
	signal(SIGSEGV, on_crash);
	signal(SIGFPE, on_crash);
	signal(SIGILL, on_crash);

	for (step = 0; step < 200; step++) {
		V_regs.ResidualCycles = 0;
		V_regs.ExternalInterruptPending = falseblnr;
		if (V_regs.TracePending) {
			V_regs.TracePending = falseblnr;
			Exception(9);
		} else {
			m68k_go_nCycles(1);
		}
		if (m68k_getpc() - NAGA_VEC < 0x400) {
			out->exc = (m68k_getpc() - NAGA_VEC) / 4;
			break;
		}
	}

done:
	signal(SIGSEGV, SIG_DFL);
	signal(SIGFPE, SIG_DFL);
	signal(SIGILL, SIG_DFL);
	out->trace = V_regs.TracePending;
	for (i = 0; i < 16; i++) out->r[i] = V_regs.regs[i];
	out->usp = V_regs.s ? V_regs.usp : m68k_areg(7);
	out->ssp = m68k_areg(7);
	for (i = 0; i < (int) sizeof(out->frame); i++) {
		uint8_t *p = host(out->ssp + i);
		out->frame[i] = p ? *p : 0;
	}
	for (i = 0; i < out->nw; i++) {
		uint8_t *p = host(out->waddr[i]);
		out->wval[i] = *p;
		*p = out->wold[i];
	}
}
