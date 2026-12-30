/* Included by cputest.cpp: compares Naga68k with each test the generator keeps. */
#include <map>
#include <string>
#include "naga.h"

static struct naga_state naga_in;
static struct naga_result naga_out;
static int naga_ahstart;
static uae_u32 naga_end_ssp, naga_startpc;
static unsigned long long naga_total, naga_bad;

struct naga_diff { unsigned long long n; std::string example; };
static std::map<std::string, naga_diff> naga_diffs;

static void naga_report(void)
{
	printf("NAGA compared %llu, different %llu\n", naga_total, naga_bad);
	for (auto &d : naga_diffs)
		printf("NAGA %-28s %10llu  %s\n", d.first.c_str(), d.second.n, d.second.example.c_str());
	fflush(stdout);
}

static uae_u8 *naga_host(uae_u32 a)
{
	if (a < 0x8000) return low_memory ? low_memory + a : NULL;
	if (a - test_memory_start < (uae_u32)test_memory_size) return test_memory + (a - test_memory_start);
	return NULL;
}

static void naga_pre(void)
{
	static bool init;
	if (!init) {
		atexit(naga_report);
		init = true;
	}
	for (int i = 0; i < 16; i++) naga_in.r[i] = regs.regs[i];
	naga_in.pc = naga_startpc = regs.pc;
	naga_in.usp = regs.usp;
	naga_in.isp = regs.isp;
	naga_in.msp = regs.msp;
	naga_in.sfc = regs.sfc;
	naga_in.dfc = regs.dfc;
	naga_in.cacr = regs.cacr;
	naga_in.caar = regs.caar;
	naga_in.sr = regs.sr;
	naga_ahstart = ahcnt_current;
	naga_run(&naga_in, low_memory, test_memory, test_memory_start, test_memory_size, &naga_out);
}

static void naga_check(const TCHAR *name, int size)
{
	char what[64] = "", detail[512];
	uae_u32 got = 0, want = 0;
	const struct naga_result &o = naga_out;
	bool traced = trace_store_pc != 0xffffffff;
	int exc = traced ? 9 : test_exception;
	int fsize = traced ? 12 : exception_stack_frame_size;

#define NDIFF(w, g, e) do { if (!what[0] && (uae_u32)(g) != (uae_u32)(e)) { snprintf(what, sizeof what, "%s", w); got = (g); want = (e); } } while (0)

	naga_total++;
	NDIFF("exception", o.exc, exc);
	if (traced) {
		NDIFF("trace frame SR", (o.frame[0] << 8) | o.frame[1], trace_store_sr);
		NDIFF("trace frame PC", gl((uae_u8 *)o.frame + 2), trace_store_pc);
		NDIFF("trace frame format", (o.frame[6] << 8) | o.frame[7], 0x2024);
	} else {
		uae_u8 *f = test_memory + test_memory_size + EXTRA_RESERVED_SPACE - fsize;
		/* regs.sr, not f[]: the test core does not refresh it before building the frame */
		NDIFF("SR", (o.frame[0] << 8) | o.frame[1], regs.sr);
		NDIFF("frame PC", gl((uae_u8 *)o.frame + 2), gl(f + 2));
		NDIFF("frame format", (o.frame[6] << 8) | o.frame[7], (f[6] << 8) | f[7]);
		for (int i = 8; i < fsize && i < (int)sizeof o.frame; i++)
			NDIFF("frame other", o.frame[i], f[i]);
		NDIFF("stack pointer", o.ssp + fsize, naga_end_ssp);
		NDIFF("trace pending", o.trace, flag_SPCFLAG_DOTRACE && (regs.t1 || regs.t0) &&
			(test_exception == 5 || test_exception == 6 || test_exception == 7 || (test_exception >= 32 && test_exception <= 47)));
	}
	for (int i = 0; i < 15; i++) {
		char r[8];
		snprintf(r, sizeof r, "%c%d", i < 8 ? 'D' : 'A', i & 7);
		NDIFF(r, o.r[i], regs.regs[i]);
	}
	NDIFF("USP", o.usp, regs.regs[15]);

	for (int i = 0; i < o.nw; i++) {
		if (o.waddr[i] - o.ssp < (uae_u32)fsize) continue;
		uae_u8 *p = naga_host(o.waddr[i]);
		NDIFF("memory", o.wval[i], *p);
	}
	for (int i = naga_ahstart; i < ahcnt_current; i++) {
		int n = ahist[i].size == sz_byte ? 1 : ahist[i].size == sz_word ? 2 : 4;
		for (int b = 0; b < n; b++) {
			uae_u32 a = ahist[i].addr + b;
			uae_u8 old = ahist[i].oldval >> (8 * (n - 1 - b));
			uae_u8 *p = naga_host(a);
			int k = 0;
			if (!p || a - o.ssp < (uae_u32)fsize) continue;
			while (k < o.nw && o.waddr[k] != a) k++;
			if (k == o.nw) NDIFF("memory not written", old, *p);
		}
	}
#undef NDIFF

	if (!what[0]) return;
	naga_bad++;
	char key[96];
	snprintf(key, sizeof key, "%s.%c %s", name, size == 6 ? 'B' : size == 4 ? 'W' : size == 0 ? 'L' : '-', what);
	naga_diff &d = naga_diffs[key];
	if (!d.n++) {
		uae_u8 *c = naga_host(naga_startpc);
		snprintf(detail, sizeof detail, "code %02x%02x %02x%02x %02x%02x SR %04x exc %d/%d got %08x want %08x",
			c[0], c[1], c[2], c[3], c[4], c[5], naga_in.sr, o.exc, exc, got, want);
		d.example = detail;
	}
}
