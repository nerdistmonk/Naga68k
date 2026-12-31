/*
	Interface between Mini vMac's CPU core (C) and the FPU in src/fpu (C++).

	You can redistribute this file and/or modify it under the terms
	of version 2 of the GNU General Public License as published by
	the Free Software Foundation.
*/

#ifndef FPUBRIDG_H
#define FPUBRIDG_H

#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/* FPU, called by the CPU core */
void FPU_Reset(uint32_t *cpu_regs); /* D0-D7, A0-A7 */
void FPU_Arithmetic(uint32_t opcode, uint32_t extra);
void FPU_Scc(uint32_t opcode, uint32_t extra);
void FPU_DBcc(uint32_t opcode, uint32_t extra);
void FPU_Bcc(uint32_t opcode, uint32_t pc, uint32_t disp);
void FPU_Trapcc(uint32_t opcode, uint32_t oldpc, uint32_t extra);
void FPU_Save(uint32_t opcode);
void FPU_Restore(uint32_t opcode);

/* CPU core, called by the FPU */
uint32_t CPU_GetByte(uint32_t addr);
uint32_t CPU_GetWord(uint32_t addr);
uint32_t CPU_GetLong(uint32_t addr);
void CPU_PutByte(uint32_t addr, uint32_t v);
void CPU_PutWord(uint32_t addr, uint32_t v);
void CPU_PutLong(uint32_t addr, uint32_t v);
uint32_t CPU_NextWord(void);
uint32_t CPU_NextLong(void);
uint32_t CPU_GetPC(void);
void CPU_SetPC(uint32_t pc);
/* a taken FBcc or FDBcc, for T0 trace */
void CPU_TraceFlow(void);
/* the extension word dp has already been fetched */
uint32_t CPU_IndexedEA(uint32_t base, uint32_t dp);
void CPU_LineF(void);
void CPU_Exception(int nr, uint32_t instruction_addr);

#ifdef __cplusplus
}
#endif

#endif
