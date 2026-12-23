* void ff_set_fpcr(long mode): the FPU's precision and rounding.
	SECTION	fpcr,CODE
	XDEF	_ff_set_fpcr
_ff_set_fpcr:
	move.l	4(a7),d0
	dc.w	$F200,$9000		; fmove.l d0,fpcr
	rts
	END
