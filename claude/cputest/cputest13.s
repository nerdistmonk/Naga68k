| LINK and UNLK naming A7 itself, and ordinary ones beside them.
| Results live at A5-400 (a4):
|   0 'B68KCPUD'  8 status
|  32+4*n result slot n
	.text
	.globl	start
start:
	lea	-400(%a5),%a4
	move.l	#0x42363848,%d0		| 'B68K' built at run time
	addq.l	#3,%d0
	move.l	%d0,(%a4)
	move.l	#0x43505543,%d0		| 'CPUD'
	addq.l	#1,%d0
	move.l	%d0,4(%a4)
	move.l	#0x52554E20,8(%a4)	| 'RUN '

	| \slot: first of two results; \words: LINK A7,#-8
	.macro	linksp slot, words:vararg
	move.l	%sp,%a2
	.short	\words
	move.l	%sp,%d1
	move.l	-4(%a2),%d0
	move.l	%a2,%sp
	sub.l	%a2,%d0
	move.l	%d0,32+\slot*4(%a4)	| saved value - old SP
	sub.l	%a2,%d1
	move.l	%d1,36+\slot*4(%a4)	| new SP - old SP
	.endm

	linksp	0, 0x4E57, 0xFFF8		| LINK.W A7,#-8
	linksp	2, 0x480F, 0xFFFF, 0xFFF8	| LINK.L A7,#-8

	move.l	%sp,%a2
	lea	-64(%sp),%a0
	move.l	%a0,-(%sp)
	.short	0x4E5F			| UNLK A7
	move.l	%sp,%d0
	move.l	%a2,%sp
	sub.l	%a0,%d0
	move.l	%d0,48(%a4)		| new SP - value popped

	move.l	#0x11111111,%a0
	move.l	%sp,%a2
	link	%a0,#-8
	move.l	-4(%a2),52(%a4)		| old A0
	unlk	%a0
	move.l	%sp,%d0
	move.l	%a2,%sp
	sub.l	%a2,%d0
	move.l	%d0,56(%a4)		| SP back where it was
	move.l	%a0,60(%a4)		| A0 back

	move.l	#0x444F4E31,8(%a4)	| 'DON1'
	move.l	0x16a,%d5
	add.l	#3600,%d5		| up to 60 s for the host's 'GO!!'
4:	cmp.l	#0x474F2121,8(%a4)
	beq	5f
	cmp.l	0x16a,%d5
	bhi	4b
5:	.short	0xA9F4			| _ExitToShell
