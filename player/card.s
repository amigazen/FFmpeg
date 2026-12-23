* card.s - two lines of YUV 4:2:0 to the pixels of a graphics card, for the
* 68020 and up.
*
* void card_rows16(const uint8_t *y, int ystep, const uint8_t *u, int v_u,
*		void *dst, int dstep, const void *tab, int pairs)
* void card_rows32(...)
*	ystep and dstep lead to the second line, v_u from U to V.
*
* tab: for each U a pointer to the blue of Y = 0 and an offset for green;
* then for each V pointers to red and to green (convert.c).  Red, green and
* blue have bits of their own, in the order of the card, so they add up.

	SECTION	card,CODE
	XDEF	_card_rows16
	XDEF	_card_rows32

START	MACRO
	movem.l	d2-d7/a2-a6,-(sp)
	move.l	48(sp),a0
	move.l	52(sp),d6
	move.l	56(sp),a2
	move.l	60(sp),d7
	move.l	64(sp),a1
	move.l	68(sp),d5
	move.l	72(sp),a6
	move.l	76(sp),d3
	ENDM

* a3 red, a4 green, a5 blue for the next two pixels of both lines
COLOUR	MACRO
	moveq	#0,d0
	move.b	(a2),d0
	move.l	0(a6,d0.w*8),a5
	move.l	4(a6,d0.w*8),d4
	move.b	0(a2,d7.l),d0
	addq.l	#1,a2
	lea	2048(a6),a4
	lea	0(a4,d0.w*8),a4
	move.l	(a4)+,a3
	move.l	(a4),a4
	add.l	d4,a4
	ENDM

* \1: the brightness, \2: where to.  d0, d2: high parts are 0
PAIR16	MACRO
	move.b	\1,d0
	move.w	0(a3,d0.w*2),d1
	add.w	0(a4,d0.w*2),d1
	add.w	0(a5,d0.w*2),d1
	swap	d1
	move.b	\2,d0
	move.w	0(a3,d0.w*2),d1
	add.w	0(a4,d0.w*2),d1
	add.w	0(a5,d0.w*2),d1
	ENDM

ONE32	MACRO
	move.b	\1,d0
	move.l	0(a3,d0.w*4),d1
	add.l	0(a4,d0.w*4),d1
	add.l	0(a5,d0.w*4),d1
	ENDM

_card_rows16
	START
loop16
	COLOUR
	moveq	#0,d0
	PAIR16	<0(a0,d6.l)>,<1(a0,d6.l)>
	move.l	d1,0(a1,d5.l)
	PAIR16	(a0)+,(a0)+
	move.l	d1,(a1)+
	subq.l	#1,d3
	bne	loop16
	movem.l	(sp)+,d2-d7/a2-a6
	rts

_card_rows32
	START
loop32
	COLOUR
	moveq	#0,d0
	ONE32	<0(a0,d6.l)>
	move.l	d1,0(a1,d5.l)
	ONE32	<1(a0,d6.l)>
	move.l	d1,4(a1,d5.l)
	ONE32	(a0)+
	move.l	d1,(a1)+
	ONE32	(a0)+
	move.l	d1,(a1)+
	subq.l	#1,d3
	bne	loop32
	movem.l	(sp)+,d2-d7/a2-a6
	rts
	END
