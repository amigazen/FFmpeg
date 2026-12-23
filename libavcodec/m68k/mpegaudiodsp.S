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

* MPEG audio synthesis (mpegaudiodsp_template.c, dct32_template.c) for the
* 68020, with exactly the same results.  The 68060 has no 32x32 -> 64 bit
* multiply and has to emulate it, as it does for the C versions.

	SECTION	mpadsp,CODE
	XDEF	_ff_mpadsp_apply_window_m68k
	XDEF	_ff_dct32_m68k

* The sums: D2:D3, and D4:D5 for the sample at the other end.
* sum += p[\1] * w[\2]
MACS	MACRO
	move.l	\1(a2),d0
	muls.l	\2(a0),d1:d0
	add.l	d0,d3
	addx.l	d1,d2
	ENDM

MLSS	MACRO
	move.l	\1(a2),d0
	muls.l	\2(a0),d1:d0
	sub.l	d0,d3
	subx.l	d1,d2
	ENDM

* sum +- p[\2] * w[\3], sum2 -= p[\2] * w2[\3]; \1 = add or sub
MAC2	MACRO
	move.l	\2(a2),d6
	move.l	\3(a0),d0
	muls.l	d6,d1:d0
	\1.l	d0,d3
	\1x.l	d1,d2
	muls.l	\3(a1),d1:d6
	sub.l	d6,d5
	subx.l	d1,d4
	ENDM

* D0.w = clipped sum >> 24; the low 24 bits stay in the sum
ROUND	MACRO
	move.l	d3,d1
	rol.l	#8,d1
	move.l	d2,d0
	lsl.l	#8,d0
	move.b	d1,d0
	and.l	#$ffffff,d3
	moveq	#0,d2
	move.w	d0,d1
	ext.l	d1
	cmp.l	d0,d1
	beq.s	ok\@
	tst.l	d0
	smi	d0
	ext.w	d0
	eor.w	#$7fff,d0
ok\@
	ENDM

* void ff_mpadsp_apply_window_m68k(int32_t *synth_buf, int32_t *window,
*				   int *dither_state, int16_t *samples,
*				   ptrdiff_t incr)
_ff_mpadsp_apply_window_m68k
	movem.l	d2-d7/a2-a6,-(sp)
	move.l	48(sp),a6		; synth_buf
	move.l	52(sp),a0		; w
	move.l	56(sp),a1
	move.l	(a1),d3
	move.l	60(sp),a3		; samples
	move.l	64(sp),d0
	add.l	d0,d0
	move.l	d0,a5			; bytes between samples
	move.l	d0,d1
	lsl.l	#5,d0
	sub.l	d1,d0
	lea	0(a3,d0.l),a4		; the last sample

	move.l	a6,a1
	lea	2048(a6),a2
	moveq	#7,d0
wcopy
	move.l	(a1)+,(a2)+
	move.l	(a1)+,(a2)+
	move.l	(a1)+,(a2)+
	move.l	(a1)+,(a2)+
	dbf	d0,wcopy

	lea	31*4(a0),a1		; w2
	moveq	#0,d2
	tst.l	d3
	bpl.s	wpos
	moveq	#-1,d2
wpos
	lea	16*4(a6),a2
	MACS	0,0
	MACS	256,256
	MACS	512,512
	MACS	768,768
	MACS	1024,1024
	MACS	1280,1280
	MACS	1536,1536
	MACS	1792,1792
	lea	48*4(a6),a2
	MLSS	0,128
	MLSS	256,384
	MLSS	512,640
	MLSS	768,896
	MLSS	1024,1152
	MLSS	1280,1408
	MLSS	1536,1664
	MLSS	1792,1920
	ROUND
	move.w	d0,(a3)
	add.l	a5,a3
	addq.l	#4,a0

	moveq	#1,d7
wloop
	moveq	#0,d4
	moveq	#0,d5
	lea	16*4(a6,d7.l*4),a2
	MAC2	add,0,0
	MAC2	add,256,256
	MAC2	add,512,512
	MAC2	add,768,768
	MAC2	add,1024,1024
	MAC2	add,1280,1280
	MAC2	add,1536,1536
	MAC2	add,1792,1792
	moveq	#48,d0
	sub.l	d7,d0
	lea	0(a6,d0.l*4),a2
	MAC2	sub,0,128
	MAC2	sub,256,384
	MAC2	sub,512,640
	MAC2	sub,768,896
	MAC2	sub,1024,1152
	MAC2	sub,1280,1408
	MAC2	sub,1536,1664
	MAC2	sub,1792,1920
	ROUND
	move.w	d0,(a3)
	add.l	a5,a3
	add.l	d5,d3
	addx.l	d4,d2
	ROUND
	move.w	d0,(a4)
	sub.l	a5,a4
	addq.l	#4,a0
	subq.l	#4,a1
	addq.l	#1,d7
	moveq	#16,d0
	cmp.l	d0,d7
	bne	wloop

	lea	32*4(a6),a2
	MLSS	0,128
	MLSS	256,384
	MLSS	512,640
	MLSS	768,896
	MLSS	1024,1152
	MLSS	1280,1408
	MLSS	1536,1664
	MLSS	1792,1920
	ROUND
	move.w	d0,(a3)
	move.l	56(sp),a1
	move.l	d3,(a1)
	movem.l	(sp)+,d2-d7/a2-a6
	rts

* The 32-point DCT.  The constants are cosines times 2^32, val0-val31 are
* on the stack.
COS0_0	EQU	1075036753
COS0_1	EQU	1085490621
COS0_2	EQU	1106914669
COS0_3	EQU	1140405281
COS0_4	EQU	1187781572
COS0_5	EQU	1251843312
COS0_6	EQU	1336817425
COS0_7	EQU	1449139879
COS0_8	EQU	1598879467
COS0_9	EQU	1802489638
COS0_10	EQU	2088574387
COS0_11	EQU	1255676567
COS0_12	EQU	1593609622
COS0_13	EQU	1104762768
COS0_14	EQU	1829445839
COS0_15	EQU	1367679739
COS1_0	EQU	1078937202
COS1_1	EQU	1122057232
COS1_2	EQU	1217503044
COS1_3	EQU	1389039203
COS1_4	EQU	1692549166
COS1_5	EQU	1138893993
COS1_6	EQU	1849463489
COS1_7	EQU	1369329156
COS2_0	EQU	1094777670
COS2_1	EQU	1291378312
COS2_2	EQU	1932684223
COS2_3	EQU	1375954754
COS3_0	EQU	1162209775
COS3_1	EQU	1402911301
COS4_0	EQU	1518500250

BFLY	MACRO
	move.l	d0,d2
	sub.l	d1,d2
	add.l	d1,d0
	move.l	d0,\1*4(sp)
	lsl.l	#\4,d2
	muls.l	#\3,d1:d2
	move.l	d1,\2*4(sp)
	ENDM

BF	MACRO
	move.l	\1*4(sp),d0
	move.l	\2*4(sp),d1
	BFLY	\1,\2,\3,\4
	ENDM

BF0	MACRO
	move.l	\1*4(a0),d0
	move.l	\2*4(a0),d1
	BFLY	\1,\2,\3,\4
	ENDM

ADDV	MACRO
	move.l	\2*4(sp),d0
	add.l	d0,\1*4(sp)
	ENDM

BF1	MACRO
	BF	\1,\2,COS4_0,1
	BF	\3,\4,-COS4_0,1
	add.l	d1,\3*4(sp)
	ENDM

BF2	MACRO
	BF	\1,\2,COS4_0,1
	BF	\3,\4,-COS4_0,1
	add.l	d1,\3*4(sp)
	ADDV	\1,\3
	ADDV	\3,\2
	add.l	d1,\2*4(sp)
	ENDM

* out[\1] = val\2
OUT	MACRO
	move.l	\2*4(sp),\1*4(a1)
	ENDM

* out[\1] = val\2 + val\3
OUT2	MACRO
	move.l	\2*4(sp),d0
	add.l	\3*4(sp),d0
	move.l	d0,\1*4(a1)
	ENDM

* void ff_dct32_m68k(int *out, const int *tab)
_ff_dct32_m68k
	move.l	d2,-(sp)
	lea	-128(sp),sp
	move.l	136(sp),a1
	move.l	140(sp),a0
	BF0	0,31,COS0_0,1
	BF0	15,16,COS0_15,5
	BF	0,15,COS1_0,1
	BF	16,31,-COS1_0,1
	BF0	7,24,COS0_7,1
	BF0	8,23,COS0_8,1
	BF	7,8,COS1_7,4
	BF	23,24,-COS1_7,4
	BF	0,7,COS2_0,1
	BF	8,15,-COS2_0,1
	BF	16,23,COS2_0,1
	BF	24,31,-COS2_0,1
	BF0	3,28,COS0_3,1
	BF0	12,19,COS0_12,2
	BF	3,12,COS1_3,1
	BF	19,28,-COS1_3,1
	BF0	4,27,COS0_4,1
	BF0	11,20,COS0_11,2
	BF	4,11,COS1_4,1
	BF	20,27,-COS1_4,1
	BF	3,4,COS2_3,3
	BF	11,12,-COS2_3,3
	BF	19,20,COS2_3,3
	BF	27,28,-COS2_3,3
	BF	0,3,COS3_0,1
	BF	4,7,-COS3_0,1
	BF	8,11,COS3_0,1
	BF	12,15,-COS3_0,1
	BF	16,19,COS3_0,1
	BF	20,23,-COS3_0,1
	BF	24,27,COS3_0,1
	BF	28,31,-COS3_0,1
	BF0	1,30,COS0_1,1
	BF0	14,17,COS0_14,3
	BF	1,14,COS1_1,1
	BF	17,30,-COS1_1,1
	BF0	6,25,COS0_6,1
	BF0	9,22,COS0_9,1
	BF	6,9,COS1_6,2
	BF	22,25,-COS1_6,2
	BF	1,6,COS2_1,1
	BF	9,14,-COS2_1,1
	BF	17,22,COS2_1,1
	BF	25,30,-COS2_1,1
	BF0	2,29,COS0_2,1
	BF0	13,18,COS0_13,3
	BF	2,13,COS1_2,1
	BF	18,29,-COS1_2,1
	BF0	5,26,COS0_5,1
	BF0	10,21,COS0_10,1
	BF	5,10,COS1_5,2
	BF	21,26,-COS1_5,2
	BF	2,5,COS2_2,1
	BF	10,13,-COS2_2,1
	BF	18,21,COS2_2,1
	BF	26,29,-COS2_2,1
	BF	1,2,COS3_1,2
	BF	5,6,-COS3_1,2
	BF	9,10,COS3_1,2
	BF	13,14,-COS3_1,2
	BF	17,18,COS3_1,2
	BF	21,22,-COS3_1,2
	BF	25,26,COS3_1,2
	BF	29,30,-COS3_1,2
	BF1	0,1,2,3
	BF2	4,5,6,7
	BF1	8,9,10,11
	BF2	12,13,14,15
	BF1	16,17,18,19
	BF2	20,21,22,23
	BF1	24,25,26,27
	BF2	28,29,30,31
	ADDV	8,12
	ADDV	12,10
	ADDV	10,14
	ADDV	14,9
	ADDV	9,13
	ADDV	13,11
	ADDV	11,15
	OUT	0,0
	OUT	16,1
	OUT	8,2
	OUT	24,3
	OUT	4,4
	OUT	20,5
	OUT	12,6
	OUT	28,7
	OUT	2,8
	OUT	18,9
	OUT	10,10
	OUT	26,11
	OUT	6,12
	OUT	22,13
	OUT	14,14
	OUT	30,15
	ADDV	24,28
	ADDV	28,26
	ADDV	26,30
	ADDV	30,25
	ADDV	25,29
	ADDV	29,27
	ADDV	27,31
	OUT2	1,16,24
	OUT2	17,17,25
	OUT2	9,18,26
	OUT2	25,19,27
	OUT2	5,20,28
	OUT2	21,21,29
	OUT2	13,22,30
	OUT2	29,23,31
	OUT2	3,24,20
	OUT2	19,25,21
	OUT2	11,26,22
	OUT2	27,27,23
	OUT2	7,28,18
	OUT2	23,29,19
	OUT2	15,30,17
	OUT	31,31
	lea	128(sp),sp
	move.l	(sp)+,d2
	rts
	END
