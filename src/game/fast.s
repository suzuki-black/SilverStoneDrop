; fast.s — ゲームの描画・物理のうち、毎フレーム何度も通る所（ページ2、SEG_GAME）
;
; 裏画面の並び（src/res/sys.s）: ブロック (x, y) = 0xC100 + (y >> 3) * 256 + (x >> 1) * 8 + (y & 7)

	.module	fast
	.r800

	.area	_CODE

; ---------------------------------------------------------------------------
; void field_clear(void) — 箱の内側（ブロックの列 2〜41 = 文字の列 1〜20、全部の行）を背景色にし、
;   デッドライン（行 9、偶数の列に色 15）と床（行 47、色 1）を描き直す。壁（文字の列 0・21）とパネルには触れない。
;   game.c の BOX_L / BOX_R / DEAD_Y / FLOOR_Y と合わせる。
; ---------------------------------------------------------------------------
_field_clear::
	ld	hl, #0xC100 + 8
	ld	b, #6
1$:
	push	bc
	push	hl
	ld	d, h
	ld	e, l
	inc	de
	ld	(hl), #0
	ld	bc, #20 * 8 - 1
	ldir
	pop	hl
	inc	h
	pop	bc
	djnz	1$
	ld	de, #8
	ld	hl, #0xC200 + 8 + 1	; 行 9 = 帯 1 の 1 行目
	ld	b, #20
2$:
	ld	(hl), #0xF0
	add	hl, de
	djnz	2$
	ld	hl, #0xC600 + 8 + 7	; 行 47 = 帯 5 の 7 行目
	ld	b, #20
3$:
	ld	(hl), #0x11
	add	hl, de
	djnz	3$
	ret
