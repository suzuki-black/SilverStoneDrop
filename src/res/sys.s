; sys.s — 常駐部のアセンブラ（割り込み・VDP・裏画面・入力・FM 音源・PCM・乗算）
;
; 割り込みは BIOS の 0038h を通り、フック H.KEYI（走査線割込み）と H.TIMI（垂直帰線）で受ける（指示書 5.4・10章）。
;   H.TIMI（垂直帰線）: 上の帯を SCREEN 1 にする。時計を進め、音のドライバを動かす。
;   H.KEYI（走査線 SPLIT_LINE）: 下の帯を SCREEN 3 にする。表示するパターンジェネレータ（R#4）もここで決める。
;   タイトルでは g_split_sel = 1 にして、さらに途中の帯を SCREEN 1 へ戻す（分割の表 sp_title。split_fh が
;   1 つ分けるごとに、次に分ける行を R#19 に書く）。
; BIOS は H.KEYI を呼ぶ前にレジスタを全部積むので、フックの中ではどのレジスタを使ってもよい。
;
; VRAM への転送は 16 バイトごとに「DI → 番地を書く → 16 バイト → EI」とする。割り込みの中で VDP のレジスタを
; 書くと、ポート 99h の 1 バイト目が書き込み先の番地の下位にも入る（TMS9918 系の性質）。転送の途中で割り込みが
; 入っても、次の 16 バイトでは番地を書き直すので、ずれは残らない。割り込みを待たせるのは 16 バイトの間だけ。

	.module	sys
	.r800
	.include "mem.inc"
	.include "vdp.inc"

H_KEYI	= 0xFD9A
H_TIMI	= 0xFD9F

_backbuf	== 0xC100		; 裏画面 1536 バイト（VRAM のパターンジェネレータと同じ並び）

	.globl	_snd_tick

	.macro	VREG	val, reg
	ld	a, val
	out	(0x99), a
	ld	a, #0x80 + reg
	out	(0x99), a
	.endm

	; VRAM に書く前の DI。タイトルの絵の帯（SCREEN 12）を表示しているあいだは、CPU から見た VRAM の番地の並びが
	; 変わる（2 つのバンクに振り分けられる）ので、帯が終わるまで待ってから DI する。A を壊す
	.macro	VDI	?l1, ?l2
l1:
	di
	ld	a, (g_inpic)
	or	a, a
	jr	z, l2
	ei
	jr	l1
l2:
	.endm

	; R#1 を書く
	.macro	VREG1	val
	ld	a, val
	out	(0x99), a
	ld	a, #0x81
	out	(0x99), a
	.endm

	.area	_DATA
_g_tick::	.ds	2	; 垂直帰線ごとに +1
_g_front::	.ds	1	; 下の帯で表示しているパターンジェネレータ（R#4 = 0 / 1）
_g_flip_req::	.ds	1	; 1 = 次の分割で g_flip_to を表示する
_g_flip_to::	.ds	1
_g_snd_on::	.ds	1	; 1 = 割り込みで音のドライバを動かす
_g_theme::	.ds	1	; いまのテーマ（0 = 宝石版、1 = MERGE MODE。docs/決定記録.md 2026-12-06）
_g_pen::	.ds	1	; bb_rect・bb_text の色
_g_len::	.ds	2	; vram_write・vram_fill の長さ
_g_vdp_us::	.ds	2	; 直前の present にかかった時間（システムタイマのカウント、1 = 3.911µs）
last_tick:	.ds	2
pr_vadj:	.ds	1
pr_sdh:		.ds	1
pr_ncol:	.ds	1
st_cb8:		.ds	1
st_y0:		.ds	1
sc_left:	.ds	1
st_big:		.ds	1
pl_due:		.ds	1
_g_split_sel::	.ds	1	; 画面の分け方（0 = ふつう、1 = タイトル。sys.h）
sp_ptr:		.ds	2	; 分割の表の、次に使う所
g_inpic:	.ds	1
_g_pg2::	.ds	1	; いまページ2 に出しているセグメント（PCM を鳴らしている間はその番号。mus_unmap が戻す先）
_g_shake::	.ds	1	; 下の帯の縦のずれ（R#23）。画面を揺らす演出。split_top が毎フレーム決める。0 = 揺らさない
_g_shake_t::	.ds	1	; 揺らす残りのフレーム数（game.c が書く）
_g_shake_a::	.ds	1	; 揺れ幅（ライン）。4 フレームごとに 1 ずつ小さくなる
_g_song::	.ds	1	; ゲーム中の曲（0〜NBGM_GAME−1。曲を選ぶ画面で決める）	; 1 = タイトルの絵の帯（SCREEN 12）を表示している（VDI が待つ）

	.area	_CODE

; ---------------------------------------------------------------------------
; void sys_install(void) — フックを書く（割り込みは止めたまま戻る）
; ---------------------------------------------------------------------------
_sys_install::
	di
	ld	a, #0xC3
	ld	(H_KEYI), a
	ld	(H_TIMI), a
	ld	hl, #hkeyi
	ld	(H_KEYI + 1), hl
	ld	hl, #htimi
	ld	(H_TIMI + 1), hl
	ld	a, #0xC9
	ld	(H_KEYI + 3), a
	ld	(H_KEYI + 4), a
	ld	(H_TIMI + 3), a
	ld	(H_TIMI + 4), a
	ret

; 走査線割込み: S#1 の FH を見て、立っていれば分割の表のとおりに切り替える
hkeyi:
	VREG	#1, 15
	in	a, (0x99)
	rrca
	call	c, split_fh
	VREG	#0, 15
	ret

; 分割の表: (切り替える先, 次に分ける行 R#19。0 = もう分けない) の並び。切り替える先は
;   0 = SCREEN 1、1 = SCREEN 3、2 = タイトルの絵（SCREEN 12）、3 = 絵の帯から SCREEN 1 へ戻す。
; 最初の切り替えはいつも SPLIT_LINE の終わり。行 N の終わりで切り替えると、ライン N+1 から新しいモードになる。
; タイトルの SCREEN 1 の帯（100〜111・172〜191）は、文字の行（13 = 104〜111、22 = 176〜183）より上を広めに取る
; （割り込みが遅れても文字が欠けないように。広げた所は空白の行が見える）。
; 表の終わりは 0xFF（そこから先は何もしない）。画面を揺らすと（R#23 を負にすると）同じフレームの中で走査線割込みが
; もう一度起きるため、表の先を読まないようにする（2026-12-20）。
sp_game:	.db	1, 0, 0xFF
;   タイトルのライン 16〜99 は絵（SCREEN 12。docs/決定記録.md 2026-12-18）。
sp_title:	.db	2, 99, 3, 111, 1, 171, 0, 0, 0xFF

; 水平帰線を待って、表の 1 つ分を切り替える。A・BC・HL を壊す
split_fh:
	ld	hl, (sp_ptr)
	ld	a, (hl)
	inc	a
	ret	z			; 表の終わり（0xFF）
	dec	a
	inc	hl
	ld	c, (hl)
	inc	hl
	ld	(sp_ptr), hl
	or	a, a
	jr	z, 5$
	cp	a, #2
	jp	z, 6$
	cp	a, #3
	jp	z, 7$
	ld	a, (_g_flip_req)
	or	a, a
	jr	z, 1$
	ld	a, (_g_flip_to)
	ld	(_g_front), a
	xor	a, a
	ld	(_g_flip_req), a
1$:
	ld	a, (_g_front)
	ld	b, a
	; 3 つのレジスタを書き終えるまでに 1 ライン近くかかるので、途中の組み合わせが 1 ライン見える。
	; 順番はモード（R#1）→ R#4 → R#2。途中は名前が帯の次の行（SCREEN 1 の行 2）のまま、文字の形が裏画面になる。
	; openMSX ではモードの切り替えが次のラインから効くので、そのラインの右側は「SCREEN 1 で、形は裏画面」になり、
	; 裏画面の左上の 2 ブロック（背景の格子）が 1 ドットの点の列に見えていた（作者の指摘 2026-12-18）。
	; そこで行 2 の名前を文字 0 にして、その色（カラーテーブルの 0 番）を地の色だけにした（scr.c の scr_init）。
	; SCREEN 3 として見えても、文字 0 の形は空白、裏画面の文字 0 は箱の外の左上（格子も壁も無いブロック）
	call	wait_hr
	VREG1	#R1_MC
	ld	a, b
	out	(0x99), a
	ld	a, #0x84
	out	(0x99), a
	VREG	#R2_MC, 2
	; 画面を揺らす（演出 ②、2026-12-20）: 下の帯だけ縦にずらす。上の帯は垂直帰線の split_top が R#23 = 0 に戻す
	ld	a, (_g_shake)
	out	(0x99), a
	ld	a, #0x80 + 23
	out	(0x99), a
	jp	8$
5$:
	; 逆向きも、途中が「SCREEN 3 で、名前は帯の空白の行」になるよう R#2 → R#4 → R#1
	call	wait_hr
	VREG	#R2_TXT, 2
	VREG	#R4_TXT, 4
	VREG1	#R1_TXT
	jp	8$
6$:
	; SCREEN 1 → 絵（SCREEN 12）。モード（R#0）を最後に、次の水平帰線の中で書く。それまでは「SCREEN 1 で、名前の表が
	; VR_BLANK（全部空白）」なので、途中のラインは地の色に見える。テーマ 1 の絵はページ1 の 128 行下にあり、R#23 で
	; 選ぶ。R#23 を動かすと走査線割込みの行（R#19）も同じだけずれるので、次に分ける行に足す
	ld	a, #1
	ld	(g_inpic), a
	call	wait_hr_edge
	VREG	#R2_PIC, 2
	ld	a, (_g_theme)
	rrca				; 0 / 0x80
	ld	b, a
	out	(0x99), a
	ld	a, #0x80 + 23
	out	(0x99), a
	ld	a, c
	add	a, b
	ld	c, a
	VREG	#R25_YJK, 25
	call	wait_hr_late
	VREG	#R0_PIC, 0
	jp	8$
7$:
	; 絵 → SCREEN 1。先にモードだけを水平帰線の中で戻し、残りは次のラインで書く（途中は 6$ と同じく、空白の名前の
	; 表の SCREEN 1）。ラインの途中でモードを変えると、そこに数ドットの乱れが出るため。
	; 割り込みが来てから書き終えるまでに 2 ライン近くかかり、その間は絵の続きの行が見えるので、絵の下には地の色の行を
	; 足してある（tools/gen_pic.py の PAD）。周辺色（R#7）は SCREEN 12 でもパレットの番号なので、書き替えない
	call	wait_hr_late
	VREG	#R0_VAL, 0
	xor	a, a
	ld	(g_inpic), a
	call	wait_hr_edge
	VREG	#0, 23
	VREG	#R2_TXT, 2
	VREG	#0, 25
8$:
	ld	a, c
	or	a, a
	ret	z
	out	(0x99), a
	ld	a, #0x80 + 19
	out	(0x99), a
	ret

wait_hr:
	VREG	#2, 15
1$:
	in	a, (0x99)		; S#2 の HR（水平帰線中）を待つ
	and	a, #0x20
	jr	z, 1$
	ret

; 水平帰線の始まりから少し待つ（モードの切り替えを、表示の外に収めるため）。
; openMSX では HR_LATE = 1〜55 のどれでも境目に乱れが出なかった（2026-12-18）。実機のずれに備えて間を取る
HR_LATE	= 20
wait_hr_late:
	call	wait_hr_edge
	ld	a, #HR_LATE
1$:
	dec	a
	jr	nz, 1$
	ret

; 水平帰線の始まりを待つ（いま帰線中なら、次の帰線まで待つ）。絵の帯の境目で使う
wait_hr_edge:
	VREG	#2, 15
1$:
	in	a, (0x99)
	and	a, #0x20
	jr	nz, 1$
2$:
	in	a, (0x99)
	and	a, #0x20
	jr	z, 2$
	ret

; 上の帯を SCREEN 1 にして、分割の表を頭に戻す（垂直帰線で。表示の外なので順番は問わない）。A・HL を壊す
split_top:
	VREG1	#R1_TXT
	VREG	#R0_VAL, 0		; 絵の帯（SCREEN 12）のまま垂直帰線に来たときのため、そのレジスタも戻す
	VREG	#0, 23
	VREG	#0, 25
	VREG	#R2_TXT, 2
	VREG	#R4_TXT, 4
	xor	a, a
	ld	(g_inpic), a
	ld	hl, #sp_game
	ld	a, (_g_split_sel)
	or	a, a
	jr	z, 1$
	ld	hl, #sp_title
1$:
	ld	(sp_ptr), hl
	VREG	#SPLIT_LINE, 19
	; 画面を揺らす（演出 ②、2026-12-20）: 残りのフレームのあいだ、下の帯のずれを +幅 / −幅 と交互にする。
	; PCM を鳴らしている間（pl_to_txt）も毎フレームここに来るので、ヒットストップの間も揺れ続ける
	ld	a, (_g_shake_t)
	or	a, a
	jr	z, 13$
	dec	a
	ld	(_g_shake_t), a
	ld	l, a
	and	a, #3
	jr	nz, 11$
	ld	a, (_g_shake_a)
	cp	a, #2
	jr	c, 11$
	dec	a
	ld	(_g_shake_a), a
11$:
	ld	a, (_g_shake_a)
	bit	0, l
	jr	nz, 13$
	neg
13$:
	ld	(_g_shake), a
	ret

; 垂直帰線
htimi:
	call	split_top
	ld	hl, (_g_tick)
	inc	hl
	ld	(_g_tick), hl
	ld	a, (_g_snd_on)
	or	a, a
	ret	z
	jp	_snd_tick

; ---------------------------------------------------------------------------
; void vdp_regs_init(void) — 分割に使うレジスタを書いて割り込みを許す
; ---------------------------------------------------------------------------
_vdp_split_on::
	di
	xor	a, a
	ld	(_g_split_sel), a
	ld	hl, #sp_game
	ld	(sp_ptr), hl
	VREG	#SPLIT_LINE, 19
	VREG	#R0_VAL, 0
	VREG1	#R1_TXT
	ei
	ret

; void vdp_reg(u8 reg, u8 val)  A = reg, L = val
_vdp_reg::
	ld	h, a
	di
	ld	a, l
	out	(0x99), a
	ld	a, h
	or	a, #0x80
	out	(0x99), a
	ei
	ret

; u8 wait_frame(void) — 垂直帰線を待つ。前に呼んでから進んだティック数を返す
_wait_frame::
	ei
1$:
	ld	hl, (_g_tick)
	ld	de, (last_tick)
	or	a, a
	sbc	hl, de
	jr	nz, 2$
	halt
	jr	1$
2$:
	ld	de, (_g_tick)
	ld	(last_tick), de
	ld	a, h
	or	a, a
	ld	a, l
	ret	z
	ld	a, #0xFF
	ret

; ---------------------------------------------------------------------------
; void vram_write(u16 vaddr, const u8 *src)  HL = vaddr, DE = src, 長さ = g_len
; ---------------------------------------------------------------------------
_vram_write::
	ex	de, hl			; HL = src, DE = vaddr
	ld	bc, (_g_len)
1$:
	ld	a, b
	or	a, c
	ret	z
	ld	a, b
	or	a, a
	jr	nz, 2$
	ld	a, c
	cp	a, #16
	jr	c, 3$
2$:
	ld	a, #16
3$:
	push	bc
	ld	b, a
	VDI
	ld	a, e
	out	(0x99), a
	ld	a, d
	and	a, #0x3F
	or	a, #0x40
	out	(0x99), a
	ld	a, b
	ld	c, #0x98
	otir
	ei
	pop	bc
	; DE += 件数、BC -= 件数
	push	hl
	ld	l, a
	ld	h, #0
	ex	de, hl
	add	hl, de
	ex	de, hl			; DE = vaddr + n
	ld	a, c
	sub	a, l
	ld	c, a
	ld	a, b
	sbc	a, #0
	ld	b, a
	pop	hl
	jr	1$

; void vram_fill(u16 vaddr, u16 val)  HL = vaddr, E = 値、長さ = g_len
_vram_fill::
	ld	bc, (_g_len)
1$:
	ld	a, b
	or	a, c
	ret	z
	VDI
	ld	a, l
	out	(0x99), a
	ld	a, h
	and	a, #0x3F
	or	a, #0x40
	out	(0x99), a
	ld	a, e
	out	(0x98), a
	ei
	inc	hl
	dec	bc
	jr	1$

; ---------------------------------------------------------------------------
; void present(u8 mode) — 裏画面を、表示していない側のパターンジェネレータへ送り、次の分割で表示させる（指示書 5.3）
;   turbo R では VDP の I/O に自動でウェイトが入り、1 バイトに約 9µs かかる（openMSX で実測。1536 バイトで約 14ms）。
;   そこで面ごとに「前に送った内容」（影、SHADOW_A / SHADOW_B）を覚えておき、変わった文字（8 バイト）だけを送る。
;   mode 0: 文字の列 0〜21（プレイフィールド）だけ比べる / 1: 全部比べる / 2: 全部送る（影も作り直す）
;   前に頼んだ切り替えがまだなら、それが済むまで待つ（表示中の面に書かないため）。
; ---------------------------------------------------------------------------
_present::
	ld	c, a
1$:
	ld	a, (_g_flip_req)
	or	a, a
	jr	z, 2$
	ei
	halt
	jr	1$
2$:
	push	bc
	call	timer_raw
	ld	(_g_vdp_us), de
	pop	bc
	ld	a, (_g_front)
	xor	a, #1
	ld	(_g_flip_to), a
	ld	b, a
	add	a, a
	add	a, a
	add	a, a
	sub	a, #BB_HI
	ld	(pr_vadj), a		; VRAM 番地の上位 = 裏画面の番地の上位 + pr_vadj
	ld	a, b
	or	a, a
	ld	a, #(SHADOW_A - 0xC100) >> 8
	jr	z, 3$
	ld	a, #(SHADOW_B - 0xC100) >> 8
3$:
	ld	(pr_sdh), a		; 影の番地の上位 = 裏画面の番地の上位 + pr_sdh
	ld	a, c
	cp	a, #2
	jp	z, pr_full
	or	a, a
	ld	a, #22
	jr	z, 4$
	ld	a, #32
4$:
	ld	(pr_ncol), a
	ld	hl, #_backbuf
	ld	b, #6
pr_band:
	push	bc
	push	hl
	ld	a, (pr_ncol)
	ld	c, a
pr_char:
	ld	a, (pr_sdh)
	add	a, h
	ld	d, a
	ld	e, l
	ld	b, #8
	push	hl
5$:
	ld	a, (de)
	cp	a, (hl)
	jr	nz, pr_diff
	inc	hl
	inc	de
	djnz	5$
	pop	hl
	ld	de, #8
	add	hl, de
	jr	pr_cnext
pr_diff:
	pop	hl			; HL = 文字の先頭
	push	bc
	VDI
	ld	a, l
	out	(0x99), a
	ld	a, (pr_vadj)
	add	a, h
	or	a, #0x40
	out	(0x99), a
	ld	bc, #0x0898
	otir
	ei
	ld	de, #-8
	add	hl, de
	ld	a, (pr_sdh)
	add	a, h
	ld	d, a
	ld	e, l
	ld	bc, #8
	ldir				; 影へ写す（HL は次の文字へ）
	pop	bc
pr_cnext:
	dec	c
	jr	nz, pr_char
	pop	hl
	inc	h
	pop	bc
	djnz	pr_band
	jr	pr_done
pr_full:
	ld	hl, #_backbuf
	ld	a, (pr_vadj)
	add	a, #BB_HI
	ld	d, a
	ld	e, #0
	ld	a, #96			; 16 バイト × 96 = 1536
	call	xfer16
	ld	hl, #_backbuf
	ld	a, (pr_sdh)
	add	a, h
	ld	d, a
	ld	e, l
	ld	bc, #1536
	ldir
pr_done:
	ld	a, #1
	ld	(_g_flip_req), a
	call	timer_raw
	ld	hl, (_g_vdp_us)
	ex	de, hl
	or	a, a
	sbc	hl, de
	ld	(_g_vdp_us), hl
	ret

; HL = 元、DE = VRAM 番地、A = 16 バイトの塊の数
xfer16:
	push	af
	VDI
	ld	a, e
	out	(0x99), a
	ld	a, d
	or	a, #0x40
	out	(0x99), a
	ld	bc, #0x1098
	otir
	ei
	ld	a, e
	add	a, #16
	ld	e, a
	jr	nc, 1$
	inc	d
1$:
	pop	af
	dec	a
	jr	nz, xfer16
	ret

; ---------------------------------------------------------------------------
; 裏画面への描画
;   ブロック (x, y) の番地 = 0xC100 + (y >> 3) * 256 + (x >> 1) * 8 + (y & 7)、x が偶数なら上位 4 ビット
; ---------------------------------------------------------------------------
; void bb_fill(u8 v)  A = 値（1536 バイト全部）
_bb_fill::
	ld	hl, #_backbuf
	ld	(hl), a
	ld	de, #_backbuf + 1
	ld	bc, #1535
	ldir
	ret

; void bb_copy(const u8 *src)  HL = src（1536 バイト）
_bb_copy::
	ld	de, #_backbuf
	ld	bc, #1536
	ldir
	ret

; void bb_plot(u16 pos, u16 col)  HL = x | y << 8、E = 色
_bb_plot::
	ld	a, h
	rrca
	rrca
	rrca
	and	a, #0x1F
	add	a, #BB_HI
	ld	b, a
	ld	a, l
	and	a, #0xFE
	add	a, a
	add	a, a
	ld	c, a
	ld	a, h
	and	a, #7
	or	a, c
	ld	c, a
	bit	0, l
	jr	nz, 1$
	ld	a, e
	add	a, a
	add	a, a
	add	a, a
	add	a, a
	ld	e, a
	ld	a, (bc)
	and	a, #0x0F
	or	a, e
	ld	(bc), a
	ret
1$:
	ld	a, (bc)
	and	a, #0xF0
	or	a, e
	ld	(bc), a
	ret

; void bb_stone(const u8 *gfx, u16 pos)  HL = 絵（tools/gen_gfx.py の形）、DE = x | y << 8（絵の左上）
;   絵は x の偶奇に合った方を呼ぶ側が選ぶ。列ごとに上から下へ書く
_bb_stone::
	ld	a, e
	and	a, #0xFE
	add	a, a
	add	a, a
	ld	(st_cb8), a
	ld	a, d
	ld	(st_y0), a
	ld	b, (hl)
	inc	hl
	ld	a, b
	and	a, #0x80
	ld	(st_big), a		; 0x80 = 詰めた形
	res	7, b
1$:
	push	bc
	ld	a, (st_cb8)
	ld	c, a
	ld	a, (st_big)
	or	a, a
	ld	a, (st_y0)
	jr	z, 2$
	call	_stone_col
	jr	3$
2$:
	call	sc_col1
3$:
	ld	a, (st_cb8)
	add	a, #8
	ld	(st_cb8), a
	pop	bc
	djnz	1$
	ret

; 詰めていない形の 1 列（y0, n, (and, or)×n）。引数と戻りは _stone_col と同じ
sc_col1:
	call	sc_setup
	jr	sc_ao

; _stone_col: 石の絵の 1 列（2 ブロック幅）を裏画面に書く。ゲームの _draw_stones からも呼ぶ
;   A = 絵の上端の y、C = 列の番地の下位（x の偶数側 * 4）、HL = 列のデータ。戻り HL = 次の列。B・DE を壊す
;   列の形（tools/gen_gfx.py の encode）: y0, n, (and, or)×n, m, or×m, k, (and, or)×k
;   真ん中の m 行は 2 ブロックとも石で埋まっているので、マスクを持たずに書き込むだけ
_stone_col::
	call	sc_setup
	call	sc_ao
	call	sc_o
	jr	sc_ao
sc_setup:
	add	a, (hl)
	inc	hl
	ld	b, a
	rrca
	rrca
	rrca
	and	a, #0x1F
	add	a, #BB_HI
	ld	d, a
	ld	a, b
	and	a, #7
	ld	b, a
	add	a, c
	ld	e, a
	ld	a, #8
	sub	a, b
	ld	(sc_left), a		; この区切り（8 行）に残る行の数
	ret
sc_ao:
	ld	c, (hl)
	inc	hl
	inc	c
	dec	c
	ret	z
1$:
	call	sc_take
2$:
	ld	a, (de)
	and	a, (hl)
	inc	hl
	or	a, (hl)
	inc	hl
	ld	(de), a
	inc	e
	djnz	2$
	call	sc_adv
	inc	c
	dec	c
	jr	nz, 1$
	ret
sc_o:
	ld	c, (hl)
	inc	hl
	inc	c
	dec	c
	ret	z
1$:
	call	sc_take
2$:
	ld	a, (hl)
	inc	hl
	ld	(de), a
	inc	e
	djnz	2$
	call	sc_adv
	inc	c
	dec	c
	jr	nz, 1$
	ret
; B = min(残り, C)。C と残りから B を引く
sc_take:
	ld	a, (sc_left)
	cp	a, c
	jr	c, 1$
	ld	a, c
1$:
	ld	b, a
	ld	a, (sc_left)
	sub	a, b
	ld	(sc_left), a
	ld	a, c
	sub	a, b
	ld	c, a
	ret
; 区切りを書き切ったら、次の区切り（1 つ下のページ）の頭へ
sc_adv:
	ld	a, (sc_left)
	or	a, a
	ret	nz
	ld	a, #8
	ld	(sc_left), a
	ld	a, e
	sub	a, #8
	ld	e, a
	inc	d
	ret

; ---------------------------------------------------------------------------
; u8 input_read(void)
;   bit0 上 / 1 下 / 2 左 / 3 右 / 4 A（スペース・トリガ A） / 5 B（トリガ B・M キー） / 6 F1 / 7 ESC。1 = 押下
; ---------------------------------------------------------------------------
_input_read::
	di
	in	a, (0xAA)
	and	a, #0xF0
	or	a, #8
	out	(0xAA), a
	in	a, (0xA9)
	cpl
	ld	e, a			; 行8: bit0 SPACE / 4 左 / 5 上 / 6 下 / 7 右
	in	a, (0xAA)
	and	a, #0xF0
	or	a, #6
	out	(0xAA), a
	in	a, (0xA9)
	cpl
	ld	d, a			; 行6: bit5 F1
	in	a, (0xAA)
	and	a, #0xF0
	or	a, #7
	out	(0xAA), a
	in	a, (0xA9)
	cpl
	ld	c, a			; 行7: bit2 ESC
	in	a, (0xAA)
	and	a, #0xF0
	or	a, #4
	out	(0xAA), a
	in	a, (0xA9)
	cpl
	ld	h, a			; 行4: bit2 M
	ld	a, #15			; ジョイスティック ポート1
	out	(0xA0), a
	in	a, (0xA2)
	and	a, #0xBF
	or	a, #0x03
	out	(0xA1), a
	ld	a, #14
	out	(0xA0), a
	in	a, (0xA2)
	cpl
	and	a, #0x3F
	ld	b, a
	ei
	bit	5, e
	jr	z, 1$
	set	0, b
1$:
	bit	6, e
	jr	z, 2$
	set	1, b
2$:
	bit	4, e
	jr	z, 3$
	set	2, b
3$:
	bit	7, e
	jr	z, 4$
	set	3, b
4$:
	bit	0, e
	jr	z, 5$
	set	4, b
5$:
	bit	2, h
	jr	z, 6$
	set	5, b
6$:
	bit	5, d
	jr	z, 7$
	set	6, b
7$:
	bit	2, c
	jr	z, 8$
	set	7, b
8$:
	ld	a, b
	ret

; ---------------------------------------------------------------------------
; void fm_write(u8 reg, u8 val)  A = reg, L = val
;   YM2413 は番地の後 12 クロック（3.4µs）、値の後 84 クロック（23.5µs）待つ必要がある（3.58MHz のクロックで）。
;   R800 はそれより速く書けてしまうので、システムタイマ（E6h、3.911µs/カウント）で待つ（指示書 8.1）。
;   番地の後: カウントが 2 進むまで（3.9µs 以上）。値の後: 8 進むまで（27µs 以上）
; ---------------------------------------------------------------------------
_fm_write::
	out	(0x7C), a
	in	a, (0xE6)
	ld	h, a
1$:
	in	a, (0xE6)
	sub	a, h
	cp	a, #2
	jr	c, 1$
	ld	a, l
	out	(0x7D), a
	in	a, (0xE6)
	ld	h, a
2$:
	in	a, (0xE6)
	sub	a, h
	cp	a, #8
	jr	c, 2$
	ret

; u16 timer_now(void) — システムタイマ（E6h/E7h）
_timer_now::
timer_raw:
	in	a, (0xE6)
	ld	e, a
	in	a, (0xE7)
	ld	d, a
	in	a, (0xE6)
	cp	a, e
	ret	nc
	ld	e, a
	in	a, (0xE7)
	ld	d, a
	ret

; u16 mulhi(u16 a, u16 b) — (a * b) >> 16。R800 の MULUW
_mulhi::
	ld	b, d
	ld	c, e
	multuw	hl, bc
	ret				; DE = 上位 16 ビット

; ---------------------------------------------------------------------------
; void theme_set(u8 t) — テーマの塊を写す（指示書 13.1）。t = 0 宝石版、1 MERGE MODE
;   テーマのセグメントをページ2 に出して、A（ページ1 の THEME_A〜）と B（ページ3 の THEME_B〜）へ写し、ページ2 を戻す。
;   パレットは呼んだ側が pal_load() で入れ直す。src/res/mem.inc・tools/gen_gfx.py の gen_themes
_theme_set::
	ld	(_g_theme), a
	add	a, #SEG_THEME0
	ld	e, a
	ld	a, i			; P/V = 割り込みが許されていたか
	push	af
	di
	ld	a, e
	out	(0xFE), a
	ld	hl, #0x8000
	ld	de, #THEME_A
	ld	bc, #THEME_A_SIZE
	ldir
	ld	de, #THEME_B		; HL は 0x8000 + THEME_A_SIZE（B の写し）
	ld	bc, #THEME_B_SIZE
	ldir
	ld	a, (V_SEG2)
	out	(0xFE), a
	pop	af
	ret	po
	ei
	ret

; void seg2(u8 seg) — ページ2 のセグメントを切り替える（番号は V_SEG2 に覚える）
; ---------------------------------------------------------------------------
_seg2::
	ld	(V_SEG2), a
	ld	(_g_pg2), a
	out	(0xFE), a
	ret

; void mus_map(u8 seg) — 曲のセグメントをページ2 に出す（音のドライバが割り込みの中か DI の間に呼ぶ）
; void mus_unmap(void) — ページ2 を、いま出しているはずのセグメント（g_pg2）に戻す
;   PCM を鳴らしている間は、ページ2 は PCM のセグメント（pcm_play が g_pg2 を書き替える）
_mus_map::
	out	(0xFE), a
	ret
_mus_unmap::
	ld	a, (_g_pg2)
	out	(0xFE), a
	ret

; ---------------------------------------------------------------------------
; void pcm_play(u8 id) — PCM を鳴らす（終わるまで戻らない。指示書 8.2）
;   PCM のセグメントの先頭: id ごとに (番地 2 バイト, 長さ 2 バイト)。8 ビット符号なし、約 8kHz（32 カウントごと）。
;   鳴らしている間は割り込みを止めるので、画面の分割は自分で行う:
;     S#1 の FH → 分割の表のとおりに切り替え（split_fh）、S#2 の VR が立ったら → 上の帯を SCREEN 1 に（split_top）。
;   時計（g_tick）はこの間止まる（ヒットストップの間だけ鳴らす前提）。BGM と効果音は垂直帰線ごとに pl_to_txt で進める。
; ---------------------------------------------------------------------------
_pcm_play::
	ld	e, a
	ld	d, #0
	ld	hl, #_theme_pcm	; テーマごとの音へ読み替える
	add	hl, de
	ld	e, (hl)
	di
	ld	a, #SEG_PCM
	ld	(_g_pg2), a
	out	(0xFE), a
	ld	l, e
	ld	h, #0
	add	hl, hl
	add	hl, hl
	add	hl, hl			; 1 つ 8 バイト（tools/gen_pcm.py）
	ld	bc, #0x8000
	add	hl, bc
	ld	e, (hl)
	inc	hl
	ld	d, (hl)
	inc	hl
	ld	c, (hl)
	inc	hl
	ld	b, (hl)
	inc	hl
	ld	a, (hl)
	add	a, #SEG_PCM
	ld	(_g_pg2), a
	out	(0xFE), a		; 音の入っているセグメント
	ex	de, hl			; HL = サンプル、BC = 長さ
	ld	a, #0x03
	out	(0xA5), a
	VREG	#2, 15
	in	a, (0x99)
	and	a, #0x40
	ld	d, a			; D = VR の前の値
	in	a, (0xE6)
	ld	(pl_due), a
pl_loop:
	VREG	#1, 15
	in	a, (0x99)
	rrca
	call	c, pl_fh
	VREG	#2, 15
	in	a, (0x99)
	and	a, #0x40
	cp	a, d
	jr	z, 1$
	ld	d, a
	or	a, a
	call	nz, pl_to_txt
1$:
	in	a, (0xE6)
	ld	e, a
	ld	a, (pl_due)
	sub	a, e
	jp	p, pl_loop		; まだ（due - now >= 0。ちょうどの時は次の周で出す）
	ld	a, (hl)
	out	(0xA4), a
	inc	hl
	ld	a, (pl_due)
	add	a, #32
	ld	(pl_due), a
	dec	bc
	ld	a, b
	or	a, c
	jp	nz, pl_loop
	ld	a, #0x80
	out	(0xA4), a
	VREG	#1, 15			; たまった割り込みの印を落とす
	in	a, (0x99)
	VREG	#0, 15
	in	a, (0x99)
	ld	a, (V_SEG2)
	ld	(_g_pg2), a
	out	(0xFE), a
	ei
	ret

; BC（残りの長さ）・HL（サンプル）・D（VR の前の値）を残す
pl_fh:
	push	bc
	push	hl
	call	split_fh
	pop	hl
	pop	bc
	ret

pl_to_txt:
	push	bc
	push	de
	push	hl
	call	split_top
	; PCM の間も BGM と効果音を進める（割り込みの代わり。止めるとテンポが遅れて聞こえる）。
	; snd_tick は数百 µs かかることがあり、その間のサンプルは次の周でまとめて出る（pl_due で追いつく）
	ld	a, (_g_snd_on)
	or	a, a
	call	nz, _snd_tick
	pop	hl
	pop	de
	pop	bc
	ret
