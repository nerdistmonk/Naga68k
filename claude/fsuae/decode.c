/* Prints, for each of the 65536 opcodes, 1 if Naga68k decodes it as an
   instruction. */
#include <stdio.h>
#include "PICOMMON.h"
#include "M68KITAB.h"

int main(void)
{
	static DecOpR t[65536];
	int i;

	M68KITAB_setup(t);
	for (i = 0; i < 65536; i++) {
		/* second column: everything the CPU is told about the opcode */
		unsigned long h = 0;
		const unsigned char *p = (const unsigned char *)&t[i];
		size_t k;

		for (k = 0; k < sizeof(t[i]); k++) {
			h = h * 131 + p[k];
		}
		printf("%d %lu\n", t[i].x.MainClas != kIKindIllegal, h);
	}
	return 0;
}
