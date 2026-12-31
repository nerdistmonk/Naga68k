/*
	FPUGLUE.h

	The CPU core's side of FPUBRIDG.h, included by MINEM68K.c.

	You can redistribute this file and/or modify it under the terms
	of version 2 of the GNU General Public License as published by
	the Free Software Foundation.
*/

uint32_t CPU_GetByte(uint32_t addr) { return get_byte(addr) & 0xFF; }
uint32_t CPU_GetWord(uint32_t addr) { return get_word(addr) & 0xFFFF; }
uint32_t CPU_GetLong(uint32_t addr) { return get_long(addr); }
void CPU_PutByte(uint32_t addr, uint32_t v) { put_byte(addr, v & 0xFF); }
void CPU_PutWord(uint32_t addr, uint32_t v) { put_word(addr, v & 0xFFFF); }
void CPU_PutLong(uint32_t addr, uint32_t v) { put_long(addr, v); }
uint32_t CPU_NextWord(void) { return nextiword() & 0xFFFF; }
uint32_t CPU_NextLong(void) { return nextilong(); }
uint32_t CPU_GetPC(void) { return m68k_getpc(); }

void CPU_SetPC(uint32_t pc)
{
	if (0 != (pc & 1)) {
		AddressError(pc, m68k_getpc());
	} else {
		m68k_setpc(pc);
	}
}

uint32_t CPU_IndexedEA(uint32_t base, uint32_t dp)
{
	UnusedParam(dp);
	m68k_setpc(m68k_getpc() - 2); /* get_disp_ea reads dp itself */
	return get_disp_ea(base);
}

void CPU_LineF(void) { Exception(0xB); }

void CPU_Exception(int nr, uint32_t instruction_addr)
{
	V_regs.ExcAddr = instruction_addr;
	Exception(nr);
}

LOCALFUNC ui4r FPU_Opcode(void)
{
	return ((ui4r)(V_regs.CurDecOpY.v[0].AMd) << 8)
		| V_regs.CurDecOpY.v[0].ArgDat;
}

LOCALIPROC DoCodeFPU_dflt(void)
{
	DoCodeFdefault();
}

LOCALIPROC DoCodeFPU_md60(void)
{
	ui4r opcode = FPU_Opcode();

	FPU_Arithmetic(opcode, CPU_NextWord());
}

LOCALIPROC DoCodeFPU_Scc(void)
{
	ui4r opcode = FPU_Opcode();

	FPU_Scc(opcode, CPU_NextWord());
}

/* the FPU sets the PC itself, so see whether it went to the branch target */
LOCALPROC FPU_TraceBranch(CPTR target)
{
	if (m68k_getpc() == target) {
		TraceFlow();
	}
}

LOCALIPROC DoCodeFPU_DBcc(void)
{
	ui4r opcode = FPU_Opcode();
	ui5r extra = CPU_NextWord();
	CPTR pc = m68k_getpc();
	ui5r disp = do_get_mem_word(V_pc_p);

	FPU_DBcc(opcode, extra);
	FPU_TraceBranch(pc + (ui5r)(si5r)(si4b)disp);
}

/* the decoder sends all of mode 7 here, including FScc to (xxx).W and .L */
LOCALIPROC DoCodeFPU_Trapcc(void)
{
	ui4r opcode = FPU_Opcode();
	ui4r thereg = opcode & 7;

	if (thereg < 2) {
		DoCodeFPU_Scc();
	} else if (thereg > 4) {
		DoCodeFdefault();
	} else {
		CPTR oldpc = m68k_getpc();
		ui4r condition = CPU_NextWord();

		if (2 == thereg) {
			(void) nextiword();
		} else if (3 == thereg) {
			(void) nextilong();
		}
		FPU_Trapcc(opcode, oldpc, condition);
	}
}

LOCALIPROC DoCodeFPU_FBccW(void)
{
	ui4r opcode = FPU_Opcode();
	CPTR pc = m68k_getpc();
	ui5r disp = CPU_NextWord();

	FPU_Bcc(opcode, pc, disp);
	FPU_TraceBranch(pc + (ui5r)(si5r)(si4b)disp);
}

LOCALIPROC DoCodeFPU_FBccL(void)
{
	ui4r opcode = FPU_Opcode();
	CPTR pc = m68k_getpc();
	ui5r disp = nextilong();

	FPU_Bcc(opcode, pc, disp);
	FPU_TraceBranch(pc + disp);
}

/* FSAVE and FRESTORE are privileged and allow fewer addressing modes */
LOCALFUNC blnr FPU_StateAllowed(ui4r opcode, ui4r autoMode, ui4r maxPCReg)
{
	ui4r themode = (opcode >> 3) & 7;
	ui4r thereg = opcode & 7;

	if (! ((2 == themode) || (autoMode == themode)
		|| (5 == themode) || (6 == themode)
		|| ((7 == themode) && (thereg <= maxPCReg))))
	{
		DoCodeFdefault();
		return falseblnr;
	}
	if (0 == V_regs.s) {
		BackupPC();
		Exception(8);
		return falseblnr;
	}
	return trueblnr;
}

LOCALIPROC DoCodeFPU_Save(void)
{
	ui4r opcode = FPU_Opcode();

	if (FPU_StateAllowed(opcode, 4, 1)) {
		FPU_Save(opcode);
	}
}

LOCALIPROC DoCodeFPU_Restore(void)
{
	ui4r opcode = FPU_Opcode();

	if (FPU_StateAllowed(opcode, 3, 3)) {
		FPU_Restore(opcode);
	}
}
