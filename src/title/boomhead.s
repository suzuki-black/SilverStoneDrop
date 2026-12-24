; boomhead.s — タイトルの区画の 3 つ目の入口（0x8006、MOD_BOOM）: 対消滅の見せ場（src/title/boom.c）
;   modhead.s の 2 つの入口と違い、変数を 0 にしない。ゲームの途中で呼ぶので、ページ3 のゲームの変数を壊してはいけない。

	.module	boomhead
	.globl	_boom_scene

	.area	_BOOMHD (ABS)
	.org	0x8006
	jp	_boom_scene
