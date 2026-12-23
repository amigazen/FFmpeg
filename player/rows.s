* rows.s - two lines of YUV 4:2:0 to the film palette of convert.c, for the
* 68020 and up.
*
* void yuv_rows(const uint8_t *y1, const uint8_t *y2, uint8_t *d1, uint8_t *d2,
*		const uint8_t *u, const uint8_t *v, const uint16_t *tab,
*		int quads, uint32_t dither1, uint32_t dither2)
*
* A pixel is 16 * brightness + tint.  Four at a time: Y - Y / 16 + dither
* cannot carry into the next byte, and its high nibble is the brightness.
* tab holds the tints of two pixels for a U, and next to it for the same V.

	SECTION	rows,CODE
	XDEF	_yuv_rows

LUMA	MACRO
	move.l	(\1)+,d0
	move.l	d0,d1
	lsr.l	#4,d1
	and.l	d7,d1
	sub.l	d1,d0
	add.l	\3,d0
	and.l	d5,d0
	or.l	d3,d0
	move.l	d0,(\2)+
	ENDM

_yuv_rows
	movem.l	d2-d7/a2-a6,-(sp)
	movem.l	48(sp),a0-a6
	move.l	76(sp),d4
	ble.s	done
	move.l	#$F0F0F0F0,d5
	move.l	80(sp),d6
	move.l	#$0F0F0F0F,d7
	moveq	#0,d2
loop
	move.b	(a4)+,d2
	move.w	0(a6,d2.l*4),d3
	move.b	(a5)+,d2
	add.w	2(a6,d2.l*4),d3
	swap	d3
	move.b	(a4)+,d2
	move.w	0(a6,d2.l*4),d3
	move.b	(a5)+,d2
	add.w	2(a6,d2.l*4),d3
	LUMA	a0,a2,d6
	rol.w	#8,d3			; the other way round on the next line
	swap	d3
	rol.w	#8,d3
	swap	d3
	LUMA	a1,a3,84(sp)
	subq.l	#1,d4
	bne.s	loop
done
	movem.l	(sp)+,d2-d7/a2-a6
	rts
	END
