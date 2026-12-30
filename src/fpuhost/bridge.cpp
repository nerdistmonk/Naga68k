/*
	C entry points for the FPU in src/fpu.

	You can redistribute this file and/or modify it under the terms
	of version 2 of the GNU General Public License as published by
	the Free Software Foundation.
*/

#include "newcpu.h"
#include "fpu/fpu.h"

struct fpu_cpu_regs regs;

void FPU_Reset(uint32_t *cpu_regs)
{
	regs.regs = cpu_regs;
	fpu_init(false); /* 68881, not the 68040's */
}

void FPU_Arithmetic(uint32_t opcode, uint32_t extra)
{
	fpuop_arithmetic(opcode, extra);
}

void FPU_Scc(uint32_t opcode, uint32_t extra) { fpuop_scc(opcode, extra); }

void FPU_DBcc(uint32_t opcode, uint32_t extra) { fpuop_dbcc(opcode, extra); }

void FPU_Bcc(uint32_t opcode, uint32_t pc, uint32_t disp)
{
	fpuop_bcc(opcode, pc, disp);
}

void FPU_Trapcc(uint32_t opcode, uint32_t oldpc, uint32_t extra)
{
	fpuop_trapcc(opcode, oldpc, extra);
}

void FPU_Save(uint32_t opcode) { fpuop_save(opcode); }

void FPU_Restore(uint32_t opcode) { fpuop_restore(opcode); }
