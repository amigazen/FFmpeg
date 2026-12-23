*
* start.s - program entry, in place of AC:lib/c.o.
*
* Runs the program on a stack of its own (a Shell gives 4 KB, FFmpeg needs
* far more) and opens the FFmpeg libraries around it.  The unwind entry
* returns here from any depth, when exit() has cleaned up.
*
STACK	EQU	524288

_LVOAllocMem	EQU	-198
_LVOFreeMem	EQU	-210
_LVOStackSwap	EQU	-732

	SECTION	ff_start,CODE

	XREF	___ac_start
	XREF	_SysBase
	XREF	_ff_open_libs
	XREF	_ff_close_libs
	XDEF	___ac_unwind

start:
	movem.l	d2-d7/a2-a6,-(a7)
	move.l	d0,d2
	move.l	a0,a2
	move.l	4,a6
	move.l	a6,_SysBase
	move.l	#STACK,d0
	moveq	#0,d1
	jsr	_LVOAllocMem(a6)
	lea	swap,a0
	move.l	d0,(a0)
	beq.s	nomem
	add.l	#STACK,d0
	move.l	d0,4(a0)
	move.l	d0,8(a0)
	jsr	_LVOStackSwap(a6)
	move.l	a7,___ac_exitsp
	jsr	_ff_open_libs
	tst.l	d0
	bne.s	unwind
	move.l	d2,-(a7)
	move.l	a2,-(a7)
	jsr	___ac_start
	bra.s	unwind
* __ac_unwind(rc)
___ac_unwind:
	move.l	4(a7),d0
unwind:
	move.l	___ac_exitsp,a7
	move.l	d0,d2
	jsr	_ff_close_libs
	move.l	4,a6
	lea	swap,a0
	jsr	_LVOStackSwap(a6)
	move.l	swap,a1
	move.l	#STACK,d0
	jsr	_LVOFreeMem(a6)
	move.l	d2,d0
	movem.l	(a7)+,d2-d7/a2-a6
	rts
nomem:
	moveq	#20,d0
	movem.l	(a7)+,d2-d7/a2-a6
	rts

	SECTION	ff_startbss,BSS
	XDEF	___ac_exitsp
___ac_exitsp:
	ds.l	1
swap:
	ds.l	3

	END
