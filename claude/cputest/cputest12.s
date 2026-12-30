| Invalid addressing modes must raise illegal instruction (vector 4), also
| while tracing. CALLM's are left out: running one can crash the Mac.
| Results live at A5-400 (a4):
|   0 'B68KCPUC'  8 status  12 handler continue address
|  32+4*n result slot n: vector taken, or 0 if the opcode just ran
|  72 SR and 76 PC - opcode address stacked by the traced case
	.text
	.globl	start
start:
	lea	-400(%a5),%a4
	move.l	#0x42363848,%d0		| 'B68K' built at run time
	addq.l	#3,%d0
	move.l	%d0,(%a4)
	move.l	#0x43505542,%d0		| 'CPUC'
	addq.l	#1,%d0
	move.l	%d0,4(%a4)
	move.l	#0x52554E20,8(%a4)	| 'RUN '

	movec	%vbr,%a3
	move.l	0x10(%a3),-(%sp)
	move.l	0x24(%a3),-(%sp)
	move.l	0x1C(%a3),-(%sp)
	lea	illegal(%pc),%a0
	move.l	%a0,0x10(%a3)
	lea	traced(%pc),%a0
	move.l	%a0,0x24(%a3)
	lea	trapped(%pc),%a0
	move.l	%a0,0x1C(%a3)		| a bad opcode taken for TRAPcc

	| \slot: result slot; \words: the instruction and any extension word
	.macro	case slot, words:vararg
	lea	2f(%pc),%a0
	move.l	%a0,12(%a4)
	moveq	#0,%d7
	moveq	#0,%d0
	.short	\words
2:	move.l	%d7,32+\slot*4(%a4)
	.endm

	case	0, 0x013D		| BTST D0 with mode 7 reg 5
	case	1, 0x0808, 0x0000	| BTST #0,A0
	case	2, 0x083C, 0x0000	| BTST #0,#imm
	case	3, 0x50FD		| ST with mode 7 reg 5
	case	4, 0x9008		| SUB.B A0,D0
	case	5, 0xB008		| CMP.B A0,D0
	case	6, 0xD008		| ADD.B A0,D0
	case	7, 0x0AC0, 0x0000	| CAS.B D0,D0,D0

	lea	2f(%pc),%a0
	move.l	%a0,12(%a4)
	lea	badop(%pc),%a2
	moveq	#0,%d7
	moveq	#0,%d0
	ori.w	#0x8000,%sr		| trace the next instruction
badop:	.short	0x013D
2:	move.l	%d7,32+8*4(%a4)

	move.l	(%sp)+,0x1C(%a3)
	move.l	(%sp)+,0x24(%a3)
	move.l	(%sp)+,0x10(%a3)
	move.l	#0x444F4E31,8(%a4)	| 'DON1'
	move.l	0x16a,%d5
	add.l	#3600,%d5		| up to 60 s for the host's 'GO!!'
4:	cmp.l	#0x474F2121,8(%a4)
	beq	5f
	cmp.l	0x16a,%d5
	bhi	4b
5:	.short	0xA9F4			| _ExitToShell

illegal:
	moveq	#4,%d7
	moveq	#0,%d1
	move.w	(%sp),%d1
	move.l	%d1,72(%a4)
	move.l	2(%sp),%d1
	sub.l	%a2,%d1
	move.l	%d1,76(%a4)
	bra.s	6f
trapped:	moveq	#7,%d7
	bra.s	6f
traced:	moveq	#9,%d7
6:	and.w	#0x7FFF,(%sp)		| stop tracing
	move.l	12(%a4),2(%sp)
	rte
