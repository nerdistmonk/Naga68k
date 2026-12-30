| BFFFO with a register offset outside 0-31: the result counts from the
| whole offset.
| Results live at A5-400 (a4):
|   0 'B68KCPU9'  8 status
|  32+4*n result slot n
	.text
	.globl	start
start:
	lea	-400(%a5),%a4
	move.l	#0x42363848,%d0		| 'B68K' built at run time
	addq.l	#3,%d0
	move.l	%d0,(%a4)
	move.l	#0x43505538,%d0		| 'CPU9'
	addq.l	#1,%d0
	move.l	%d0,4(%a4)
	move.l	#0x52554E20,8(%a4)	| 'RUN '

	| \slot, offset; BFFFO D0{D2:32},D3
	.macro	regcase slot, value, offset
	move.l	#\value,%d0
	move.l	#\offset,%d2
	.short	0xEDC0,0x3880
	move.l	%d3,32+\slot*4(%a4)
	.endm

	regcase	0, 0x00010000, 100
	regcase	1, 0x00010000, -4
	regcase	2, 0, 64

	lea	-464(%a5),%a1		| 32-byte buffer below the results
	lea	16(%a1),%a0

	| \slot, offset, byte of the buffer, bit in it; BFFFO (A0){D2:32},D3
	.macro	memcase slot, offset, byte, bit
	moveq	#7,%d1
1:	move.w	%d1,%d0
	lsl.w	#2,%d0
	clr.l	0(%a1,%d0.w)
	dbf	%d1,1b
	move.b	#\bit,\byte(%a1)
	move.l	#\offset,%d2
	.short	0xEDD0,0x3880
	move.l	%d3,32+\slot*4(%a4)
	.endm

	memcase	3, 100, 29, 0x40
	memcase	4, -100, 4, 0x10

	move.l	#0x444F4E31,8(%a4)	| 'DON1'
	move.l	0x16a,%d5
	add.l	#3600,%d5		| up to 60 s for the host's 'GO!!'
2:	cmp.l	#0x474F2121,8(%a4)
	beq	3f
	cmp.l	0x16a,%d5
	bhi	2b
3:	.short	0xA9F4			| _ExitToShell
