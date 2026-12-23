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

* The same tables and results as yuv2rgb_c_24_rgb (yuv2rgb.c).

	SECTION	yuv2rgb,CODE
	XDEF	_ff_yuv420_rgb24_m68k
_ff_yuv420_rgb24_m68k
	movem.l	d2-d7/a2-a6,-(sp)
	movem.l	48(sp),a5-a6		; dst1, dst2
	movem.l	56(sp),a0-a1		; y1, y2
	movem.l	64(sp),d3-d5		; u, v, pairs
	move.l	d5,d2
	ble	yrdone
	move.l	76(sp),d5		; rv
	move.l	80(sp),d7		; gu
	move.l	88(sp),d6		; bu
	moveq	#0,d0
	moveq	#0,d1
yrloop
	move.l	d4,a2			; the tables for this V and U
	move.b	(a2),d1
	addq.l	#1,d4
	move.l	84(sp),a4		; gv
	move.l	0(a4,d1.l*4),a3
	move.l	d5,a2
	move.l	0(a2,d1.l*4),a2
	move.l	d3,a4
	move.b	(a4),d1
	addq.l	#1,d3
	move.l	d7,a4
	add.l	0(a4,d1.l*4),a3
	move.l	d6,a4
	move.l	0(a4,d1.l*4),a4
	move.b	(a0)+,d0
	move.b	0(a2,d0.l),(a5)+
	move.b	0(a3,d0.l),(a5)+
	move.b	0(a4,d0.l),(a5)+
	move.b	(a0)+,d0
	move.b	0(a2,d0.l),(a5)+
	move.b	0(a3,d0.l),(a5)+
	move.b	0(a4,d0.l),(a5)+
	move.b	(a1)+,d0
	move.b	0(a2,d0.l),(a6)+
	move.b	0(a3,d0.l),(a6)+
	move.b	0(a4,d0.l),(a6)+
	move.b	(a1)+,d0
	move.b	0(a2,d0.l),(a6)+
	move.b	0(a3,d0.l),(a6)+
	move.b	0(a4,d0.l),(a6)+
	subq.l	#1,d2
	bne	yrloop
yrdone
	movem.l	(sp)+,d2-d7/a2-a6
	rts
	END
