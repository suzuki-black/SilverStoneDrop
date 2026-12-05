; modhead.s — ページ2 のモジュール（ゲーム／タイトル）の先頭（0x8000）
;
;   0x8000  JP 主の入口（MOD_MAIN）
;   0x8003  JP 副の入口（MOD_SUB）
; 入るたびに変数（DATA/BSS）を 0 にし、初期値のある変数を写してから C の関数へ飛ぶ。
; 呼ぶ関数は各モジュールの C で mod_main() / mod_sub() として書く。

	.module	modhead
	.globl	l__INITIALIZER, s__INITIALIZER, s__INITIALIZED
	.globl	l__DATA, s__DATA, l__BSS, s__BSS
	.globl	_mod_main, _mod_sub

	.area	_HEADER (ABS)
	.org	0x8000
	jp	ent_main
	jp	ent_sub

	.area	_HOME
	.area	_CODE
	.area	_INITIALIZER
	.area	_GSINIT
	.area	_GSFINAL
	.area	_DATA
	.area	_INITIALIZED
	.area	_BSEG
	.area	_BSS
	.area	_HEAP

	.area	_CODE
ent_main:
	call	clear_vars
	jp	_mod_main
ent_sub:
	call	clear_vars
	jp	_mod_sub

clear_vars:
	ld	hl, #s__DATA
	ld	bc, #l__DATA
	call	zf
	ld	hl, #s__BSS
	ld	bc, #l__BSS
	call	zf
	ld	bc, #l__INITIALIZER
	ld	a, b
	or	a, c
	ret	z
	ld	de, #s__INITIALIZED
	ld	hl, #s__INITIALIZER
	ldir
	ret

zf:
	ld	a, b
	or	a, c
	ret	z
	ld	(hl), #0
	dec	bc
	ld	a, b
	or	a, c
	ret	z
	ld	e, l
	ld	d, h
	inc	de
	ldir
	ret
