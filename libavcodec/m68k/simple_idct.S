* This file is part of FFmpeg.
*
* FFmpeg is free software; you can redistribute it and/or
* modify it under the terms of the GNU Lesser General Public
* License as published by the Free Software Foundation; either
* version 2.1 of the License, or (at your option) any later version.
*
* FFmpeg is distributed in the hope that it will be useful,
* but WITHOUT ANY WARRANTY; without even the implied warranty of
* MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the GNU
* Lesser General Public License for more details.
*
* You should have received a copy of the GNU Lesser General Public
* License along with FFmpeg; if not, write to the Free Software
* Foundation, Inc., 51 Franklin Street, Fifth Floor, Boston, MA 02110-1301 USA

* ff_simple_idct_int16_8bit and its _put and _add forms (simple_idct_template.c)
* for the 68020, with exactly the same results.

W1	EQU	22725
W2	EQU	21407
W3	EQU	19266
W4	EQU	16383
W5	EQU	12873
W6	EQU	8867
W7	EQU	4520

ARGS	EQU	52		; first argument: 11 registers, one long, return

	SECTION	idct,CODE
	XDEF	_ff_simple_idct_put_m68k
	XDEF	_ff_simple_idct_add_m68k
	XDEF	_ff_simple_idct_m68k

* The four sums of the even inputs, in A2-A5.  D0 is W4 * x0 + rounding.
* \1 is the distance between inputs in bytes.
EVEN4	MACRO
	move.w	4*\1(a0),d1
	muls.w	#W4,d1
	move.l	d0,d2
	add.l	d1,d0			; a0 and a3
	sub.l	d1,d2			; a1 and a2
	move.w	2*\1(a0),d3
	move.w	d3,d4
	muls.w	#W2,d3
	muls.w	#W6,d4
	move.w	6*\1(a0),d5
	move.w	d5,d6
	muls.w	#W6,d5
	muls.w	#W2,d6
	add.l	d5,d3
	sub.l	d6,d4
	move.l	d0,a2
	add.l	d3,a2
	sub.l	d3,d0
	move.l	d0,a5
	move.l	d2,a3
	add.l	d4,a3
	sub.l	d4,d2
	move.l	d2,a4
	ENDM

* the same with x4 and x6 zero
EVEN2	MACRO
	move.w	2*\1(a0),d3
	move.w	d3,d4
	muls.w	#W2,d3
	muls.w	#W6,d4
	move.l	d0,a2
	move.l	d0,a3
	move.l	d0,a4
	move.l	d0,a5
	add.l	d3,a2
	add.l	d4,a3
	sub.l	d4,a4
	sub.l	d3,a5
	ENDM

* D4 = D0 * \1 +- D1 * \3
ODD2	MACRO
	move.w	#\1,d4
	muls.w	d0,d4
	move.w	#\3,d5
	muls.w	d1,d5
	\2.l	d5,d4
	ENDM

* D4 = D4 +- D2 * \2 +- D3 * \4
ODD4	MACRO
	move.w	#\2,d5
	muls.w	d2,d5
	\1.l	d5,d4
	move.w	#\4,d5
	muls.w	d3,d5
	\3.l	d5,d4
	ENDM

* Row results: \1 = the even sum, \2 and \3 = where a + b and a - b go
ROWOUT	MACRO
	move.l	\1,d6
	add.l	d4,d6
	asr.l	d7,d6
	move.w	d6,\2(a0)
	move.l	\1,d6
	sub.l	d4,d6
	asr.l	d7,d6
	move.w	d6,\3(a0)
	ENDM

* D6 >> 20, as a word
SHIFT20	MACRO
	swap	d6
	asr.w	#4,d6
	ENDM

* clip D6.w to 0-255
CLIP	MACRO
	cmp.w	d7,d6
	bls.s	ok\@
	tst.w	d6
	spl	d6
ok\@
	ENDM

PUTPIX	MACRO
	move.l	\1,d6
	add.l	d4,d6
	SHIFT20
	CLIP
	move.b	d6,(a1)
	add.l	ARGS+4(sp),a1
	move.l	\1,d6
	sub.l	d4,d6
	SHIFT20
	CLIP
	move.b	d6,(a6)
	sub.l	ARGS+4(sp),a6
	ENDM

ADDPIX	MACRO
	move.l	\1,d6
	add.l	d4,d6
	SHIFT20
	moveq	#0,d5
	move.b	(a1),d5
	add.w	d5,d6
	CLIP
	move.b	d6,(a1)
	add.l	ARGS+4(sp),a1
	move.l	\1,d6
	sub.l	d4,d6
	SHIFT20
	move.b	(a6),d5
	add.w	d5,d6
	CLIP
	move.b	d6,(a6)
	sub.l	ARGS+4(sp),a6
	ENDM

PUTCOL	MACRO
	move.l	\1,d6
	add.l	d4,d6
	SHIFT20
	move.w	d6,\2(a0)
	move.l	\1,d6
	sub.l	d4,d6
	SHIFT20
	move.w	d6,\3(a0)
	ENDM

* The eight rows at A0.  A0 is kept.
rows
	lea	128(a0),a6
	moveq	#11,d7
rowloop
	move.l	8(a0),d3
	or.l	12(a0),d3		; x4-x7
	move.w	2(a0),d0
	ext.l	d0
	or.l	4(a0),d0
	or.l	d3,d0
	bne.s	rowac
	move.w	(a0),d0			; only x0
	beq.s	rowzero
	lsl.w	#3,d0
	move.w	d0,d1
	swap	d0
	move.w	d1,d0
	move.l	d0,(a0)+
	move.l	d0,(a0)+
	move.l	d0,(a0)+
	move.l	d0,(a0)+
	cmp.l	a6,a0
	bne.s	rowloop
	bra	rowsdone
rowzero
	lea	16(a0),a0
	cmp.l	a6,a0
	bne.s	rowloop
	bra	rowsdone

rowac
	move.w	(a0),d0
	muls.w	#W4,d0
	add.l	#1024,d0
	tst.l	d3
	beq	rowshort
	EVEN4	2
	move.w	2(a0),d0
	move.w	6(a0),d1
	move.w	10(a0),d2
	move.w	14(a0),d3
	ODD2	W1,add,W3
	ODD4	add,W5,add,W7
	ROWOUT	a2,0,14
	ODD2	W3,sub,W7
	ODD4	sub,W1,sub,W5
	ROWOUT	a3,2,12
	ODD2	W5,sub,W1
	ODD4	add,W7,add,W3
	ROWOUT	a4,4,10
	ODD2	W7,sub,W5
	ODD4	add,W3,sub,W1
	ROWOUT	a5,6,8
	lea	16(a0),a0
	cmp.l	a6,a0
	bne	rowloop
	bra	rowsdone
rowshort
	EVEN2	2
	move.w	2(a0),d0
	move.w	6(a0),d1
	ODD2	W1,add,W3
	ROWOUT	a2,0,14
	ODD2	W3,sub,W7
	ROWOUT	a3,2,12
	ODD2	W5,sub,W1
	ROWOUT	a4,4,10
	ODD2	W7,sub,W5
	ROWOUT	a5,6,8
	lea	16(a0),a0
	cmp.l	a6,a0
	bne	rowloop
rowsdone
	lea	-128(a0),a0
	rts

* The eight columns: \1 = PUTPIX, ADDPIX or PUTCOL.
COLUMNS	MACRO
	lea	16(a0),a1
	move.l	a1,(sp)			; end
col\1
	IFNC	'\1','PUTCOL'
	move.l	ARGS(sp),a1
	move.l	ARGS+4(sp),d0
	lsl.l	#3,d0
	sub.l	ARGS+4(sp),d0
	lea	0(a1,d0.l),a6		; the last line
	addq.l	#1,ARGS(sp)
	ENDC
	move.w	4*16(a0),d3
	or.w	5*16(a0),d3
	or.w	6*16(a0),d3
	or.w	7*16(a0),d3
	bne	full\1
	move.w	1*16(a0),d0
	move.w	3*16(a0),d1
	move.w	d0,d2
	or.w	d1,d2
	or.w	2*16(a0),d2
	beq	dc\1
	move.w	(a0),d0
	muls.w	#W4,d0
	add.l	#W4*32,d0
	EVEN2	16
	move.w	1*16(a0),d0
	ODD2	W1,add,W3
	\1	a2,0*16,7*16
	ODD2	W3,sub,W7
	\1	a3,1*16,6*16
	ODD2	W5,sub,W1
	\1	a4,2*16,5*16
	ODD2	W7,sub,W5
	\1	a5,3*16,4*16
	addq.l	#2,a0
	cmp.l	(sp),a0
	bne	col\1
	bra	done
full\1
	move.w	(a0),d0
	muls.w	#W4,d0
	add.l	#W4*32,d0
	EVEN4	16
	move.w	1*16(a0),d0
	move.w	3*16(a0),d1
	move.w	5*16(a0),d2
	move.w	7*16(a0),d3
	ODD2	W1,add,W3
	ODD4	add,W5,add,W7
	\1	a2,0*16,7*16
	ODD2	W3,sub,W7
	ODD4	sub,W1,sub,W5
	\1	a3,1*16,6*16
	ODD2	W5,sub,W1
	ODD4	add,W7,add,W3
	\1	a4,2*16,5*16
	ODD2	W7,sub,W5
	ODD4	add,W3,sub,W1
	\1	a5,3*16,4*16
	addq.l	#2,a0
	cmp.l	(sp),a0
	bne	col\1
	bra	done
dc\1					; only x0: all eight are the same
	move.w	(a0),d6
	muls.w	#W4,d6
	add.l	#W4*32,d6
	SHIFT20
	DC\1
	addq.l	#2,a0
	cmp.l	(sp),a0
	bne	col\1
	bra	done
	ENDM

DCPUTPIX	MACRO
	CLIP
	move.l	ARGS+4(sp),d1
	moveq	#7,d0
dcput
	move.b	d6,(a1)
	add.l	d1,a1
	dbf	d0,dcput
	ENDM

DCADDPIX	MACRO
	tst.w	d6
	beq.s	dcadd0			; nothing to add
	move.w	d6,d2
	move.l	ARGS+4(sp),d1
	moveq	#7,d0
	moveq	#0,d5
dcadd
	move.b	(a1),d5
	move.w	d5,d6
	add.w	d2,d6
	CLIP
	move.b	d6,(a1)
	add.l	d1,a1
	dbf	d0,dcadd
dcadd0
	ENDM

DCPUTCOL	MACRO
	move.w	d6,0*16(a0)
	move.w	d6,1*16(a0)
	move.w	d6,2*16(a0)
	move.w	d6,3*16(a0)
	move.w	d6,4*16(a0)
	move.w	d6,5*16(a0)
	move.w	d6,6*16(a0)
	move.w	d6,7*16(a0)
	ENDM

* void ff_simple_idct_put_m68k(uint8_t *dest, ptrdiff_t line_size, int16_t *block)
_ff_simple_idct_put_m68k
	movem.l	d2-d7/a2-a6,-(sp)
	subq.l	#4,sp
	move.l	ARGS+8(sp),a0
	bsr	rows
	move.w	#255,d7
	COLUMNS	PUTPIX

* void ff_simple_idct_add_m68k(uint8_t *dest, ptrdiff_t line_size, int16_t *block)
_ff_simple_idct_add_m68k
	movem.l	d2-d7/a2-a6,-(sp)
	subq.l	#4,sp
	move.l	ARGS+8(sp),a0
	bsr	rows
	move.w	#255,d7
	COLUMNS	ADDPIX

* void ff_simple_idct_m68k(int16_t *block)
_ff_simple_idct_m68k
	movem.l	d2-d7/a2-a6,-(sp)
	subq.l	#4,sp
	move.l	ARGS(sp),a0
	bsr	rows
	COLUMNS	PUTCOL

done
	addq.l	#4,sp
	movem.l	(sp)+,d2-d7/a2-a6
	rts
	END
