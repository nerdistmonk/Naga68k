| RTE of a frame format the 68020 does not have: a format error (vector 14)
| that records the address of the RTE and leaves the bad frame in place.
| Results live at A5-400 (a4):
|   0 'B68KCPUB'  8 status
|  32+4*n result slot n
	.text
	.globl	start
start:
	lea	-400(%a5),%a4
	move.l	#0x42363848,%d0		| 'B68K' built at run time
	addq.l	#3,%d0
	move.l	%d0,(%a4)
	move.l	#0x43505541,%d0		| 'CPUB'
	addq.l	#1,%d0
	move.l	%d0,4(%a4)
	move.l	#0x52554E20,8(%a4)	| 'RUN '

	movec	%vbr,%a3
	move.l	0x38(%a3),-(%sp)
	lea	handler(%pc),%a0
	move.l	%a0,0x38(%a3)		| format error

	move.l	%sp,%a2
	move.w	#0x4000,-(%sp)		| format 4
	pea	done(%pc)
	move.w	%sr,-(%sp)
badrte:	rte

done:	move.l	#-1,32(%a4)		| the RTE was accepted
	bra.s	back

handler:
	move.l	2(%sp),%d0
	lea	badrte(%pc),%a0
	sub.l	%a0,%d0
	move.l	%d0,32(%a4)		| recorded PC - address of the RTE
	moveq	#0,%d0
	move.w	6(%sp),%d0
	move.l	%d0,36(%a4)		| format/vector word
	move.l	%a2,%d0
	sub.l	%sp,%d0
	move.l	%d0,40(%a4)		| both frames on the stack
	moveq	#0,%d0
	move.w	14(%sp),%d0
	move.l	%d0,44(%a4)		| bad format word, untouched

back:	move.l	%a2,%sp
	move.l	(%sp)+,0x38(%a3)
	move.l	#0x444F4E31,8(%a4)	| 'DON1'
	move.l	0x16a,%d5
	add.l	#3600,%d5		| up to 60 s for the host's 'GO!!'
4:	cmp.l	#0x474F2121,8(%a4)
	beq	5f
	cmp.l	0x16a,%d5
	bhi	4b
5:	.short	0xA9F4			| _ExitToShell
