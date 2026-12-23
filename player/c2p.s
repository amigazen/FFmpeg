* c2p.s - chunky pixels to bitplanes, for the 68020 and up.
*
* void c2p_high(const uint8_t *src, uint32_t *low, uint8_t **planes, int n);
*	n groups of 32 pixels: their high nibbles to four planes (bits 4-7,
*	planes[0] is bit 4), their low ones, packed, to low[4 * n].
* void c2p_low(const uint32_t *low, uint8_t **planes, int n);
*	n groups of 32 packed nibbles to four planes.
*
* Packed: the first pixel of eight is the high nibble of byte 0, the fifth
* its low nibble, the second the high nibble of byte 1, and so on.

	SECTION	c2p,CODE
	XDEF	_c2p_high
	XDEF	_c2p_low

* The bits \4 of \1 change places with the bits \4 << \5 of \2.
* \3 is lost.
MERGE	MACRO
	move.l	\2,\3
	lsr.l	#\5,\3
	eor.l	\1,\3
	and.l	\4,\3
	eor.l	\3,\1
	lsl.l	#\5,\3
	eor.l	\3,\2
	ENDM

* The low word of \1 changes places with the high word of \2.
WORDS	MACRO
	swap	\2
	eor.w	\1,\2
	eor.w	\2,\1
	eor.w	\1,\2
	swap	\2
	ENDM

* d0-d3: 32 packed nibbles.  Then d0 is bit 3, d1 bit 2, d2 1, d3 0
PLANES	MACRO
	WORDS	d0,d2
	WORDS	d1,d3
	MERGE	d0,d1,d4,d5,8
	MERGE	d2,d3,d4,d5,8
	MERGE	d0,d2,d4,d6,2
	MERGE	d1,d3,d4,d6,2
	MERGE	d0,d1,d4,d7,1
	MERGE	d2,d3,d4,d7,1
	ENDM

_c2p_high
	movem.l	d2-d7/a2-a6,-(sp)
	move.l	48(sp),a0
	move.l	52(sp),a5
	move.l	56(sp),a6
	movem.l	(a6),a1-a4
	move.l	60(sp),a6
	move.l	#$33333333,d6
	move.l	#$55555555,d7
high
	move.l	(a0)+,d0
	move.l	(a0)+,d1
	MERGE	d0,d1,d2,#$0F0F0F0F,4
	move.l	d1,(a5)+
	move.l	(a0)+,d1
	move.l	(a0)+,d2
	MERGE	d1,d2,d3,#$0F0F0F0F,4
	move.l	d2,(a5)+
	move.l	(a0)+,d2
	move.l	(a0)+,d3
	MERGE	d2,d3,d4,#$0F0F0F0F,4
	move.l	d3,(a5)+
	move.l	(a0)+,d3
	move.l	(a0)+,d4
	MERGE	d3,d4,d5,#$0F0F0F0F,4
	move.l	d4,(a5)+
	move.l	#$00FF00FF,d5
	PLANES
	move.l	d0,(a4)+
	move.l	d1,(a3)+
	move.l	d2,(a2)+
	move.l	d3,(a1)+
	subq.l	#1,a6
	move.l	a6,d4
	bne	high
	movem.l	(sp)+,d2-d7/a2-a6
	rts

_c2p_low
	movem.l	d2-d7/a2-a6,-(sp)
	move.l	48(sp),a0
	move.l	52(sp),a6
	movem.l	(a6),a1-a4
	move.l	56(sp),a6
	move.l	#$00FF00FF,d5
	move.l	#$33333333,d6
	move.l	#$55555555,d7
low
	movem.l	(a0)+,d0-d3
	PLANES
	move.l	d0,(a4)+
	move.l	d1,(a3)+
	move.l	d2,(a2)+
	move.l	d3,(a1)+
	subq.l	#1,a6
	move.l	a6,d4
	bne	low
	movem.l	(sp)+,d2-d7/a2-a6
	rts
	END
