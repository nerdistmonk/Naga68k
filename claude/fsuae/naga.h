/* Shared by the FS-UAE generator (C++) and the Naga68k CPU wrapper (C). */
#include <stdint.h>

#define NAGA_MAXW 4096
#define NAGA_VEC 0x00D00000u

struct naga_state {
	uint32_t r[16];
	uint32_t pc, usp, isp, msp, sfc, dfc, cacr, caar;
	uint16_t sr;
};

struct naga_result {
	int exc;          /* exception number, or -1 if none after 200 steps */
	int trace;        /* a trace is still pending */
	uint32_t r[16], usp, ssp;
	uint8_t frame[128];
	int nw;           /* bytes written */
	uint32_t waddr[NAGA_MAXW];
	uint8_t wval[NAGA_MAXW], wold[NAGA_MAXW];
};

#ifdef __cplusplus
extern "C"
#endif
void naga_run(const struct naga_state *in, uint8_t *low, uint8_t *test,
	uint32_t teststart, uint32_t testsize, struct naga_result *out);
