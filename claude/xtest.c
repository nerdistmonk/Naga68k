/*
 * X flag after ASL.L/ASR.L must survive a CMP, which leaves X alone.
 * From the repository root:
 *   gcc -Isrc -Isrc/cfg claude/xtest.c src/MINEM68K.c src/M68KITAB.c -o xtest
 */
#include <stdio.h>
#include <string.h>

#include "PICOMMON.h"
#include "MINEM68K.h"

GLOBALFUNC ui5b MMDV_Access(ATTep p, ui5b Data,
	blnr WriteMem, blnr ByteSize, CPTR addr)
{
	(void)p; (void)Data; (void)WriteMem; (void)ByteSize; (void)addr;
	return 0;
}
GLOBALFUNC blnr MemAccessNtfy(ATTep pT) { (void)pT; return falseblnr; }
GLOBALPROC customreset(void) { }

static unsigned char mem[0x10000];
static ATTer att;
static ui3b ipl;

static unsigned run(unsigned shift, unsigned long start)
{
	const unsigned short code[] = {
		0x203C, start >> 16, start & 0xFFFF, /* MOVE.L #start,D0 */
		0x7200, 0x7400,                      /* MOVEQ #0,D1 / D2 */
		shift,                               /* AS?.L #1,D0 */
		0xB481,                              /* CMP.L D1,D2 */
		0x7600,                              /* MOVEQ #0,D3 */
		0xD781,                              /* ADDX.L D1,D3 */
		0x21C3, 0x2000,                      /* MOVE.L D3,$2000.W */
		0x60FE                               /* BRA * */
	};
	size_t i;

	memset(mem, 0, sizeof(mem));
	mem[2] = 0x80; /* stack $8000 */
	mem[6] = 0x10; /* start $1000 */
	for (i = 0; i < sizeof(code) / 2; i++) {
		mem[0x1000 + 2 * i] = code[i] >> 8;
		mem[0x1001 + 2 * i] = code[i] & 0xFF;
	}
	SetHeadATTel(&att);
	m68k_reset();
	m68k_go_nCycles(100000);
	return mem[0x2003];
}

int main(void)
{
	unsigned l, r;

	att.Access = kATTA_readwritereadymask;
	att.usemask = sizeof(mem) - 1;
	att.usebase = mem;
	MINEM68K_Init(&ipl);
	l = run(0xE388, 0x80000000UL); /* LSL.L is the control */
	printf("LSL.L X=%u (want 1)\n", l);
	l = run(0xE380, 0x80000000UL);
	r = run(0xE280, 0x00000001UL);
	printf("ASL.L X=%u (want 1)\nASR.L X=%u (want 1)\n", l, r);
	return !(l == 1 && r == 1);
}
