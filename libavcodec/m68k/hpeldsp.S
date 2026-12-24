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

* Pixel copies for motion compensation (hpel_template.c, hpeldsp.c) for the
* 68020.
*
* void name(uint8_t *block, const uint8_t *pixels, ptrdiff_t line_size, int h)
*
* A long holds four pixels.  The rounded average of A and B is
* (A | B) - (((A ^ B) & $FEFEFEFE) >> 1), the one rounded down
* (A & B) + (((A ^ B) & $FEFEFEFE) >> 1).

	SECTION	hpeldsp,CODE

* \1 = the average of \1 and \2.  \3 is changed, D7 = $FEFEFEFE
RND	MACRO
	move.l	\1,\3
	eor.l	\2,\3
	or.l	\2,\1
	and.l	d7,\3
	lsr.l	#1,\3
	sub.l	\3,\1
	ENDM

NORND	MACRO
	move.l	\1,\3
	eor.l	\2,\3
	and.l	\2,\1
	and.l	d7,\3
	lsr.l	#1,\3
	add.l	\3,\1
	ENDM

	XDEF	_ff_put_pixels16_m68k
_ff_put_pixels16_m68k
	movem.l	4(sp),a0-a1
	move.l	12(sp),d0
	subq.l	#8,d0
	move.l	16(sp),d1
	subq.l	#8,d0
1$
	move.l	(a1)+,(a0)+
	move.l	(a1)+,(a0)+
	move.l	(a1)+,(a0)+
	move.l	(a1)+,(a0)+
	add.l	d0,a1
	add.l	d0,a0
	subq.l	#1,d1
	bne.s	1$
	rts

	XDEF	_ff_put_pixels16_x2_m68k
_ff_put_pixels16_x2_m68k
	movem.l	d2-d4/d7,-(sp)
	move.l	#$FEFEFEFE,d7
	movem.l	20(sp),a0-a1
	move.l	28(sp),d3
	sub.l	#16,d3
	move.l	32(sp),d4
1$
	move.l	(a1)+,d0
	move.l	-3(a1),d1
	RND	d0,d1,d2
	move.l	d0,(a0)+
	move.l	(a1)+,d0
	move.l	-3(a1),d1
	RND	d0,d1,d2
	move.l	d0,(a0)+
	move.l	(a1)+,d0
	move.l	-3(a1),d1
	RND	d0,d1,d2
	move.l	d0,(a0)+
	move.l	(a1)+,d0
	move.l	-3(a1),d1
	RND	d0,d1,d2
	move.l	d0,(a0)+
	add.l	d3,a1
	add.l	d3,a0
	subq.l	#1,d4
	bne	1$
	movem.l	(sp)+,d2-d4/d7
	rts

	XDEF	_ff_put_pixels16_y2_m68k
_ff_put_pixels16_y2_m68k
	movem.l	d2-d7/a2-a3,-(sp)
	move.l	#$FEFEFEFE,d7
	movem.l	36(sp),a0-a1
	move.l	44(sp),a3
	lea	-16(a3),a3
	move.l	48(sp),a2
	move.l	(a1)+,d0
	move.l	(a1)+,d1
	move.l	(a1)+,d2
	move.l	(a1)+,d3
	add.l	a3,a1
1$
	move.l	(a1)+,d5
	RND	d0,d5,d6
	move.l	d0,(a0)+
	move.l	d5,d0
	move.l	(a1)+,d5
	RND	d1,d5,d6
	move.l	d1,(a0)+
	move.l	d5,d1
	move.l	(a1)+,d5
	RND	d2,d5,d6
	move.l	d2,(a0)+
	move.l	d5,d2
	move.l	(a1)+,d5
	RND	d3,d5,d6
	move.l	d3,(a0)+
	move.l	d5,d3
	add.l	a3,a1
	add.l	a3,a0
	subq.l	#1,a2
	move.l	a2,d4
	bne	1$
	movem.l	(sp)+,d2-d7/a2-a3
	rts

	XDEF	_ff_put_pixels16_xy2_m68k
_ff_put_pixels16_xy2_m68k
	movem.l	d2-d7/a2-a5,-(sp)
	move.l	52(sp),a3
	move.l	#$02020202,a5
	movem.l	44(sp),a0-a1
	move.w	#4,a4
2$
	move.l	#$03030303,d7
	move.l	56(sp),a2
	move.l	(a1),d0
	move.l	1(a1),d1
	add.l	a3,a1
	move.l	d0,d5
	and.l	d7,d0
	sub.l	d0,d5
	lsr.l	#2,d5
	move.l	d1,d3
	and.l	d7,d1
	sub.l	d1,d3
	lsr.l	#2,d3
	add.l	d1,d0
	add.l	d3,d5
	move.l	a5,d4
	add.l	d0,d4
1$
	move.l	(a1),d0
	move.l	1(a1),d1
	add.l	a3,a1
	move.l	d0,d2
	and.l	d7,d0
	sub.l	d0,d2
	lsr.l	#2,d2
	move.l	d1,d3
	and.l	d7,d1
	sub.l	d1,d3
	lsr.l	#2,d3
	add.l	d1,d0
	add.l	d3,d2
	add.l	d0,d4
	lsr.l	#2,d4
	and.l	#$0F0F0F0F,d4
	add.l	d2,d5
	add.l	d4,d5
	move.l	d5,(a0)
	add.l	a3,a0
	move.l	d2,d5
	move.l	a5,d4
	add.l	d0,d4
	subq.l	#1,a2
	move.l	a2,d1
	bne	1$
	addq.l	#4,44(sp)
	addq.l	#4,48(sp)
	movem.l	44(sp),a0-a1
	subq.l	#1,a4
	move.l	a4,d1
	bne	2$
	movem.l	(sp)+,d2-d7/a2-a5
	rts

	XDEF	_ff_put_no_rnd_pixels16_x2_m68k
_ff_put_no_rnd_pixels16_x2_m68k
	movem.l	d2-d4/d7,-(sp)
	move.l	#$FEFEFEFE,d7
	movem.l	20(sp),a0-a1
	move.l	28(sp),d3
	sub.l	#16,d3
	move.l	32(sp),d4
1$
	move.l	(a1)+,d0
	move.l	-3(a1),d1
	NORND	d0,d1,d2
	move.l	d0,(a0)+
	move.l	(a1)+,d0
	move.l	-3(a1),d1
	NORND	d0,d1,d2
	move.l	d0,(a0)+
	move.l	(a1)+,d0
	move.l	-3(a1),d1
	NORND	d0,d1,d2
	move.l	d0,(a0)+
	move.l	(a1)+,d0
	move.l	-3(a1),d1
	NORND	d0,d1,d2
	move.l	d0,(a0)+
	add.l	d3,a1
	add.l	d3,a0
	subq.l	#1,d4
	bne	1$
	movem.l	(sp)+,d2-d4/d7
	rts

	XDEF	_ff_put_no_rnd_pixels16_y2_m68k
_ff_put_no_rnd_pixels16_y2_m68k
	movem.l	d2-d7/a2-a3,-(sp)
	move.l	#$FEFEFEFE,d7
	movem.l	36(sp),a0-a1
	move.l	44(sp),a3
	lea	-16(a3),a3
	move.l	48(sp),a2
	move.l	(a1)+,d0
	move.l	(a1)+,d1
	move.l	(a1)+,d2
	move.l	(a1)+,d3
	add.l	a3,a1
1$
	move.l	(a1)+,d5
	NORND	d0,d5,d6
	move.l	d0,(a0)+
	move.l	d5,d0
	move.l	(a1)+,d5
	NORND	d1,d5,d6
	move.l	d1,(a0)+
	move.l	d5,d1
	move.l	(a1)+,d5
	NORND	d2,d5,d6
	move.l	d2,(a0)+
	move.l	d5,d2
	move.l	(a1)+,d5
	NORND	d3,d5,d6
	move.l	d3,(a0)+
	move.l	d5,d3
	add.l	a3,a1
	add.l	a3,a0
	subq.l	#1,a2
	move.l	a2,d4
	bne	1$
	movem.l	(sp)+,d2-d7/a2-a3
	rts

	XDEF	_ff_put_no_rnd_pixels16_xy2_m68k
_ff_put_no_rnd_pixels16_xy2_m68k
	movem.l	d2-d7/a2-a5,-(sp)
	move.l	52(sp),a3
	move.l	#$01010101,a5
	movem.l	44(sp),a0-a1
	move.w	#4,a4
2$
	move.l	#$03030303,d7
	move.l	56(sp),a2
	move.l	(a1),d0
	move.l	1(a1),d1
	add.l	a3,a1
	move.l	d0,d5
	and.l	d7,d0
	sub.l	d0,d5
	lsr.l	#2,d5
	move.l	d1,d3
	and.l	d7,d1
	sub.l	d1,d3
	lsr.l	#2,d3
	add.l	d1,d0
	add.l	d3,d5
	move.l	a5,d4
	add.l	d0,d4
1$
	move.l	(a1),d0
	move.l	1(a1),d1
	add.l	a3,a1
	move.l	d0,d2
	and.l	d7,d0
	sub.l	d0,d2
	lsr.l	#2,d2
	move.l	d1,d3
	and.l	d7,d1
	sub.l	d1,d3
	lsr.l	#2,d3
	add.l	d1,d0
	add.l	d3,d2
	add.l	d0,d4
	lsr.l	#2,d4
	and.l	#$0F0F0F0F,d4
	add.l	d2,d5
	add.l	d4,d5
	move.l	d5,(a0)
	add.l	a3,a0
	move.l	d2,d5
	move.l	a5,d4
	add.l	d0,d4
	subq.l	#1,a2
	move.l	a2,d1
	bne	1$
	addq.l	#4,44(sp)
	addq.l	#4,48(sp)
	movem.l	44(sp),a0-a1
	subq.l	#1,a4
	move.l	a4,d1
	bne	2$
	movem.l	(sp)+,d2-d7/a2-a5
	rts

	XDEF	_ff_avg_pixels16_m68k
_ff_avg_pixels16_m68k
	movem.l	d2-d4/d7,-(sp)
	move.l	#$FEFEFEFE,d7
	movem.l	20(sp),a0-a1
	move.l	28(sp),d3
	sub.l	#16,d3
	move.l	32(sp),d4
1$
	move.l	(a1)+,d0
	move.l	(a0),d1
	RND	d0,d1,d2
	move.l	d0,(a0)+
	move.l	(a1)+,d0
	move.l	(a0),d1
	RND	d0,d1,d2
	move.l	d0,(a0)+
	move.l	(a1)+,d0
	move.l	(a0),d1
	RND	d0,d1,d2
	move.l	d0,(a0)+
	move.l	(a1)+,d0
	move.l	(a0),d1
	RND	d0,d1,d2
	move.l	d0,(a0)+
	add.l	d3,a1
	add.l	d3,a0
	subq.l	#1,d4
	bne	1$
	movem.l	(sp)+,d2-d4/d7
	rts

	XDEF	_ff_avg_pixels16_x2_m68k
_ff_avg_pixels16_x2_m68k
	movem.l	d2-d4/d7,-(sp)
	move.l	#$FEFEFEFE,d7
	movem.l	20(sp),a0-a1
	move.l	28(sp),d3
	sub.l	#16,d3
	move.l	32(sp),d4
1$
	move.l	(a1)+,d0
	move.l	-3(a1),d1
	RND	d0,d1,d2
	move.l	(a0),d1
	RND	d0,d1,d2
	move.l	d0,(a0)+
	move.l	(a1)+,d0
	move.l	-3(a1),d1
	RND	d0,d1,d2
	move.l	(a0),d1
	RND	d0,d1,d2
	move.l	d0,(a0)+
	move.l	(a1)+,d0
	move.l	-3(a1),d1
	RND	d0,d1,d2
	move.l	(a0),d1
	RND	d0,d1,d2
	move.l	d0,(a0)+
	move.l	(a1)+,d0
	move.l	-3(a1),d1
	RND	d0,d1,d2
	move.l	(a0),d1
	RND	d0,d1,d2
	move.l	d0,(a0)+
	add.l	d3,a1
	add.l	d3,a0
	subq.l	#1,d4
	bne	1$
	movem.l	(sp)+,d2-d4/d7
	rts

	XDEF	_ff_avg_pixels16_y2_m68k
_ff_avg_pixels16_y2_m68k
	movem.l	d2-d7/a2-a3,-(sp)
	move.l	#$FEFEFEFE,d7
	movem.l	36(sp),a0-a1
	move.l	44(sp),a3
	lea	-16(a3),a3
	move.l	48(sp),a2
	move.l	(a1)+,d0
	move.l	(a1)+,d1
	move.l	(a1)+,d2
	move.l	(a1)+,d3
	add.l	a3,a1
1$
	move.l	(a1)+,d5
	RND	d0,d5,d6
	move.l	(a0),d4
	RND	d0,d4,d6
	move.l	d0,(a0)+
	move.l	d5,d0
	move.l	(a1)+,d5
	RND	d1,d5,d6
	move.l	(a0),d4
	RND	d1,d4,d6
	move.l	d1,(a0)+
	move.l	d5,d1
	move.l	(a1)+,d5
	RND	d2,d5,d6
	move.l	(a0),d4
	RND	d2,d4,d6
	move.l	d2,(a0)+
	move.l	d5,d2
	move.l	(a1)+,d5
	RND	d3,d5,d6
	move.l	(a0),d4
	RND	d3,d4,d6
	move.l	d3,(a0)+
	move.l	d5,d3
	add.l	a3,a1
	add.l	a3,a0
	subq.l	#1,a2
	move.l	a2,d4
	bne	1$
	movem.l	(sp)+,d2-d7/a2-a3
	rts

	XDEF	_ff_avg_pixels16_xy2_m68k
_ff_avg_pixels16_xy2_m68k
	movem.l	d2-d7/a2-a5,-(sp)
	move.l	52(sp),a3
	move.l	#$02020202,a5
	movem.l	44(sp),a0-a1
	move.w	#4,a4
2$
	move.l	#$03030303,d7
	move.l	56(sp),a2
	move.l	(a1),d0
	move.l	1(a1),d1
	add.l	a3,a1
	move.l	d0,d5
	and.l	d7,d0
	sub.l	d0,d5
	lsr.l	#2,d5
	move.l	d1,d3
	and.l	d7,d1
	sub.l	d1,d3
	lsr.l	#2,d3
	add.l	d1,d0
	add.l	d3,d5
	move.l	a5,d4
	add.l	d0,d4
1$
	move.l	(a1),d0
	move.l	1(a1),d1
	add.l	a3,a1
	move.l	d0,d2
	and.l	d7,d0
	sub.l	d0,d2
	lsr.l	#2,d2
	move.l	d1,d3
	and.l	d7,d1
	sub.l	d1,d3
	lsr.l	#2,d3
	add.l	d1,d0
	add.l	d3,d2
	add.l	d0,d4
	lsr.l	#2,d4
	and.l	#$0F0F0F0F,d4
	add.l	d2,d5
	add.l	d4,d5
	move.l	(a0),d1
	move.l	d5,d3
	eor.l	d1,d3
	or.l	d1,d5
	and.l	#$FEFEFEFE,d3
	lsr.l	#1,d3
	sub.l	d3,d5
	move.l	d5,(a0)
	add.l	a3,a0
	move.l	d2,d5
	move.l	a5,d4
	add.l	d0,d4
	subq.l	#1,a2
	move.l	a2,d1
	bne	1$
	addq.l	#4,44(sp)
	addq.l	#4,48(sp)
	movem.l	44(sp),a0-a1
	subq.l	#1,a4
	move.l	a4,d1
	bne	2$
	movem.l	(sp)+,d2-d7/a2-a5
	rts

	XDEF	_ff_put_pixels8_m68k
_ff_put_pixels8_m68k
	movem.l	4(sp),a0-a1
	move.l	12(sp),d0
	subq.l	#8,d0
	move.l	16(sp),d1
1$
	move.l	(a1)+,(a0)+
	move.l	(a1)+,(a0)+
	add.l	d0,a1
	add.l	d0,a0
	subq.l	#1,d1
	bne.s	1$
	rts

	XDEF	_ff_put_pixels8_x2_m68k
_ff_put_pixels8_x2_m68k
	movem.l	d2-d4/d7,-(sp)
	move.l	#$FEFEFEFE,d7
	movem.l	20(sp),a0-a1
	move.l	28(sp),d3
	sub.l	#8,d3
	move.l	32(sp),d4
1$
	move.l	(a1)+,d0
	move.l	-3(a1),d1
	RND	d0,d1,d2
	move.l	d0,(a0)+
	move.l	(a1)+,d0
	move.l	-3(a1),d1
	RND	d0,d1,d2
	move.l	d0,(a0)+
	add.l	d3,a1
	add.l	d3,a0
	subq.l	#1,d4
	bne	1$
	movem.l	(sp)+,d2-d4/d7
	rts

	XDEF	_ff_put_pixels8_y2_m68k
_ff_put_pixels8_y2_m68k
	movem.l	d2-d7/a2-a3,-(sp)
	move.l	#$FEFEFEFE,d7
	movem.l	36(sp),a0-a1
	move.l	44(sp),a3
	lea	-8(a3),a3
	move.l	48(sp),a2
	move.l	(a1)+,d0
	move.l	(a1)+,d1
	add.l	a3,a1
1$
	move.l	(a1)+,d5
	RND	d0,d5,d6
	move.l	d0,(a0)+
	move.l	d5,d0
	move.l	(a1)+,d5
	RND	d1,d5,d6
	move.l	d1,(a0)+
	move.l	d5,d1
	add.l	a3,a1
	add.l	a3,a0
	subq.l	#1,a2
	move.l	a2,d4
	bne	1$
	movem.l	(sp)+,d2-d7/a2-a3
	rts

	XDEF	_ff_put_pixels8_xy2_m68k
_ff_put_pixels8_xy2_m68k
	movem.l	d2-d7/a2-a5,-(sp)
	move.l	52(sp),a3
	move.l	#$02020202,a5
	movem.l	44(sp),a0-a1
	move.w	#2,a4
2$
	move.l	#$03030303,d7
	move.l	56(sp),a2
	move.l	(a1),d0
	move.l	1(a1),d1
	add.l	a3,a1
	move.l	d0,d5
	and.l	d7,d0
	sub.l	d0,d5
	lsr.l	#2,d5
	move.l	d1,d3
	and.l	d7,d1
	sub.l	d1,d3
	lsr.l	#2,d3
	add.l	d1,d0
	add.l	d3,d5
	move.l	a5,d4
	add.l	d0,d4
1$
	move.l	(a1),d0
	move.l	1(a1),d1
	add.l	a3,a1
	move.l	d0,d2
	and.l	d7,d0
	sub.l	d0,d2
	lsr.l	#2,d2
	move.l	d1,d3
	and.l	d7,d1
	sub.l	d1,d3
	lsr.l	#2,d3
	add.l	d1,d0
	add.l	d3,d2
	add.l	d0,d4
	lsr.l	#2,d4
	and.l	#$0F0F0F0F,d4
	add.l	d2,d5
	add.l	d4,d5
	move.l	d5,(a0)
	add.l	a3,a0
	move.l	d2,d5
	move.l	a5,d4
	add.l	d0,d4
	subq.l	#1,a2
	move.l	a2,d1
	bne	1$
	addq.l	#4,44(sp)
	addq.l	#4,48(sp)
	movem.l	44(sp),a0-a1
	subq.l	#1,a4
	move.l	a4,d1
	bne	2$
	movem.l	(sp)+,d2-d7/a2-a5
	rts

	XDEF	_ff_put_no_rnd_pixels8_x2_m68k
_ff_put_no_rnd_pixels8_x2_m68k
	movem.l	d2-d4/d7,-(sp)
	move.l	#$FEFEFEFE,d7
	movem.l	20(sp),a0-a1
	move.l	28(sp),d3
	sub.l	#8,d3
	move.l	32(sp),d4
1$
	move.l	(a1)+,d0
	move.l	-3(a1),d1
	NORND	d0,d1,d2
	move.l	d0,(a0)+
	move.l	(a1)+,d0
	move.l	-3(a1),d1
	NORND	d0,d1,d2
	move.l	d0,(a0)+
	add.l	d3,a1
	add.l	d3,a0
	subq.l	#1,d4
	bne	1$
	movem.l	(sp)+,d2-d4/d7
	rts

	XDEF	_ff_put_no_rnd_pixels8_y2_m68k
_ff_put_no_rnd_pixels8_y2_m68k
	movem.l	d2-d7/a2-a3,-(sp)
	move.l	#$FEFEFEFE,d7
	movem.l	36(sp),a0-a1
	move.l	44(sp),a3
	lea	-8(a3),a3
	move.l	48(sp),a2
	move.l	(a1)+,d0
	move.l	(a1)+,d1
	add.l	a3,a1
1$
	move.l	(a1)+,d5
	NORND	d0,d5,d6
	move.l	d0,(a0)+
	move.l	d5,d0
	move.l	(a1)+,d5
	NORND	d1,d5,d6
	move.l	d1,(a0)+
	move.l	d5,d1
	add.l	a3,a1
	add.l	a3,a0
	subq.l	#1,a2
	move.l	a2,d4
	bne	1$
	movem.l	(sp)+,d2-d7/a2-a3
	rts

	XDEF	_ff_put_no_rnd_pixels8_xy2_m68k
_ff_put_no_rnd_pixels8_xy2_m68k
	movem.l	d2-d7/a2-a5,-(sp)
	move.l	52(sp),a3
	move.l	#$01010101,a5
	movem.l	44(sp),a0-a1
	move.w	#2,a4
2$
	move.l	#$03030303,d7
	move.l	56(sp),a2
	move.l	(a1),d0
	move.l	1(a1),d1
	add.l	a3,a1
	move.l	d0,d5
	and.l	d7,d0
	sub.l	d0,d5
	lsr.l	#2,d5
	move.l	d1,d3
	and.l	d7,d1
	sub.l	d1,d3
	lsr.l	#2,d3
	add.l	d1,d0
	add.l	d3,d5
	move.l	a5,d4
	add.l	d0,d4
1$
	move.l	(a1),d0
	move.l	1(a1),d1
	add.l	a3,a1
	move.l	d0,d2
	and.l	d7,d0
	sub.l	d0,d2
	lsr.l	#2,d2
	move.l	d1,d3
	and.l	d7,d1
	sub.l	d1,d3
	lsr.l	#2,d3
	add.l	d1,d0
	add.l	d3,d2
	add.l	d0,d4
	lsr.l	#2,d4
	and.l	#$0F0F0F0F,d4
	add.l	d2,d5
	add.l	d4,d5
	move.l	d5,(a0)
	add.l	a3,a0
	move.l	d2,d5
	move.l	a5,d4
	add.l	d0,d4
	subq.l	#1,a2
	move.l	a2,d1
	bne	1$
	addq.l	#4,44(sp)
	addq.l	#4,48(sp)
	movem.l	44(sp),a0-a1
	subq.l	#1,a4
	move.l	a4,d1
	bne	2$
	movem.l	(sp)+,d2-d7/a2-a5
	rts

	XDEF	_ff_avg_pixels8_m68k
_ff_avg_pixels8_m68k
	movem.l	d2-d4/d7,-(sp)
	move.l	#$FEFEFEFE,d7
	movem.l	20(sp),a0-a1
	move.l	28(sp),d3
	sub.l	#8,d3
	move.l	32(sp),d4
1$
	move.l	(a1)+,d0
	move.l	(a0),d1
	RND	d0,d1,d2
	move.l	d0,(a0)+
	move.l	(a1)+,d0
	move.l	(a0),d1
	RND	d0,d1,d2
	move.l	d0,(a0)+
	add.l	d3,a1
	add.l	d3,a0
	subq.l	#1,d4
	bne	1$
	movem.l	(sp)+,d2-d4/d7
	rts

	XDEF	_ff_avg_pixels8_x2_m68k
_ff_avg_pixels8_x2_m68k
	movem.l	d2-d4/d7,-(sp)
	move.l	#$FEFEFEFE,d7
	movem.l	20(sp),a0-a1
	move.l	28(sp),d3
	sub.l	#8,d3
	move.l	32(sp),d4
1$
	move.l	(a1)+,d0
	move.l	-3(a1),d1
	RND	d0,d1,d2
	move.l	(a0),d1
	RND	d0,d1,d2
	move.l	d0,(a0)+
	move.l	(a1)+,d0
	move.l	-3(a1),d1
	RND	d0,d1,d2
	move.l	(a0),d1
	RND	d0,d1,d2
	move.l	d0,(a0)+
	add.l	d3,a1
	add.l	d3,a0
	subq.l	#1,d4
	bne	1$
	movem.l	(sp)+,d2-d4/d7
	rts

	XDEF	_ff_avg_pixels8_y2_m68k
_ff_avg_pixels8_y2_m68k
	movem.l	d2-d7/a2-a3,-(sp)
	move.l	#$FEFEFEFE,d7
	movem.l	36(sp),a0-a1
	move.l	44(sp),a3
	lea	-8(a3),a3
	move.l	48(sp),a2
	move.l	(a1)+,d0
	move.l	(a1)+,d1
	add.l	a3,a1
1$
	move.l	(a1)+,d5
	RND	d0,d5,d6
	move.l	(a0),d4
	RND	d0,d4,d6
	move.l	d0,(a0)+
	move.l	d5,d0
	move.l	(a1)+,d5
	RND	d1,d5,d6
	move.l	(a0),d4
	RND	d1,d4,d6
	move.l	d1,(a0)+
	move.l	d5,d1
	add.l	a3,a1
	add.l	a3,a0
	subq.l	#1,a2
	move.l	a2,d4
	bne	1$
	movem.l	(sp)+,d2-d7/a2-a3
	rts

	XDEF	_ff_avg_pixels8_xy2_m68k
_ff_avg_pixels8_xy2_m68k
	movem.l	d2-d7/a2-a5,-(sp)
	move.l	52(sp),a3
	move.l	#$02020202,a5
	movem.l	44(sp),a0-a1
	move.w	#2,a4
2$
	move.l	#$03030303,d7
	move.l	56(sp),a2
	move.l	(a1),d0
	move.l	1(a1),d1
	add.l	a3,a1
	move.l	d0,d5
	and.l	d7,d0
	sub.l	d0,d5
	lsr.l	#2,d5
	move.l	d1,d3
	and.l	d7,d1
	sub.l	d1,d3
	lsr.l	#2,d3
	add.l	d1,d0
	add.l	d3,d5
	move.l	a5,d4
	add.l	d0,d4
1$
	move.l	(a1),d0
	move.l	1(a1),d1
	add.l	a3,a1
	move.l	d0,d2
	and.l	d7,d0
	sub.l	d0,d2
	lsr.l	#2,d2
	move.l	d1,d3
	and.l	d7,d1
	sub.l	d1,d3
	lsr.l	#2,d3
	add.l	d1,d0
	add.l	d3,d2
	add.l	d0,d4
	lsr.l	#2,d4
	and.l	#$0F0F0F0F,d4
	add.l	d2,d5
	add.l	d4,d5
	move.l	(a0),d1
	move.l	d5,d3
	eor.l	d1,d3
	or.l	d1,d5
	and.l	#$FEFEFEFE,d3
	lsr.l	#1,d3
	sub.l	d3,d5
	move.l	d5,(a0)
	add.l	a3,a0
	move.l	d2,d5
	move.l	a5,d4
	add.l	d0,d4
	subq.l	#1,a2
	move.l	a2,d1
	bne	1$
	addq.l	#4,44(sp)
	addq.l	#4,48(sp)
	movem.l	44(sp),a0-a1
	subq.l	#1,a4
	move.l	a4,d1
	bne	2$
	movem.l	(sp)+,d2-d7/a2-a5
	rts

	END
