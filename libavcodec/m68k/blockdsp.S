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

* The clearing of coefficient blocks (blockdsp.c) for the 68020.

	SECTION	blockdsp,CODE
	XDEF	_ff_clear_block_m68k
	XDEF	_ff_clear_blocks_m68k

* A0 = the end, D0-D7 and A1-A4 zero: 48 bytes at a time
ZEROS	MACRO
	moveq	#0,d0
	moveq	#0,d1
	moveq	#0,d2
	moveq	#0,d3
	moveq	#0,d4
	moveq	#0,d5
	moveq	#0,d6
	moveq	#0,d7
	move.l	d0,a1
	move.l	d0,a2
	move.l	d0,a3
	move.l	d0,a4
	ENDM

* void ff_clear_block_m68k(int16_t *block)
_ff_clear_block_m68k
	move.l	4(sp),a0
	movem.l	d2-d7/a2-a4,-(sp)
	lea	128(a0),a0
	ZEROS
	movem.l	d0-d7/a1-a4,-(a0)
	movem.l	d0-d7/a1-a4,-(a0)
	movem.l	d0-d7,-(a0)
	movem.l	(sp)+,d2-d7/a2-a4
	rts

* void ff_clear_blocks_m68k(int16_t *blocks): six of them
_ff_clear_blocks_m68k
	move.l	4(sp),a0
	movem.l	d2-d7/a2-a4,-(sp)
	lea	768(a0),a0
	ZEROS
	movem.l	d0-d7/a1-a4,-(a0)
	movem.l	d0-d7/a1-a4,-(a0)
	movem.l	d0-d7/a1-a4,-(a0)
	movem.l	d0-d7/a1-a4,-(a0)
	movem.l	d0-d7/a1-a4,-(a0)
	movem.l	d0-d7/a1-a4,-(a0)
	movem.l	d0-d7/a1-a4,-(a0)
	movem.l	d0-d7/a1-a4,-(a0)
	movem.l	d0-d7/a1-a4,-(a0)
	movem.l	d0-d7/a1-a4,-(a0)
	movem.l	d0-d7/a1-a4,-(a0)
	movem.l	d0-d7/a1-a4,-(a0)
	movem.l	d0-d7/a1-a4,-(a0)
	movem.l	d0-d7/a1-a4,-(a0)
	movem.l	d0-d7/a1-a4,-(a0)
	movem.l	d0-d7/a1-a4,-(a0)
	movem.l	(sp)+,d2-d7/a2-a4
	rts
	END
