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

* A fast inverse DCT for the 68020: the method of Arai, Agui and Nakajima, with
* 5 multiplications for eight values where simple_idct.S has 22.  Its results
* are not those of ff_simple_idct_int16_8bit: some pixels differ by one.
* Chosen with idct_algo FF_IDCT_FASTM68K.
*
* The coefficients are first multiplied by SCALE, which also adds two
* fraction bits.  The result has five: these two and the division by 8.

C1	EQU	5793		; 1.414214 * 4096
C2	EQU	7568		; 1.847759
C3	EQU	4433		; 1.082392
C4	EQU	10703		; 2.613126

LOCALS	EQU	12
ARGS	EQU	LOCALS+48	; first argument: 11 registers, return
STRIDE	EQU	0
BACK	EQU	4		; 3 * STRIDE - 1
LAST	EQU	8

	SECTION	fastidct,CODE
	XDEF	_ff_fast_idct_put_m68k
	XDEF	_ff_fast_idct_add_m68k
	XDEF	_ff_fast_idct_m68k

* D0, D1, D2, D3 = x0, x4, x2, x6.  Sums for outputs 0+7, 1+6, 2+5, 3+4 in A2-A5
EVENX8	MACRO
	move.w	d0,d4
	add.w	d1,d0
	sub.w	d1,d4
	move.w	d2,d5
	sub.w	d3,d5
	add.w	d3,d2
	muls.w	#C1,d5
	asr.l	d7,d5
	sub.w	d2,d5
	move.w	d0,a2
	add.w	d2,a2
	sub.w	d2,d0
	move.w	d0,a5
	move.w	d4,a3
	add.w	d5,a3
	sub.w	d5,d4
	move.w	d4,a4
	ENDM

* the same with x4 and x6 zero
EVENX4	MACRO
	move.w	d2,d5
	muls.w	#C1,d5
	asr.l	d7,d5
	sub.w	d2,d5
	move.w	d0,a2
	move.w	d0,a3
	move.w	d0,a4
	add.w	d2,a2
	add.w	d5,a3
	sub.w	d5,a4
	sub.w	d2,d0
	move.w	d0,a5
	ENDM

* D0, D1, D2, D3 = x1, x3, x5, x7.
* Differences for 0-7, 1-6, 2-5, 4-3 in D0, D4, D1, D5
ODDX8	MACRO
	move.w	d2,d4
	sub.w	d1,d4
	add.w	d1,d2
	move.w	d0,d5
	sub.w	d3,d5
	add.w	d3,d0
	move.w	d0,d1
	sub.w	d2,d1
	add.w	d2,d0
	ODDMUL
	ENDM

* the same with x5 and x7 zero
ODDX4	MACRO
	move.w	d1,d4
	neg.w	d4
	move.w	d0,d5
	move.w	d1,d2
	move.w	d0,d1
	sub.w	d2,d1
	add.w	d2,d0
	ODDMUL
	ENDM

ODDMUL	MACRO
	muls.w	#C1,d1
	asr.l	d7,d1
	move.w	d4,d3
	add.w	d5,d3
	muls.w	#C2,d3
	muls.w	#C3,d5
	sub.l	d3,d5
	asr.l	d7,d5
	muls.w	#-C4,d4
	add.l	d3,d4
	asr.l	d7,d4
	sub.w	d0,d4
	sub.w	d4,d1
	add.w	d1,d5
	ENDM

* \2 = coefficient \1 of the row, scaled
LOAD	MACRO
	move.w	2*\1(a0),\2
	beq.s	zero\@
	muls.w	2*\1(a1),\2
	add.l	a6,\2
	asr.l	d7,\2
zero\@
	ENDM

* outputs \3 = \1 + \2 and \4 = \1 - \2 of the row
ROWOUT	MACRO
	move.w	\1,d6
	add.w	\2,d6
	move.w	d6,2*\3(a0)
	move.w	\1,d6
	sub.w	\2,d6
	move.w	d6,2*\4(a0)
	ENDM

* The eight rows at A0.  A0 is kept, D6 = the offset of the last row that is
* not zero.
rows
	move.l	a0,-(sp)
	move.l	a0,-(sp)
	lea	scale(pc),a1
	move.w	#2048,a6
	moveq	#12,d7
	LOAD	0,d0
	add.w	#15,d0			; rounds all the results; 16 is 0.02 too high
	move.w	2(a0),d1
	or.w	4(a0),d1
	or.w	6(a0),d1
	or.l	8(a0),d1
	or.l	12(a0),d1
	beq	rowfill
	move.w	d0,(a0)
	tst.l	8(a0)
	bne	rowfull0
	tst.l	12(a0)
	bne	rowfull0
	bra	rowshort0

rowloop
	move.l	8(a0),d1
	or.l	12(a0),d1		; x4-x7
	move.l	(a0),d0
	or.l	4(a0),d0
	or.l	d1,d0
	beq	rownext
	move.l	a0,(sp)
	tst.l	d1
	bne	rowfull
	move.w	2(a0),d1
	or.l	4(a0),d1
	beq	rowdc

	LOAD	0,d0
	move.w	d0,(a0)
rowshort0
	LOAD	2,d2
	move.w	(a0),d0
	EVENX4
	LOAD	1,d0
	LOAD	3,d1
	ODDX4
	bra	rowout
rowfull
	LOAD	0,d0
	move.w	d0,(a0)
rowfull0
	LOAD	4,d1
	LOAD	2,d2
	LOAD	6,d3
	move.w	(a0),d0
	EVENX8
	LOAD	1,d0
	LOAD	3,d1
	LOAD	5,d2
	LOAD	7,d3
	ODDX8
rowout
	ROWOUT	a2,d0,0,7
	ROWOUT	a3,d4,1,6
	ROWOUT	a4,d1,2,5
	ROWOUT	a5,d5,4,3
rownext
	lea	16(a0),a0
	lea	16(a1),a1
	cmp.l	#scaleend,a1
	bne	rowloop
	move.l	(sp)+,d6
	move.l	(sp)+,a0
	sub.l	a0,d6
	rts

rowdc
	LOAD	0,d0
rowfill
	move.w	d0,d1
	swap	d0
	move.w	d1,d0
	move.l	d0,(a0)
	move.l	d0,4(a0)
	move.l	d0,8(a0)
	move.l	d0,12(a0)
	bra.s	rownext

* clip D6.w to 0-255
CLIP	MACRO
	cmp.w	d7,d6
	bls.s	ok\@
	tst.w	d6
	spl	d6
ok\@
	ENDM

* pixels \3 = \1 + \2 and \4 = \1 - \2
PUTPIX	MACRO
	move.w	\1,d6
	add.w	\2,d6
	asr.w	#5,d6
	CLIP
	move.b	d6,(\3)
	move.w	\1,d6
	sub.w	\2,d6
	asr.w	#5,d6
	CLIP
	move.b	d6,(\4)
	ENDM

ADDPIX	MACRO
	move.w	\1,d6
	add.w	\2,d6
	asr.w	#5,d6
	move.b	(\3),d2
	add.w	d2,d6
	CLIP
	move.b	d6,(\3)
	move.w	\1,d6
	sub.w	\2,d6
	asr.w	#5,d6
	move.b	(\4),d2
	add.w	d2,d6
	CLIP
	move.b	d6,(\4)
	ENDM

* \1 = PUTPIX or ADDPIX, after ODDX8.  A1 goes down from the first line, A6 up
* from the last.
PIXELS	MACRO
	move.l	STRIDE(sp),d3
	move.w	#255,d7
	moveq	#0,d2
	\1	a2,d0,a1,a6
	add.l	d3,a1
	sub.l	d3,a6
	\1	a3,d4,a1,a6
	add.l	d3,a1
	sub.l	d3,a6
	\1	a4,d1,a1,a6
	add.l	d3,a1
	sub.l	d3,a6
	\1	a5,d5,a6,a1
	move.l	BACK(sp),d3
	sub.l	d3,a1
	lea	2(a6,d3.l),a6
	addq.l	#2,a0
	cmp.l	LAST(sp),a0
	ENDM

* the columns, with all rows and with only the first four
COLUMNS	MACRO
	cmp.w	#48,d6
	bgt	full\1
short\1
	moveq	#12,d7
	move.w	(a0),d0
	move.w	2*16(a0),d2
	EVENX4
	move.w	1*16(a0),d0
	move.w	3*16(a0),d1
	ODDX4
	PIXELS	\1
	bne	short\1
	bra	done
full\1
	moveq	#12,d7
	move.w	(a0),d0
	move.w	4*16(a0),d1
	move.w	2*16(a0),d2
	move.w	6*16(a0),d3
	EVENX8
	move.w	1*16(a0),d0
	move.w	3*16(a0),d1
	move.w	5*16(a0),d2
	move.w	7*16(a0),d3
	ODDX8
	PIXELS	\1
	bne	full\1
	bra	done
	ENDM

START	MACRO
	movem.l	d2-d7/a2-a6,-(sp)
	lea	-LOCALS(sp),sp
	move.l	ARGS+8(sp),a0
	bsr	rows
	move.l	ARGS(sp),a1
	move.l	ARGS+4(sp),d1
	ENDM

* D1 = line size: the variables, and A6 = the last line
SETUP	MACRO
	move.l	d1,STRIDE(sp)
	move.l	d1,d0
	add.l	d1,d0
	add.l	d1,d0
	lea	0(a1,d0.l),a6
	lea	0(a6,d1.l*4),a6
	subq.l	#1,d0
	move.l	d0,BACK(sp)
	lea	16(a0),a2
	move.l	a2,LAST(sp)
	ENDM

* void ff_fast_idct_put_m68k(uint8_t *dest, ptrdiff_t line_size, int16_t *block)
_ff_fast_idct_put_m68k
	START
	tst.w	d6
	bne.s	putall
	move.w	#255,d7			; one row: eight equal lines
	moveq	#7,d5
putflat
	lsl.l	#8,d3
	rol.l	#8,d4
	move.b	d4,d3			; D3, D4 move left by a byte
	move.w	(a0)+,d6
	asr.w	#5,d6
	CLIP
	move.b	d6,d4
	dbf	d5,putflat
	moveq	#7,d5
putline
	move.l	d3,(a1)
	move.l	d4,4(a1)
	add.l	d1,a1
	dbf	d5,putline
	bra	done
putall
	SETUP
	COLUMNS	PUTPIX

* void ff_fast_idct_add_m68k(uint8_t *dest, ptrdiff_t line_size, int16_t *block)
_ff_fast_idct_add_m68k
	START
	tst.w	d6
	bne	addall
	move.w	#255,d7
	moveq	#0,d2
	moveq	#7,d5
addflat
	move.w	(a0)+,d3
	asr.w	#5,d3
	beq.s	addnext
	move.l	a1,a2
	moveq	#7,d4
addpix
	move.b	(a2),d2
	move.w	d2,d6
	add.w	d3,d6
	CLIP
	move.b	d6,(a2)
	add.l	d1,a2
	dbf	d4,addpix
addnext
	addq.l	#1,a1
	dbf	d5,addflat
	bra	done
addall
	SETUP
	COLUMNS	ADDPIX

* outputs \3 = \1 + \2 and \4 = \1 - \2 of the column
COLOUT	MACRO
	move.w	\1,d6
	add.w	\2,d6
	asr.w	#5,d6
	move.w	d6,\3*16(a0)
	move.w	\1,d6
	sub.w	\2,d6
	asr.w	#5,d6
	move.w	d6,\4*16(a0)
	ENDM

* void ff_fast_idct_m68k(int16_t *block)
_ff_fast_idct_m68k
	movem.l	d2-d7/a2-a6,-(sp)
	lea	-LOCALS(sp),sp
	move.l	ARGS(sp),a0
	bsr	rows
	lea	16(a0),a1
	moveq	#12,d7
column
	move.w	(a0),d0
	move.w	4*16(a0),d1
	move.w	2*16(a0),d2
	move.w	6*16(a0),d3
	EVENX8
	move.w	1*16(a0),d0
	move.w	3*16(a0),d1
	move.w	5*16(a0),d2
	move.w	7*16(a0),d3
	ODDX8
	COLOUT	a2,d0,0,7
	COLOUT	a3,d4,1,6
	COLOUT	a4,d1,2,5
	COLOUT	a5,d5,4,3
	addq.l	#2,a0
	cmp.l	a1,a0
	bne	column

done
	lea	LOCALS(sp),sp
	movem.l	(sp)+,d2-d7/a2-a6
	rts

* 16384 * s(row) * s(column), s(0) = 1, s(k) = sqrt(2) * cos(k * pi / 16)
scale
	dc.w	16384,22725,21407,19266,16384,12873,8867,4520
	dc.w	22725,31521,29692,26722,22725,17855,12299,6270
	dc.w	21407,29692,27969,25172,21407,16819,11585,5906
	dc.w	19266,26722,25172,22654,19266,15137,10426,5315
	dc.w	16384,22725,21407,19266,16384,12873,8867,4520
	dc.w	12873,17855,16819,15137,12873,10114,6967,3552
	dc.w	8867,12299,11585,10426,8867,6967,4799,2446
	dc.w	4520,6270,5906,5315,4520,3552,2446,1247
scaleend
	END
