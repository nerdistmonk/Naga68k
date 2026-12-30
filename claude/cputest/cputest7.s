| BTST Dn,#data: bit Dn mod 8 of the immediate byte, result in Z.
| Results live at A5-400 (a4):
|   0 'B68KCPU7'  8 status
|  32+4*n result slot n: Z (0 or 4)
	.text
	.globl	start
start:
	lea	-400(%a5),%a4
	move.l	#0x42363848,%d0		| 'B68K' built at run time
	addq.l	#3,%d0
	move.l	%d0,(%a4)
	move.l	#0x43505536,%d0		| 'CPU7'
	addq.l	#1,%d0
	move.l	%d0,4(%a4)
	move.l	#0x52554E20,8(%a4)	| 'RUN '

	| \slot, bit number; the immediate is 0x73 = %01110011
	.macro	case slot, bit
	moveq	#\bit,%d0
	.short	0x013C,0x0073		| BTST D0,#0x73
	move.w	%ccr,%d7
	and.l	#4,%d7
	move.l	%d7,32+\slot*4(%a4)
	.endm

	case	0, 0
	case	1, 2
	case	2, 9			| bit 1
	case	3, 7

	move.l	#0x444F4E31,8(%a4)	| 'DON1'
	move.l	0x16a,%d5
	add.l	#3600,%d5		| up to 60 s for the host's 'GO!!'
1:	cmp.l	#0x474F2121,8(%a4)
	beq	2f
	cmp.l	0x16a,%d5
	bhi	1b
2:	.short	0xA9F4			| _ExitToShell
