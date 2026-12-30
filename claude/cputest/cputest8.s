| MOVEP with a negative displacement, which is signed.
| Results live at A5-400 (a4):
|   0 'B68KCPU8'  8 status
|  32+4*n result slot n
| The buffer is far enough below A5 that 64 KiB above it is still inside the
| app's A5 world, so a wrongly unsigned displacement does no damage.
	.text
	.globl	start
start:
	lea	-400(%a5),%a4
	move.l	#0x42363848,%d0		| 'B68K' built at run time
	addq.l	#3,%d0
	move.l	%d0,(%a4)
	move.l	#0x43505537,%d0		| 'CPU8'
	addq.l	#1,%d0
	move.l	%d0,4(%a4)
	move.l	#0x52554E20,8(%a4)	| 'RUN '

	lea	-32000(%a5),%a1
	lea	-32000(%a1),%a1
	lea	-6000(%a1),%a1		| a1 = buffer, A5-70000
	lea	8(%a1),%a0		| a0 = buffer+8, displacement -8

	move.l	#0x11223344,(%a1)
	move.l	#0x55667788,4(%a1)
	moveq	#0,%d0
	movep.w	-8(%a0),%d0
	move.l	%d0,32+0*4(%a4)
	movep.l	-8(%a0),%d0
	move.l	%d0,32+1*4(%a4)

	clr.l	(%a1)
	clr.l	4(%a1)
	move.l	#0xAABBCCDD,%d0
	movep.w	%d0,-8(%a0)
	move.l	(%a1),32+2*4(%a4)
	clr.l	(%a1)
	movep.l	%d0,-8(%a0)
	move.l	(%a1),32+3*4(%a4)
	move.l	4(%a1),32+4*4(%a4)

	move.l	#0x444F4E31,8(%a4)	| 'DON1'
	move.l	0x16a,%d5
	add.l	#3600,%d5		| up to 60 s for the host's 'GO!!'
1:	cmp.l	#0x474F2121,8(%a4)
	beq	2f
	cmp.l	0x16a,%d5
	bhi	1b
2:	.short	0xA9F4			| _ExitToShell
