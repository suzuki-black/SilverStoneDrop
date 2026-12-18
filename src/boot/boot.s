; boot.s — ROM ヘッダ・起動・ローダー（ASCII8 メガロムの bank0、0x4000-0x5FFF）
;
; 指示書 4.2「起動の流れ」:
;   1. INIT ではフック H.STKE を設定してすぐ戻る（ディスク ROM などの初期化が全部済んでから始めるため）。
;   2. H.STKE から入ったら CHGCPU で R800 DRAM モードへ。
;   3. マッパー RAM のスロットとセグメント数を調べる（足りなければメッセージを出して止まる）。
;   4. ローダーをページ3へ写す。
;   5. ローダーで ROM のバンクをマッパーのセグメントへ 16KB ずつ写す（指示書 4.3）。
;   6. ページ1・2 をマッパー RAM にして常駐部（0x4000）へ飛ぶ。
;
; ROM の中身（tools/mkrom.py が組み立てる）と、写し先のセグメントは src/res/mem.inc の表のとおり。

	.module	boot
	.include "../res/mem.inc"

RSLREG	= 0x0138
ENASLT	= 0x0024
CHPUT	= 0x00A2
INITXT	= 0x006C
EXPTBL	= 0xFCC1
MSXVER	= 0x002D
CHGCPU	= 0x0180
H_STKE	= 0xFEDA

BLOB	= 0xE000		; ローダーの実行場所（ページ3。起動の間だけ使う）
MARK	= 0xBFF0		; セグメント数を調べるときに書く番地（ページ2）

	.area	_CODE
	.area	_DATA

	.area	_HEADER (ABS)
	.org	0x4000
	.db	0x41, 0x42		; "AB"
	.dw	init
	.dw	0, 0, 0
	.db	0, 0, 0, 0, 0, 0

; ---------------------------------------------------------------------------
; INIT: H.STKE に「このスロットの start を呼ぶ」を書いて戻る
;   フックは 5 バイト: RST 30h, スロット, 番地(2), RET
; ---------------------------------------------------------------------------
init:
	call	slotid_page1
	ld	(H_STKE + 1), a
	ld	hl, #start
	ld	(H_STKE + 2), hl
	ld	a, #0xC9
	ld	(H_STKE + 4), a
	ld	a, #0xF7		; RST 30h（スロット間呼び出し）
	ld	(H_STKE), a
	ret

; ---------------------------------------------------------------------------
; H.STKE から来る（ページ1 = このカートリッジ）。もう戻らない
; ---------------------------------------------------------------------------
start:
	di
	ld	a, #0xC9		; フックを消す
	ld	(H_STKE), a
	; スタックはまだ BASIC のものを使う。0xF380 の下（F1C9〜F37F）はディスク ROM の作業領域で、
	; CHGCPU の中の割り込みでディスク ROM の H.TIMI が動くため、ここで壊すと止まる（openMSX で確認）
	call	slotid_page1
	ld	(V_CART), a
	call	slotid_page3
	ld	(V_RAM), a

	; --- turbo R か（MSXVER >= 3）。R800 DRAM モード＋ターボ LED
	ld	a, (MSXVER)
	cp	a, #3
	jr	c, not_turbo_r
	ld	a, #0x82
	call	CHGCPU
	di

	; --- ページ2 = マッパー RAM。セグメント数を調べる
	ld	a, (V_RAM)
	ld	h, #0x80
	call	ENASLT
	di
	call	count_segs
	ld	(V_SEGS), a
	; DRAM モードでは上の 4 セグメント（64KB）を BIOS が使う。残りが SEG_NEED 以上あるか
	sub	a, #4
	jr	c, no_mem
	cp	a, #SEG_NEED
	jr	c, no_mem

	; --- ローダーをページ3へ写して実行
	ld	hl, #blob
	ld	de, #BLOB
	ld	bc, #blob_end - blob
	ldir
	jp	BLOB

not_turbo_r:
	ld	hl, #msg_tr
	jr	stop
no_mem:
	ld	hl, #msg_mem
stop:
	push	hl
	call	INITXT
	pop	hl
1$:
	ld	a, (hl)
	or	a, a
	jr	z, 2$
	push	hl
	call	CHPUT
	pop	hl
	inc	hl
	jr	1$
2$:
	di
	halt

msg_tr:
	.ascii	"SILVER STONE DROP"
	.db	13, 10, 13, 10
	.ascii	"MSX turbo R required."
	.db	0
msg_mem:
	.ascii	"SILVER STONE DROP"
	.db	13, 10, 13, 10
	.ascii	"Not enough mapper RAM."
	.db	0

; ---------------------------------------------------------------------------
; マッパーのセグメント数（2 の累乗）を A へ。
;   セグメント 1 と 1 + 2^k に別の印を書き、1 の側が書き換わったら（鏡像）全体は 2^k。
;   書いた所はすぐ元に戻す。上のセグメント（DRAM モードの BIOS）には、鏡像として以外は触れない。
;   ※マッパーのポートは読み戻しが当てにならないので（指示書 4.3）、読まずに書くだけにする。
; ---------------------------------------------------------------------------
count_segs:
	ld	a, #1
	out	(0xFE), a
	ld	a, (MARK)
	ld	e, a			; E = セグメント 1 の元の値
	ld	a, #0xA5
	ld	(MARK), a
	ld	b, #2			; B = 2^k
1$:
	ld	a, b
	inc	a			; s = 1 + 2^k
	out	(0xFE), a
	ld	a, (MARK)
	ld	d, a			; D = s の元の値
	ld	a, #0x5A
	ld	(MARK), a
	ld	a, #1
	out	(0xFE), a
	ld	a, (MARK)
	ld	c, a			; C = セグメント 1 から読んだ値
	ld	a, b
	inc	a
	out	(0xFE), a
	ld	a, d
	ld	(MARK), a		; s を元に戻す
	ld	a, c
	cp	a, #0x5A
	jr	z, 2$			; 鏡像 → 全体は B
	sla	b
	jr	nz, 1$
	ld	b, #0			; 256 セグメント以上（0 = 256 として扱う）
2$:
	ld	a, #1
	out	(0xFE), a
	ld	a, e
	ld	(MARK), a
	ld	a, b
	or	a, a
	ret	nz
	dec	a			; 0xFF
	ret

; ページ1/ページ3 のスロット ID（F000SSPP）。RSLREG と EXPTBL/SLTTBL から求める
slotid_page1:
	call	RSLREG
	rrca
	rrca
	and	a, #0x03
	ld	c, a
	ld	b, #0
	ld	hl, #EXPTBL
	add	hl, bc
	ld	c, a
	ld	a, (hl)
	and	a, #0x80
	or	a, c
	ld	c, a
	ld	de, #4
	add	hl, de			; SLTTBL
	ld	a, (hl)
	and	a, #0x0C
	or	a, c
	ret

slotid_page3:
	call	RSLREG
	rlca
	rlca
	and	a, #0x03
	ld	c, a
	ld	b, #0
	ld	hl, #EXPTBL
	add	hl, bc
	ld	c, a
	ld	a, (hl)
	and	a, #0x80
	or	a, c
	ld	c, a
	ld	de, #4
	add	hl, de
	ld	a, (hl)
	and	a, #0xC0
	rrca
	rrca
	rrca
	rrca				; bit6-7 → bit2-3
	or	a, c
	ret

; ===========================================================================
; ローダー（BLOB で実行。相対ジャンプと固定番地だけ使う）
;   ページ1 = カートリッジ（バンクレジスタはここにある）、ページ2 = マッパー RAM。
;   表の (バンク, セグメント) ごとに: 6000h/6800h でバンクを 4000h〜7FFFh に出し、
;   ポート FEh でセグメントをページ2 に割り当て、16KB を写す。
; ===========================================================================
blob:
	ld	hl, #BLOB + (copy_tbl - blob)
1$:
	ld	a, (hl)
	cp	a, #0xFF
	jr	z, 2$
	ld	(0x6000), a		; 4000h-5FFFh = バンク n
	inc	a
	ld	(0x6800), a		; 6000h-7FFFh = バンク n+1
	inc	hl
	ld	a, (hl)
	inc	hl
	out	(0xFE), a
	push	hl
	ld	hl, #0x4000
	ld	de, #0x8000
	ld	bc, #0x4000
	ldir
	pop	hl
	jr	1$
2$:
	; タイトルの絵（SCREEN 12）を VRAM のページ1 へ写す（docs/決定記録.md 2026-12-18）。
	; SCREEN 7・8・10〜12 では VRAM の並びが 2 つのバンクに振り分けられ、CPU の番地もそのモードのときだけ
	; その並びに変換される。だから写す間は VDP を SCREEN 8 のモード（G7）にしておく（表示は止める）
	ld	a, #0x00
	out	(0x99), a
	ld	a, #0x81		; R#1 = 0（表示を止める）
	out	(0x99), a
	ld	a, #0x0E
	out	(0x99), a
	ld	a, #0x80		; R#0 = G7
	out	(0x99), a
	ld	a, #PIC_VADDR >> 14
	out	(0x99), a
	ld	a, #0x8E		; R#14
	out	(0x99), a
	ld	a, #PIC_VADDR & 0xFF
	out	(0x99), a
	ld	a, #((PIC_VADDR >> 8) & 0x3F) | 0x40
	out	(0x99), a
	ld	e, #BANK_PIC
	ld	d, #PIC_PAGES
4$:
	ld	a, e
	ld	(0x6000), a
	inc	a
	ld	(0x6800), a
	inc	a
	ld	e, a
	ld	hl, #0x4000
5$:
	ld	bc, #0x0098		; B = 0 → 256 バイト
	otir
	dec	d
	jr	z, 6$
	bit	7, h			; 0x8000 まで読んだら次のバンク
	jr	z, 5$
	jr	4$
6$:
	xor	a, a
	out	(0x99), a
	ld	a, #0x80		; R#0 = 0
	out	(0x99), a
	xor	a, a
	out	(0x99), a
	ld	a, #0x8E		; R#14 = 0
	out	(0x99), a
	ld	a, #0
	ld	(0x6000), a		; カートリッジを電源投入時の並びに戻しておく
	ld	a, #SEG_GAME
	out	(0xFE), a
	ld	(V_SEG2), a
	ld	a, #SEG_RES		; ページ1 にもマッパーのセグメントを割り当てる
	out	(0xFD), a
	ld	a, (V_RAM)
	ld	h, #0x40
	call	ENASLT
	di
	ld	a, (0x4003)		; 常駐部の印 "SS"
	cp	a, #0x53
	jr	nz, 3$
	ld	a, (0x4004)
	cp	a, #0x53
	jr	nz, 3$
	ld	sp, #0xF380
	jp	0x4000
3$:
	ld	a, #0x0F		; 周辺色 = 15 で停止（写し損ね）
	out	(0x99), a
	ld	a, #0x87
	out	(0x99), a
	halt
copy_tbl:
	.db	BANK_RES, SEG_RES
	.db	BANK_GAME, SEG_GAME
	.db	BANK_TITLE, SEG_TITLE
	.db	BANK_PCM, SEG_PCM
	.db	BANK_PCM2, SEG_PCM2
	.db	BANK_THEME0, SEG_THEME0
	.db	BANK_THEME1, SEG_THEME1
	.db	BANK_MUSIC, SEG_MUSIC
	.db	BANK_MUSIC + 2, SEG_MUSIC2
	.db	0xFF
blob_end:
