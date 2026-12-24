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

* The coefficient reading loops of mpeg1_decode_block_inter (mpeg12dec.c) and
* ff_mpeg1_decode_block_intra (mpeg12.c) for the 68020.
*
* int ff_mpeg1_read_inter_m68k(const uint8_t *buffer, int *index, int16_t *block,
*                              const uint8_t *scantable, const uint16_t *matrix,
*                              int qscale, const RL_VLC_ELEM *vlc);
* int ff_mpeg1_read_intra_m68k(the same);
*
* Both return the last position in scan order, above 63 for damaged data.
*
* A0 buffer, A1 block, A2 scantable, A3 matrix, A4 vlc, A5 $BFFFFFFF
* D2 the next bits, D3 bit index, D4 qscale, D5 position, D6 level, D7 length

ARGS	EQU	44		; first argument: 10 registers, return

	SECTION	mpeg12,CODE
	XDEF	_ff_mpeg1_read_inter_m68k
	XDEF	_ff_mpeg1_read_intra_m68k

* D2 = at least 25 bits from bit D3
REFILL	MACRO
	move.l	d3,d0
	lsr.l	#3,d0
	move.l	0(a0,d0.l),d2
	moveq	#7,d1
	and.l	d3,d1
	lsl.l	d1,d2
	ENDM

* D6.w = level D6.w (positive) at block position D0
QINTER	MACRO
	add.w	d6,d6
	addq.w	#1,d6
	mulu.w	d4,d6
	mulu.w	0(a3,d0.l*2),d6
	lsr.l	#5,d6
	subq.w	#1,d6
	or.w	#1,d6
	ENDM

QINTRA	MACRO
	mulu.w	d4,d6
	mulu.w	0(a3,d0.l*2),d6
	lsr.l	#4,d6
	subq.w	#1,d6
	or.w	#1,d6
	ENDM

* D5 += \1, D0 = the block position; leaves at damaged data
POSITION	MACRO
	add.l	\1,d5
	moveq	#63,d0
	cmp.l	d0,d5
	bgt	done
	moveq	#0,d0
	move.b	0(a2,d5.l),d0
	ENDM

* \1 = QINTER or QINTRA
READER	MACRO
next\1
	REFILL
coef\1
	bfextu	d2{0:9},d0
	moveq	#0,d7
	move.l	0(a4,d0.l*4),d6		; level.w, length.b, run.b
	move.w	d6,d7
	bmi	long\1
got\1
	moveq	#0,d1
	move.b	d7,d1
	lsr.w	#8,d7
	lsl.l	d7,d2
	add.l	d7,d3
	swap	d6
	tst.w	d6
	beq	escape\1
	POSITION	d1
	\1
	addq.l	#1,d3
	add.l	d2,d2			; the sign
	bcc.s	plus\1
	neg.w	d6
plus\1
	move.w	d6,0(a1,d0.l*2)
	cmp.l	a5,d2
	bgt.s	next\1
	bra	done

long\1					; the second table
	moveq	#9,d0
	lsl.l	d0,d2
	add.l	d0,d3
	asr.w	#8,d7			; -bits
	moveq	#32,d0
	add.w	d7,d0
	move.l	d2,d1
	lsr.l	d0,d1
	swap	d6
	add.w	d6,d1
	move.l	0(a4,d1.l*4),d6
	moveq	#0,d7
	move.w	d6,d7
	bra	got\1

escape\1
	bfextu	d2{0:6},d7
	addq.l	#1,d7			; the run
	addq.l	#6,d3
	REFILL
	move.l	d2,d6
	swap	d6
	asr.w	#8,d6
	lsl.l	#8,d2
	addq.l	#8,d3
	tst.w	d6
	beq.s	zero\1
	cmp.w	#-128,d6
	bne.s	level\1
	bfextu	d2{0:8},d6
	sub.w	#256,d6
	bra.s	more\1
zero\1
	bfextu	d2{0:8},d6
more\1
	lsl.l	#8,d2
	addq.l	#8,d3
level\1
	POSITION	d7
	tst.w	d6
	bmi.s	minus\1
	\1
	bra	plus\1
minus\1
	neg.w	d6
	\1
	neg.w	d6
	bra	plus\1
	ENDM

START	MACRO
	movem.l	d2-d7/a2-a5,-(sp)
	move.l	ARGS(sp),a0
	move.l	ARGS+4(sp),a1
	move.l	(a1),d3
	movem.l	ARGS+8(sp),a1-a3
	move.l	ARGS+20(sp),d4
	move.l	ARGS+24(sp),a4
	move.l	#$BFFFFFFF,a5
	REFILL
	ENDM

_ff_mpeg1_read_inter_m68k
	START
	moveq	#-1,d5
	tst.l	d2
	bpl	coefQINTER
	moveq	#0,d5			; a short code for 1 at position 0
	moveq	#1,d6
	moveq	#0,d0
	QINTER
	btst	#30,d2
	beq.s	first
	neg.w	d6
first
	move.w	d6,(a1)
	addq.l	#2,d3
	lsl.l	#2,d2
	cmp.l	a5,d2
	bgt	coefQINTER
	bra	done
	READER	QINTER

_ff_mpeg1_read_intra_m68k
	START
	moveq	#0,d5
	cmp.l	a5,d2
	bgt	coefQINTRA
	bra	done
	READER	QINTRA

done
	addq.l	#2,d3
	move.l	ARGS+4(sp),a1
	move.l	d3,(a1)
	move.l	d5,d0
	movem.l	(sp)+,d2-d7/a2-a5
	rts
	END
