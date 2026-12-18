; fast.s — ゲームの描画・物理のうち、毎フレーム何度も通る所（ページ2、SEG_GAME）
;
; 裏画面の並び（src/res/sys.s）: ブロック (x, y) = 0xC100 + (y >> 3) * 256 + (x >> 1) * 8 + (y & 7)

	.module	fast
	.r800

	.area	_CODE

; ---------------------------------------------------------------------------
; void field_clear(void) — 箱の内側（ブロックの列 2〜41 = 文字の列 1〜20、全部の行）を背景の格子にし、
;   デッドライン（行 9、偶数の列に色 15）と床（行 47、色 1）を描き直す。壁（文字の列 0・21）とパネルには触れない。
;   格子は 8 行で繰り返すので、帯ごとに同じ型（game.c の bg_tmpl、文字の列 1〜20 × 8 行 = 160 バイト）を写す
;   （docs/決定記録.md 2026-12-17）。デッドラインの行は、奇数の列のブロックだけ型の格子を残す。
;   game.c の BOX_L / BOX_R / DEAD_Y / FLOOR_Y と合わせる。
; ---------------------------------------------------------------------------
_field_clear::
	ld	de, #0xC100 + 8
	ld	b, #6
1$:
	push	bc
	push	de
	ld	hl, #_bg_tmpl
	ld	bc, #20 * 8
	ldir
	pop	de
	inc	d
	pop	bc
	djnz	1$
	ld	hl, #0xC200 + 8 + 1	; 行 9 = 帯 1 の 1 行目
	ld	de, #_bg_tmpl + 1
	ld	b, #20
2$:
	ld	a, (de)
	and	a, #0x0F
	or	a, #0xF0
	ld	(hl), a
	ld	a, l
	add	a, #8
	ld	l, a
	ld	a, e
	add	a, #8
	ld	e, a
	jr	nc, 4$
	inc	d
4$:
	djnz	2$
	ld	hl, #0xC600 + 8 + 7	; 行 47 = 帯 5 の 7 行目
	ld	de, #8
	ld	b, #20
3$:
	ld	(hl), #0x11
	add	hl, de
	djnz	3$
	ret

; ---------------------------------------------------------------------------
; void draw_stones(void) — 石を全部、裏画面に描く（game.c の draw_stone() と同じ置き方を asm で）
;   左上 bx = (x − r + 128) >> 8（揺れ shk の向きを足す）、by = (y − r + 128) >> 8。箱の内側に収める。
;   絵は stone_gfx[(段階 − 1) * 8 + いぶしの段階 * 2 + (bx & 1)]（tools/gen_gfx.py の形）。
;   1 列ずつ、8 行の区切り（裏画面の 1 バイトの列）までをまとめて書く。
; ---------------------------------------------------------------------------
DS_ST	= 0xD200
DS_SHK	= 0xD300
DS_TARN	= 0xD2C0
DS_R88	= 0xD410
DS_BBHI	= 0xC1		; 裏画面の上位バイト（src/res/vdp.inc の BB_HI）
DS_BOXL	= 2		; game.c の BOX_L
DS_BOXR	= 42		; game.c の BOX_R
DS_FLOOR = 47		; game.c の FLOOR_Y

	.area	_DATA
ds_i:	.ds	1
ds_s:	.ds	1
ds_d:	.ds	1
ds_bx:	.ds	1
ds_y0:	.ds	1
ds_cb8:	.ds	1
	.area	_CODE

_draw_stones::
	xor	a, a
	ld	(ds_i), a
ds_loop:
	ld	a, (ds_i)
	ld	c, a
	ld	l, a
	ld	h, #DS_ST >> 8
	ld	a, (hl)
	or	a, a
	jp	z, ds_next
	ld	(ds_s), a
	add	a, a
	add	a, #DS_R88 & 0xFF
	ld	l, a
	ld	h, #DS_R88 >> 8
	ld	e, (hl)
	inc	l
	ld	d, (hl)			; DE = r（8.8）
	ld	a, e
	add	a, a
	ld	a, d
	adc	a, a
	ld	(ds_d), a		; 直径 = r >> 7
	; --- bx
	ld	a, c
	add	a, a
	ld	l, a
	ld	h, #0xD0		; sx
	ld	a, (hl)
	inc	l
	ld	h, (hl)
	ld	l, a
	or	a, a
	sbc	hl, de
	ld	a, l
	add	a, #0x80
	ld	a, h
	adc	a, #0
	ld	b, a			; B = bx
	ld	l, c
	ld	h, #DS_SHK >> 8
	ld	a, (hl)
	or	a, a
	jr	z, 2$
	rrca
	jr	c, 1$
	dec	b
	dec	b
1$:
	inc	b			; 奇数 +1、偶数 −1
2$:
	ld	a, b
	bit	7, a
	jr	nz, 3$
	cp	a, #DS_BOXL
	jr	nc, 4$
3$:
	ld	a, #DS_BOXL
4$:
	ld	b, a
	ld	a, (ds_d)
	neg
	add	a, #DS_BOXR		; A = BOX_R − d
	cp	a, b
	jr	nc, 5$
	ld	b, a
5$:
	ld	a, b
	ld	(ds_bx), a
	and	a, #0xFE
	add	a, a
	add	a, a
	ld	(ds_cb8), a
	; --- by
	ld	a, c
	add	a, a
	add	a, #0x80
	ld	l, a
	ld	h, #0xD0		; sy
	ld	a, (hl)
	inc	l
	ld	h, (hl)
	ld	l, a
	or	a, a
	sbc	hl, de
	ld	a, l
	add	a, #0x80
	ld	a, h
	adc	a, #0
	bit	7, a
	jr	z, 6$
	xor	a, a
6$:
	ld	b, a
	ld	a, (ds_d)
	neg
	add	a, #DS_FLOOR		; A = FLOOR_Y − d
	cp	a, b
	jr	nc, 7$
	ld	b, a
7$:
	ld	a, b
	ld	(ds_y0), a
	; --- 絵: いぶしの段階（<30 / <60 / <90 / それ以上）
	ld	l, c
	ld	h, #DS_TARN >> 8
	ld	a, (hl)
	ld	b, #0
	cp	a, #30
	jr	c, 8$
	inc	b
	cp	a, #60
	jr	c, 8$
	inc	b
	cp	a, #90
	jr	c, 8$
	inc	b
8$:
	ld	a, (ds_s)
	dec	a
	add	a, a
	add	a, a
	add	a, b
	add	a, a			; (s − 1) * 8 + v * 2
	ld	b, a
	ld	a, (ds_bx)
	and	a, #1
	or	a, b
	ld	l, a
	ld	h, #0
	add	hl, hl
	ld	de, #_stone_gfx
	add	hl, de
	ld	a, (hl)
	inc	hl
	ld	h, (hl)
	ld	l, a			; HL = 絵
	; --- 描く。直径 10 以上の絵は詰めた形（列の数の最上位ビットが 1）で、常駐部の _stone_col で描く
	ld	b, (hl)			; 列の数
	inc	hl
	bit	7, b
	jr	nz, ds_big
ds_col:
	push	bc
	ld	a, (ds_y0)
	add	a, (hl)
	inc	hl
	ld	b, a			; B = y
	ld	c, (hl)			; C = 行の数
	inc	hl
	inc	c
	dec	c
	jr	z, ds_cend
	rrca
	rrca
	rrca
	and	a, #0x1F
	add	a, #DS_BBHI
	ld	d, a
	ld	a, b
	and	a, #7
	ld	b, a
	ld	a, (ds_cb8)
	add	a, b
	ld	e, a
	ld	a, #8
	sub	a, b			; A = この区切りに残る行の数
ds_cell:
	cp	a, c
	jr	c, 1$
	ld	a, c
1$:
	ld	b, a
	neg
	add	a, c
	ld	c, a			; 残り −= この区切りで書く数
2$:
	ld	a, (de)
	and	a, (hl)
	inc	hl
	or	a, (hl)
	inc	hl
	ld	(de), a
	inc	e
	djnz	2$
	inc	c
	dec	c
	jr	z, ds_cend
	ld	a, e
	sub	a, #8
	ld	e, a
	inc	d
	ld	a, #8
	jr	ds_cell
ds_cend:
	ld	a, (ds_cb8)
	add	a, #8
	ld	(ds_cb8), a
	pop	bc
	djnz	ds_col
	jr	ds_next
ds_big:
	res	7, b
1$:
	push	bc
	ld	a, (ds_cb8)
	ld	c, a
	ld	a, (ds_y0)
	call	_stone_col
	ld	a, (ds_cb8)
	add	a, #8
	ld	(ds_cb8), a
	pop	bc
	djnz	1$
ds_next:
	ld	a, (ds_i)
	inc	a
	ld	(ds_i), a
	cp	a, #64
	jp	c, ds_loop
	ret

