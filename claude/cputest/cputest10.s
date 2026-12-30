| TST.B with the sources the 68020 adds: PC-relative and immediate.
| Results live at A5-400 (a4):
|   0 'B68KCPUA'  8 status  12 handler continue address
|  32+4*n result slot n: NZVC, or 0x100 if the instruction was illegal
	.text
	.globl	start
start:
	lea	-400(%a5),%a4
	move.l	#0x42363848,%d0		| 'B68K' built at run time
	addq.l	#3,%d0
	move.l	%d0,(%a4)
	move.l	#0x43505540,%d0		| 'CPUA'
	addq.l	#1,%d0
	move.l	%d0,4(%a4)
	move.l	#0x52554E20,8(%a4)	| 'RUN '

	movec	%vbr,%a3
	move.l	0x10(%a3),-(%sp)
	lea	handler(%pc),%a0
	move.l	%a0,0x10(%a3)		| illegal instruction

	| \slot: first result slot; \words: the instruction
	.macro	case slot, words:vararg
	lea	2f(%pc),%a0
	move.l	%a0,12(%a4)
	moveq	#0,%d7
	moveq	#0,%d0
	move.w	#0,%ccr
	.short	\words
	move.w	%ccr,%d7
	and.l	#15,%d7
	bra.s	3f
2:	move.l	#0x100,%d7
3:	move.l	%d7,32+\slot*4(%a4)
	.endm

	| '.' is the extension word, which PC-relative offsets count from
	case	0, 0x4A3A, negative-.		| TST.B (negative,PC)
	bra.s	6f
negative:	.byte	0x80			| near enough for an 8-bit offset
zero:		.byte	0
6:
	case	1, 0x4A3B, (zero-.)&0xff	| TST.B (zero,PC,D0.W)
	case	2, 0x4A3C, 0x0080		| TST.B #$80
	case	3, 0x4A3C, 0x0000		| TST.B #0

	move.l	(%sp)+,0x10(%a3)
	move.l	#0x444F4E31,8(%a4)	| 'DON1'
	move.l	0x16a,%d5
	add.l	#3600,%d5		| up to 60 s for the host's 'GO!!'
4:	cmp.l	#0x474F2121,8(%a4)
	beq	5f
	cmp.l	0x16a,%d5
	bhi	4b
5:	.short	0xA9F4			| _ExitToShell

handler:
	move.l	12(%a4),2(%sp)
	rte
