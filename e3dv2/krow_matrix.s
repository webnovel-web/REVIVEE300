/* DV2D52-D develop loops (compact-1read), MN10300 base ISA and mulq.
   void ksegs(U *dst, KHead *h): h->count segments of packed Y0/Cb/Y1/Cr pairs in place. A
   segment is at most 32 pairs of one row, the width of a grain tile; h->segs holds its grain
   words and its number of four-pair groups. h->step is added to the destination after each
   segment: row pitch - segment walks down a block. kplain is the same without grain.
   Per pair: one source load, one memo load per distinct Y, half a grain load, one store,
   all uncached. Only the curve and edge tables of _kcol may be read through the cached
   window: h->curve and h->edge say where to read them.
   These are the fastest pieces of the DV2D43-D body comparison put together: blocks, cached
   tables, the DV2D42-D lookup (the DV2D40-D one without grain) and mulq.
   Registers in the loops: a2 destination, a3 grain words, a1 memo, a0 the grain word of two
   pairs or the memo row, d0..d3 scratch. No calls leave this file; _kfill, _kcol and _kclamp
   share the frame. */
	.text
	/* KHead */
	.equ K_GRAIN,  12
	.equ K_MEMO,   24
	.equ K_CURVE,  28
	.equ K_EDGE,   32
	.equ K_MISS,   36
	.equ K_SEGS,   48
	.equ K_COUNT,  52
	.equ K_STEP,   56
	/* frame; (0..15) is the callee area, (0) the return address of calls */
	.equ F_HEAD,   16
	.equ F_COUNT,  20	/* segments left */
	.equ F_STEP,   24
	.equ F_GROUP,  28	/* four-pair groups left in the segment */
	.equ F_SEGS,   32	/* next segment */
	.equ F_CURVE,  40
	.equ F_EDGE,   44
	.equ F_MEMO,   48
	.equ F_MISS,   52
	.equ S_A0,     56
	.equ S_RA,     60	/* _kfill */
	.equ S_A2,     64
	.equ S_A3,     68
	.equ S_BASE,   72	/* uncached memo + chroma */
	.equ S_A,      76
	.equ S_B,      80
	.equ S_W,      84
	.equ S_TAG,    88
	.equ C_CB,     92	/* _kcol: Cb, Cr and the chroma terms of R, G, B */
	.equ C_CR,     96
	.equ C_AR,     100
	.equ C_AG,     104
	.equ C_AB,     108
	.equ C_Y,      112
	.equ C_R,      116
	.equ C_G,      120
	.equ C_B,      124
	.equ C_C0,     128
	.equ C_C1,     132
	.equ C_C2,     136
	.equ FRAME,    140

	/* d0 = converted pair of source word k. */
	.macro LOOKUP40 k
	mov (4*\k,a2),d0
	mov d0,d1
	lsr 11,d1
	and 0x3e000,d1		/* (Cr&31)<<13 */
	mov d0,d2
	and 0x1f00,d2		/* (Cb&31)<<8 */
	or d2,d1
	asl2 d1
	mov d1,a0
	add a1,a0
	mov d0,d2
	extbu d2
	asl2 d2
	mov (d2,a0),d3		/* entry of Y0 */
	mov d0,d1
	lsr 14,d1
	and 0x3fc,d1
	cmp d1,d2
	beq 4f
	mov (d1,a0),d1		/* entry of Y1 */
5:	mov d0,d2
	and 0xe000e000,d2
	lsr 13,d2
	mov d2,d0
	asl 19,d0
	or d0,d2		/* expected tag in bits 16..23 */
	mov d3,d0
	xor d2,d0
	xor d1,d2
	or d0,d2
	and 0xff0000,d2
	bne 6f
7:	mov d3,d0		/* bytewise (a+b+1)>>1 of both chroma fields */
	or d1,d0
	mov d3,d2
	xor d1,d2
	and 0xfe00fe00,d2
	lsr 1,d2
	sub d2,d0
	and 0xff00ff00,d0
	extbu d3
	or d3,d0
	extbu d1
	asl 16,d1
	or d1,d0
	.subsection 1
4:	mov d3,d1
	bra 5b
6:	mov (4*\k,a2),d0
	calls _kfill
	jmp 7b
	.subsection 0
	.endm

	.macro LOOKUP42 k
	mov (4*\k,a2),d0
	mov d0,d1
	asl2 d1
	and 0x7ffc,d1		/* Y0*4 + (Cb&31)<<10 */
	mov d0,d2
	lsr 9,d2
	and 0xf8000,d2		/* (Cr&31)<<15 */
	or d2,d1
	mov (d1,a1),d3		/* entry of Y0 */
	mov d0,d2
	lsr 16,d2
	xor d0,d2
	and 0xff,d2
	beq 4f
	asl2 d2
	xor d1,d2
	mov (d2,a1),d1		/* entry of Y1 */
	mov d0,(S_W,sp)
5:	mov d0,d2
	and 0xe000e000,d2
	lsr 13,d2
	mov d2,d0
	asl 19,d0
	or d0,d2		/* expected tag in bits 16..23 */
	mov d3,d0
	xor d2,d0
	xor d1,d2
	or d0,d2
	and 0xff0000,d2
	bne 6f
7:	mov d3,d0		/* bytewise (a+b+1)>>1 of both chroma fields */
	or d1,d0
	mov d3,d2
	xor d1,d2
	and 0xfe00fe00,d2
	lsr 1,d2
	sub d2,d0
	and 0xff00ff00,d0
	extbu d3
	or d3,d0
	extbu d1
	asl 16,d1
	or d1,d0
	.subsection 1
4:	mov d0,d2
	and 0xe000e000,d2
	lsr 13,d2
	mov d2,d1
	asl 19,d1
	or d1,d2
	xor d3,d2
	and 0xff0000,d2
	bne 8f
	mov d3,d1
	jmp 7b
8:	mov d3,d1
	calls _kfill
	jmp 7b
6:	mov (S_W,sp),d0
	calls _kfill_saved
	jmp 7b
	.subsection 0
	.endm

	.macro STORE k		/* d0 color, d1 biased grain n0 | n1<<16 */
	add -0x00100010,d1
	add d0,d1
	mov d0,d2
	xor d1,d2
	and 0xff00ff00,d2
	bne 8f
9:	mov d1,(4*\k,a2)
	.subsection 1
8:	calls _kclamp
	jmp 9b
	.subsection 0
	.endm

	.macro GRAIN42 k
	LOOKUP42 (2*\k)
	mov (4*\k,a3),a0
	mov a0,d1
	and 0x00ff00ff,d1
	STORE (2*\k)
	LOOKUP42 (2*\k+1)
	mov a0,d1
	lsr 8,d1
	and 0x00ff00ff,d1
	STORE (2*\k+1)
	.endm

	.macro SAT r		/* clamp a signed value to 0..255 */
	cmp 255,\r
	bls 9f
	cmp 0,\r
	blt 8f
	mov 255,\r
	bra 9f
8:	clr \r
9:
	.endm

	.macro ENTER
	movm [d2,d3,a2,a3],(sp)
	add -FRAME,sp
	mov d0,a2
	mov d1,a0
	mov d1,(F_HEAD,sp)
	.irp f,CURVE,EDGE,MISS,MEMO,SEGS,COUNT,STEP
	mov (K_\f,a0),d0
	mov d0,(F_\f,sp)
	.endr
	mov (F_MEMO,sp),a1
	.endm

	.macro NEXT		/* open a segment */
	mov (F_SEGS,sp),a0
	mov (a0),a3
	mov (4,a0),d0
	mov d0,(F_GROUP,sp)
	add 8,a0
	mov a0,(F_SEGS,sp)
	.endm

	.macro AGAIN group, segment
	mov (F_GROUP,sp),d0
	add -1,d0
	mov d0,(F_GROUP,sp)
	beq 1f
	jmp \group
1:	mov (F_STEP,sp),d0
	add d0,a2
	mov (F_COUNT,sp),d0
	add -1,d0
	mov d0,(F_COUNT,sp)
	beq 1f
	jmp \segment
1:	jmp .Ldone
	.endm

	.global _kplain_matrix
_kplain_matrix:
	ENTER
.Lplain:
	NEXT
.Lpgroup:
	.irp k,0,1,2,3
	LOOKUP40 \k
	mov d0,(4*\k,a2)
	.endr
	add 16,a2
	AGAIN .Lpgroup,.Lplain

	.global _ksegs_matrix
_ksegs_matrix:
	ENTER
.Lseg42:
	NEXT
.Lgroup42:
	GRAIN42 0
	GRAIN42 1
	add 16,a2
	add 8,a3
	AGAIN .Lgroup42,.Lseg42

.Ldone:
	mov (F_HEAD,sp),a0
	mov (F_MISS,sp),d0
	mov d0,(K_MISS,a0)
	ret [d2,d3,a2,a3],FRAME+16

/* Grain pushed a luma byte out of range. d0 color, d1 color + grain.
   Returns the saturated word in d1. Keeps a0..a3. */
_kclamp:
	mov d1,d2
	sub d0,d2		/* grain word n0 + 65536*n1 */
	mov d2,d1
	exth d1			/* n0 */
	sub d1,d2
	asr 16,d2		/* n1 */
	mov d0,d3
	extbu d3
	add d3,d1		/* Y0+n0 */
	SAT d1
	mov d0,d3
	lsr 16,d3
	extbu d3
	add d3,d2		/* Y1+n1 */
	SAT d2
	asl 16,d2
	or d2,d1
	and 0xff00ff00,d0
	or d0,d1
	rets

/* Memo miss. d0 source pair, d3 entry of Y0, d1 entry of Y1.
   Converts what does not carry the expected tag; returns the entries in d3 and d1.
   Keeps a0, a1, a2, a3. */
_kfill:
	mov d0,(S_W,sp)
_kfill_saved:
	mov (0,sp),d2
	mov d2,(S_RA,sp)
	mov a2,(S_A2,sp)
	mov a3,(S_A3,sp)
	mov a0,(S_A0,sp)

	mov d3,(S_A,sp)
	mov d1,(S_B,sp)
	mov d0,d1
	asl2 d1
	and 0x7c00,d1
	mov d0,d2
	lsr 9,d2
	and 0xf8000,d2
	or d2,d1
	mov a1,d2
	add d2,d1
	mov d1,(S_BASE,sp)
	mov d0,d1
	and 0xe000e000,d1
	lsr 13,d1
	mov d1,d2
	asl 19,d2
	or d2,d1
	and 0x3f0000,d1
	mov d1,(S_TAG,sp)
	/* chroma terms, shared by both pixels */
	mov d0,d1
	lsr 24,d1		/* Cr */
	mov d1,(C_CR,sp)
	add -128,d1		/* v */
	lsr 8,d0
	extbu d0		/* Cb */
	mov d0,(C_CB,sp)
	add -128,d0		/* u */
	mov d1,d2		/* (359v+128)>>8, 359 = 8*45-1 */
	asl2 d2
	add d1,d2
	mov d2,d3
	asl 3,d3
	add d3,d2
	asl 3,d2
	sub d1,d2
	add 128,d2
	asr 8,d2
	mov d2,(C_AR,sp)
	mov d0,d2		/* (454u+128)>>8, 454 = 2*(224+3) */
	asl 3,d2
	sub d0,d2
	asl 5,d2
	add d0,d2
	add d0,d2
	add d0,d2
	add d2,d2
	add 128,d2
	asr 8,d2
	mov d2,(C_AB,sp)
	mov d1,d2		/* 183v = 8*23v - v, 23v = 8*3v - v */
	add d1,d2
	add d1,d2
	asl 3,d2
	sub d1,d2
	asl 3,d2
	sub d1,d2
	mov d0,d3		/* 88u = 8*(8u+3u) */
	add d0,d3
	add d0,d3
	asl 3,d0
	add d0,d3
	asl 3,d3
	add d3,d2
	add 128,d2
	asr 8,d2
	clr d1
	sub d2,d1		/* G = Y - ((88u+183v+128)>>8) */
	mov d1,(C_AG,sp)

	mov (S_A,sp),d3
	mov (S_TAG,sp),d2
	mov d2,d0
	xor d3,d0
	and 0xff0000,d0
	beq 1f
	mov (S_W,sp),d0
	extbu d0
	calls _kcol
	mov d0,(S_A,sp)
1:	mov (S_W,sp),d0
	mov d0,d1
	extbu d1
	lsr 16,d0
	extbu d0
	cmp d0,d1
	beq .Lsame
	mov (S_B,sp),d1
	mov (S_TAG,sp),d2
	xor d1,d2
	and 0xff0000,d2
	beq .Lfilled
	calls _kcol
	mov d0,d1
	bra .Lfilled
.Lsame:
	mov (S_A,sp),d1
.Lfilled:
	mov (S_RA,sp),d0
	mov d0,(0,sp)
	mov (S_A,sp),d3
	mov (S_A2,sp),a2
	mov (S_A3,sp),a3
	mov (S_A0,sp),a0
	mov (F_MEMO,sp),a1
	rets

	/* The fast multiply of the CPU, absent from stock code but measured on the body with
	   DV2D42MQ-D: the same low 32 bits in 0.10-0.13 us instead of 0.33-0.86. It also writes
	   MDRQ, which nothing here reads. Spelled in bytes, the base ISA has no name for it. */
	.macro TIMES dm, dn	/* d\dn *= d\dm */
	.byte 0xf6,4*\dm+\dn
	.endm

	.macro CUBE k, ck	/* c_k + cube channel k; a0 corner, d2 fy, d3 fb */
	mov (4*\k,a0),d0
	mov d0,d1
	asr 16,d1
	exth d0
	sub d0,d1
	TIMES 3,1
	asl 8,d0
	add d1,d0		/* lo */
	mov d0,a1
	mov (4*\k+32768,a0),d0
	mov d0,d1
	asr 16,d1
	exth d0
	sub d0,d1
	TIMES 3,1
	asl 8,d0
	add d1,d0		/* hi */
	mov a1,d1
	sub d1,d0
	TIMES 2,0		/* (hi-lo)*fy */
	asl 8,d1
	add d1,d0
	add 0x800000,d0
	asr 24,d0
	mov (\ck,sp),d1
	add d1,d0
	SAT d0
	.endm

/* Convert one color: d0 = Y, chroma terms in the frame. Same arithmetic as DV2D35
   rgb_delta() then grade_fast(). Stores and returns (d0) the memo entry. */
_kcol:
	mov d0,(C_Y,sp)
	mov (F_MISS,sp),d1
	inc d1
	mov d1,(F_MISS,sp)
	mov (F_CURVE,sp),a0
	mov (C_AR,sp),d1
	add d0,d1
	SAT d1
	mov d1,(C_R,sp)
	movbu (d1,a0),d2
	add 256,a0
	mov (C_AG,sp),d1
	add d0,d1
	SAT d1
	mov d1,(C_G,sp)
	movbu (d1,a0),d3
	add 256,a0
	mov (C_AB,sp),d1
	add d0,d1
	SAT d1
	mov d1,(C_B,sp)
	movbu (d1,a0),d1
	mov d2,a0
	mov d3,a1
	mov d1,a2
	mov (F_CURVE,sp),a3
	mov 128,d0
	mov (768,a3),d2
	mov a0,d1
	TIMES 1,2
	add d2,d0
	mov (772,a3),d2
	mov a1,d1
	TIMES 1,2
	add d2,d0
	mov (776,a3),d2
	mov a2,d1
	TIMES 1,2
	add d2,d0
	asr 8,d0
	SAT d0
	mov (C_R,sp),d1
	sub d1,d0
	mov d0,(C_C0,sp)
	mov 128,d0
	mov (780,a3),d2
	mov a0,d1
	TIMES 1,2
	add d2,d0
	mov (784,a3),d2
	mov a1,d1
	TIMES 1,2
	add d2,d0
	mov (788,a3),d2
	mov a2,d1
	TIMES 1,2
	add d2,d0
	asr 8,d0
	SAT d0
	mov (C_G,sp),d1
	sub d1,d0
	mov d0,(C_C1,sp)
	mov 128,d0
	mov (792,a3),d2
	mov a0,d1
	TIMES 1,2
	add d2,d0
	mov (796,a3),d2
	mov a1,d1
	TIMES 1,2
	add d2,d0
	mov (800,a3),d2
	mov a2,d1
	TIMES 1,2
	add d2,d0
	asr 8,d0
	SAT d0
	mov (C_B,sp),d1
	sub d1,d0
	mov d0,d2
	mov (C_C0,sp),d0
	mov (C_C1,sp),d1
	sub d1,d0		/* f0 = d0-d1 */
	sub d1,d2		/* f2 = d2-d1 */
	mov d0,a0
	mov d2,a1
	/* c0 = Y + d1 + ((77f0+29f2+128)>>8); d1 carries weight 256 */
	mov (C_Y,sp),d3
	add d3,d1
	mov d1,a2
	mov d0,d3
	asl2 d3
	add d0,d3		/* 5f0 */
	mov d0,d1
	add d0,d1
	add d0,d1		/* 3f0 */
	mov d3,d0
	asl 4,d0
	sub d1,d0		/* 77f0 */
	asl 3,d3
	add d1,d3		/* 43f0 */
	mov d2,d1
	add d2,d1
	add d2,d1		/* 3f2 */
	mov d1,a3
	asl 5,d2
	sub d1,d2		/* 29f2 */
	add d2,d0
	add 128,d0
	asr 8,d0
	mov a2,d1
	add d1,d0
	SAT d0
	mov d0,(C_C0,sp)
	/* c1 = Cb + ((128f2-43f0+128)>>8) */
	mov a1,d0
	asl 7,d0
	sub d3,d0
	add 128,d0
	asr 8,d0
	mov (C_CB,sp),d1
	add d1,d0
	SAT d0
	mov d0,(C_C1,sp)
	/* c2 = Cr + ((128f0-21f2+128)>>8) */
	mov a0,d0
	asl 7,d0
	mov a3,d1
	add d1,d0
	asl 3,d1
	sub d1,d0
	add 128,d0
	asr 8,d0
	mov (C_CR,sp),d1
	add d1,d0
	SAT d0
	mov d0,(C_C2,sp)
	/* corner: 16*((((c0>>5)*8+(c1>>5))*256)+c2) bytes */
	mov (C_C0,sp),d2
	mov (C_C1,sp),d3
	mov d2,d1
	lsr 5,d1
	asl 3,d1
	mov d3,d0
	lsr 5,d0
	or d0,d1
	asl 8,d1
	mov (C_C2,sp),d0
	or d0,d1
	asl 4,d1
	mov (F_EDGE,sp),a0
	add d1,a0
	/* fy = 8*(c0&31)+((c0+16)>>5), fb the same from c1 */
	mov d2,d0
	and 31,d2
	asl 3,d2
	add 16,d0
	lsr 5,d0
	add d0,d2
	mov d3,d0
	and 31,d3
	asl 3,d3
	add 16,d0
	lsr 5,d0
	add d0,d3
	CUBE 0, C_C0
	mov d0,(C_C0,sp)
	/* pad[0] of KHead. Decide only on memo misses. The tag and Y survive. */
	mov (F_HEAD,sp),a1
	mov (64,a1),d1
	cmp 0,d1
	beq .Lmono_color
	or 0x80008000,d0
	jmp .Lmono_store
.Lmono_color:
	CUBE 1, C_C1
	asl 8,d0
	mov d0,(C_C1,sp)
	CUBE 2, C_C2
	asl 24,d0
	mov (C_C1,sp),d1
	or d1,d0
	mov (C_C0,sp),d1
	or d1,d0
.Lmono_store:
	mov (S_TAG,sp),d1
	or d1,d0
	mov (S_BASE,sp),a0
	mov (C_Y,sp),d1
	asl2 d1
	mov d0,(d1,a0)
	rets
