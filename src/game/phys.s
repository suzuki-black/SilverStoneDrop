; phys.s — 石どうしの当たり（並べ替え・掃き出し・押し戻し）。指示書 6.1・6.2・6.6
;
; void solve(void)
;   1. order から消えた石を抜く
;   2. 左端（x − r、1/4 ブロック）で並べ直す（前の並びがほぼ保たれているので挿入ソート）
;   3. 左から順に、左端が自分の右端より左にあり、上下の端も重なる石とだけ判定する（掃き出し）
;   重なっていたら、1/8 ブロック単位の距離で押し戻す。押し戻しの量 = 重なり × 32 / 距離（表 tinv）、
;   これを重さ（直径の 2 乗）の比で 2 つに分ける（表 wt）。掛け算は R800 の MULUB / MULUW。
;   同じ段階どうしは押し戻さず、合体の候補として g_mlist に積む（合体そのものは C の merge()）。
;   「ほぼ止まっている」石どうしは、どちらかが更新されるフレームだけ判定する（idle）。

	.module	phys
	.r800
	.include "phys.inc"

	.area	_DATA
_nord::		.ds	1	; order に入っている石の数
_grp::		.ds	1	; このステップに更新する「ほぼ止まっている」石のグループ（ステップの数 & GRP_MASK）
_g_nmerge::	.ds	1	; 合体の候補の数
_g_mlist::	.ds	16	; 合体の候補 (i, j) × 8
_g_ncand::	.ds	2	; 計測: collide を呼んだ数
_g_ncont::	.ds	2	; 計測: 重なっていた数
ci:	.ds	1
cj:	.ds	1
cii:	.ds	1		; 0 以外 = 石 i は休んでいる
cjj:	.ds	1		; 0 以外 = 石 j は休んでいる
cti:	.ds	1		; kt[i]
dxw:	.ds	2
dyw:	.ds	2
adx:	.ds	1
ady:	.ds	1
rs:	.ds	1
pen:	.ds	1
ki:	.ds	2		; i を押す強さ
kj:	.ds	2		; j を押す強さ
dsg:	.ds	1		; d の上位バイト（符号）
si:	.ds	1
sj:	.ds	1
pa_a:	.ds	1
pa_arr:	.ds	2
pr:	.ds	2		; phys_post: 半径
pp:	.ds	2		; phys_post: &sx / &sy
_g_ntouch::	.ds	1
_g_dead::	.ds	1	; phys_post: デッドラインを越えた石がある
_g_tarn_go::	.ds	1	; game.c: このステップにいぶしを進める
_g_nf::		.ds	1	; このステップで進めるフレーム数（1 か 2。game.c が書く）

	.area	_CODE

_solve::
	push	ix
	; --- 1. 消えた石を抜き、残った石の上下左右の端（1/4 ブロック）を求める
	ld	a, (_nord)
	or	a, a
	jp	z, s_end
	ld	b, a
	ld	c, #0			; 書く位置
	ld	e, #A_ORD & 0xFF	; 読む位置
1$:
	ld	h, #A_ORD >> 8
	ld	l, e
	ld	a, (hl)			; i
	ld	l, a
	ld	h, #A_ST >> 8
	inc	(hl)
	dec	(hl)
	jr	z, 2$
	ld	d, a
	ld	a, c
	add	a, #A_ORD & 0xFF
	ld	l, a
	ld	h, #A_ORD >> 8
	ld	(hl), d
	inc	c
	ld	a, d
	or	a, #A_IDL & 0xFF
	ld	l, a
	ld	h, #A_IDL >> 8
	ld	a, (hl)
	or	a, a
	jr	nz, 2$			; 休んでいる石は動いていないので、端は前のまま
	push	bc
	push	de
	ld	a, d
	call	keys
	pop	de
	pop	bc
2$:
	inc	e
	djnz	1$
	ld	a, c
	ld	(_nord), a
	or	a, a
	jp	z, s_end

	; --- 2. 左端で並べ直す（前の並びがほぼ保たれているので挿入ソート）
	ld	b, #1
s_sort:
	ld	a, (_nord)
	cp	a, b
	jr	z, s_sweep
	ld	a, b
	add	a, #A_ORD & 0xFF
	ld	l, a
	ld	h, #A_ORD >> 8
	ld	a, (hl)			; i
	ld	(ci), a
	or	a, #K_L & 0xFF
	ld	l, a
	ld	h, #K_L >> 8
	ld	e, (hl)			; key = kl[i]
	ld	c, b
3$:
	ld	a, c
	or	a, a
	jr	z, 4$
	add	a, #(A_ORD & 0xFF) - 1
	ld	l, a
	ld	h, #A_ORD >> 8
	ld	d, (hl)			; order[c − 1]
	ld	a, d
	or	a, #K_L & 0xFF
	ld	l, a
	ld	a, (hl)
	cp	a, e
	jr	z, 4$
	jr	c, 4$			; kl[order[c − 1]] <= key → ここに入れる
	ld	a, c
	add	a, #A_ORD & 0xFF
	ld	l, a
	ld	(hl), d			; 1 つ右へずらす
	dec	c
	jr	3$
4$:
	ld	a, c
	add	a, #A_ORD & 0xFF
	ld	l, a
	ld	h, #A_ORD >> 8
	ld	a, (ci)
	ld	(hl), a
	inc	b
	jr	s_sort

	; --- 3. 掃き出し。外側 = 石 i（左から順）、内側 = i より右に並ぶ石 j。
	;   kl[j] >= kr[i] で打ち切り。上下の端が重ならない組と、どちらも休んでいる組は collide を呼ばない。
	;   内側のレジスタ: B = 残りの数、C = order の下位、D = kr[i]、E = kb[i]
s_sweep:
	ld	c, #A_ORD & 0xFF
s_outer:
	ld	a, (_nord)
	add	a, #A_ORD & 0xFF
	sub	a, c
	dec	a
	jr	z, s_end		; 右に石が残っていない
	ld	b, a
	ld	h, #A_ORD >> 8
	ld	l, c
	ld	a, (hl)
	ld	(ci), a
	or	a, #0xC0
	ld	l, a
	ld	d, (hl)			; kr[i]（0xD3C0）
	inc	h
	ld	a, (hl)
	ld	(cii), a		; idl[i]（0xD4C0）
	res	7, l
	ld	a, (hl)
	ld	(cti), a		; kt[i]（0xD440）
	ld	a, l
	xor	a, #0xC0
	ld	l, a
	ld	e, (hl)			; kb[i]（0xD480）
	push	bc
	inc	c
s_inner:
	ld	h, #A_ORD >> 8
	ld	l, c
	ld	a, (hl)			; j
	or	a, #0x80
	ld	l, a
	ld	a, (hl)			; kl[j]（0xD380）
	cp	a, d
	jr	nc, s_onext		; これより右の石は全部離れている
	inc	h
	ld	a, l
	xor	a, #0xC0
	ld	l, a
	ld	a, (hl)			; kt[j]
	cp	a, e
	jr	nc, 7$			; j の上端が i の下端より下
	ld	a, l
	xor	a, #0xC0
	ld	l, a
	ld	a, (cti)
	cp	a, (hl)			; kt[i] − kb[j]
	jr	nc, 7$			; i の上端が j の下端より下
	set	6, l
	ld	a, (hl)
	ld	(cjj), a		; idl[j]
	ld	a, (cii)
	and	a, (hl)
	jr	nz, 7$			; どちらも休んでいる
	ld	a, l
	and	a, #0x3F
	ld	(cj), a
	push	bc
	push	de
	call	collide
	pop	de
	pop	bc
7$:
	inc	c
	djnz	s_inner
s_onext:
	pop	bc
	inc	c
	jr	s_outer
s_end:
	pop	ix
	ret

; A = 石の番号 → kl・kr・kt・kb を書く
keys:
	ld	(ci), a
	ld	l, a
	ld	h, #A_ST >> 8
	ld	a, (hl)
	add	a, a
	add	a, #A_R88 & 0xFF
	ld	l, a
	ld	h, #A_R88 >> 8
	ld	c, (hl)
	inc	l
	ld	b, (hl)
	ld	(pr), bc		; 半径（8.8）
	ld	a, (ci)
	add	a, a
	ld	l, a
	ld	h, #A_SX >> 8
	ld	e, (hl)
	inc	l
	ld	d, (hl)
	call	lohi
	ld	a, (ci)
	or	a, #K_L & 0xFF
	ld	l, a
	ld	h, #K_L >> 8
	ld	(hl), d
	set	6, l
	ld	(hl), e			; kr
	ld	a, (ci)
	add	a, a
	add	a, #A_SY & 0xFF
	ld	l, a
	ld	h, #A_SY >> 8
	ld	e, (hl)
	inc	l
	ld	d, (hl)
	ld	bc, (pr)
	call	lohi
	ld	a, (ci)
	or	a, #K_T & 0xFF
	ld	l, a
	ld	h, #K_T >> 8
	ld	(hl), d
	xor	a, #0xC0
	ld	l, a
	ld	(hl), e			; kb
	ret

; DE = 中心（8.8）、BC = 半径 → D = 小さい側の端（切り捨て、負なら 0）、E = 大きい側の端（切り上げ）。1/4 ブロック
lohi:
	push	de
	ex	de, hl
	or	a, a
	sbc	hl, bc
	bit	7, h
	jr	z, 1$
	ld	hl, #0
1$:
	add	hl, hl
	add	hl, hl
	ld	a, h
	pop	hl
	add	hl, bc
	ld	bc, #63
	add	hl, bc
	bit	7, h
	jr	z, 2$
	ld	hl, #0
2$:
	add	hl, hl
	add	hl, hl
	ld	e, h
	ld	d, a
	ret

; ---------------------------------------------------------------------------
; 石 ci と cj の当たり
; ---------------------------------------------------------------------------
collide:
	ld	hl, (_g_ncand)
	inc	hl
	ld	(_g_ncand), hl
	; 段階
	ld	a, (ci)
	ld	l, a
	ld	h, #A_ST >> 8
	ld	a, (hl)
	ld	(si), a
	ld	a, (cj)
	ld	l, a
	ld	a, (hl)
	ld	(sj), a
	; rs（1/8）と、8.8 の半径の和（BC）
	ld	l, a
	ld	h, #A_R8 >> 8
	ld	a, (si)
	ld	e, a
	ld	a, (hl)
	ld	l, e
	add	a, (hl)
	ld	(rs), a
	ld	l, a
	ld	h, #0
	inc	hl			; 1/8 ブロックの余裕（近づいただけの組にも F_NEAR を付ける）
	add	hl, hl
	add	hl, hl
	add	hl, hl
	add	hl, hl
	add	hl, hl			; (rs + 1) × 32 = 8.8 の半径の和 + 余裕
	ld	c, l
	ld	b, h
	; dxw = sx[j] − sx[i]
	ld	a, (cj)
	add	a, a
	ld	l, a
	ld	h, #A_SX >> 8
	ld	e, (hl)
	inc	l
	ld	d, (hl)
	ld	a, (ci)
	add	a, a
	ld	l, a
	ld	a, (hl)
	inc	l
	ld	h, (hl)
	ld	l, a			; HL = sx[i]
	ex	de, hl
	or	a, a
	sbc	hl, de
	ld	(dxw), hl
	call	absw
	or	a, a
	sbc	hl, bc
	ret	nc			; |dx| >= 半径の和
	add	hl, bc
	add	hl, hl
	add	hl, hl
	add	hl, hl
	ld	a, h
	ld	(adx), a		; |dx| >> 5
	; dyw = sy[j] − sy[i]
	ld	a, (cj)
	add	a, a
	add	a, #A_SY & 0xFF
	ld	l, a
	ld	h, #A_SY >> 8
	ld	e, (hl)
	inc	l
	ld	d, (hl)
	ld	a, (ci)
	add	a, a
	add	a, #A_SY & 0xFF
	ld	l, a
	ld	a, (hl)
	inc	l
	ld	h, (hl)
	ld	l, a
	ex	de, hl
	or	a, a
	sbc	hl, de
	ld	(dyw), hl
	call	absw
	or	a, a
	sbc	hl, bc
	ret	nc
	add	hl, bc
	add	hl, hl
	add	hl, hl
	add	hl, hl
	ld	a, h
	ld	(ady), a
	; d2 = adx² + ady²（1/8 ブロック単位。最大 2 × 159² で 16 ビットに収まる）
	ld	b, a
	multu	a, b
	ex	de, hl
	ld	a, (adx)
	ld	b, a
	multu	a, b
	add	hl, de
	push	hl
	ld	a, (rs)
	ld	b, a
	multu	a, b			; HL = rs²
	ld	b, h
	ld	c, l			; BC = rs²
	ld	a, (rs)
	ld	l, a
	ld	h, #0
	add	hl, hl
	inc	hl
	add	hl, bc
	ex	de, hl			; DE = (rs + 1)²
	pop	hl			; HL = d2
	push	hl
	or	a, a
	sbc	hl, de
	pop	hl
	ret	nc			; d2 >= (rs + 1)² → 離れている
	; 1/8 ブロック以内に近づいた: 両方に F_NEAR（phys_post が「支えがある」と見る）
	ld	a, (ci)
	add	a, #A_FLG & 0xFF
	ld	e, a
	ld	d, #A_FLG >> 8
	ld	a, (de)
	or	a, #F_NEAR
	ld	(de), a
	ld	a, (cj)
	add	a, #A_FLG & 0xFF
	ld	e, a
	ld	a, (de)
	or	a, #F_NEAR
	ld	(de), a
	ld	d, b
	ld	e, c			; DE = rs²
	push	hl
	or	a, a
	sbc	hl, de
	pop	hl
	ret	nc			; d2 >= rs² → 触れていない
	; --- 触れている
	push	hl
	ld	hl, (_g_ncont)
	inc	hl
	ld	(_g_ncont), hl
	; 落としたばかりの石なら「触れた」の印
	ld	a, (ci)
	add	a, #A_FLG & 0xFF
	ld	e, a
	ld	d, #A_FLG >> 8
	ld	a, (de)
	bit	1, a
	jr	z, 1$
	or	a, #F_TOUCH
	ld	(de), a
1$:
	ld	c, a			; C = flg[i]
	ld	a, (cj)
	add	a, #A_FLG & 0xFF
	ld	e, a
	ld	a, (de)
	bit	1, a
	jr	z, 2$
	or	a, #F_TOUCH
	ld	(de), a
2$:
	; 同じ段階で、どちらもこのフレームに合体していなければ合体の候補
	ld	b, a			; B = flg[j]
	ld	a, (_g_nomerge)		; 計測用: 合体させない（game.c）
	or	a, a
	jr	nz, 3$
	ld	a, (si)
	ld	h, a
	ld	a, (sj)
	cp	a, h
	jr	nz, 3$
	ld	a, b
	or	a, c
	and	a, #F_MERGED
	jr	nz, 3$
	ld	a, (_g_nmerge)
	cp	a, #8
	jr	nc, 3$
	pop	hl
	ld	a, b
	or	a, #F_MERGED
	ld	(de), a			; flg[j]
	ld	a, (ci)
	add	a, #A_FLG & 0xFF
	ld	e, a
	ld	a, c
	or	a, #F_MERGED
	ld	(de), a			; flg[i]
	ld	a, (_g_nmerge)
	ld	c, a
	inc	a
	ld	(_g_nmerge), a
	ld	a, c
	add	a, a
	ld	e, a
	ld	d, #0
	ld	hl, #_g_mlist
	add	hl, de
	ld	a, (ci)
	ld	(hl), a
	inc	hl
	ld	a, (cj)
	ld	(hl), a
	ret
3$:
	pop	hl			; HL = d2
	; dist = √d2
	ld	a, h
	cp	a, #4			; d2 < 1024 なら sqA
	jr	nc, 4$
	ld	de, #A_SQA
	add	hl, de
	ld	a, (hl)
	jr	5$
4$:
	srl	h
	rr	l
	srl	h
	rr	l
	srl	h
	rr	l
	srl	h
	rr	l
	ld	de, #A_SQB
	add	hl, de
	ld	a, (hl)
5$:
	ld	c, a			; C = dist
	ld	a, (rs)
	sub	a, c
	ret	z
	ret	c			; dist >= rs
	ld	(pen), a
	ld	a, (ci)			; 押し戻した印（phys_post で速さを落とす）
	add	a, #A_FLG & 0xFF
	ld	l, a
	ld	h, #A_FLG >> 8
	set	4, (hl)
	ld	a, (cj)
	add	a, #A_FLG & 0xFF
	ld	l, a
	set	4, (hl)
	ld	a, c
	or	a, a
	jr	nz, 6$
	; ぴったり重なった: 横に 1 だけずらした扱いにする
	ld	a, #1
	ld	(adx), a
	ld	c, a
	ld	hl, #1
	ld	(dxw), hl
6$:
	; K = pen × tinv[dist] >> 8（押し戻しの強さ。pen ≤ 255、tinv ≤ 65535 なので 16 ビットに収まる）
	ld	l, c
	ld	h, #0
	add	hl, hl
	ld	de, #A_TINV
	add	hl, de
	ld	c, (hl)
	inc	hl
	ld	b, (hl)
	ld	a, (pen)
	ld	l, a
	ld	h, #0
	multuw	hl, bc			; DE:HL
	ld	l, h
	ld	h, e			; HL = K
	; 配分: ほぼ止まっている石（休んでいる石も、このステップに動かし直している石も）は動かない土台として扱い、
	;   押し戻しは全部もう片方へ。どちらもほぼ止まっていれば押さない（動かし直した石は phys_post が元の位置へ戻す）
	push	hl
	ld	a, (ci)
	add	a, #A_REST & 0xFF
	ld	l, a
	ld	h, #A_REST >> 8
	ld	a, (hl)
	sub	a, #REST_N
	sbc	a, a
	ld	b, a			; B = 0xFF なら i は動いている
	ld	a, (cj)
	add	a, #A_REST & 0xFF
	ld	l, a
	ld	a, (hl)
	sub	a, #REST_N
	sbc	a, a
	ld	c, a			; C = 0xFF なら j は動いている
	pop	hl
	ld	a, b
	or	a, c
	ret	z			; どちらもほぼ止まっている
	ld	a, b
	or	a, a
	jr	z, 8$
	ld	a, c
	or	a, a
	jr	z, 9$
	push	hl
	ld	a, (si)			; w = wt[si][sj]（i が動く割合 × 256）
	add	a, a
	add	a, a
	add	a, a
	add	a, a
	ld	c, a
	ld	a, (sj)
	add	a, c
	ld	c, a
	ld	b, #A_WT >> 8
	ld	a, (bc)
	ld	c, a
	ld	b, #0
	multuw	hl, bc
	ld	l, h
	ld	h, e			; HL = Ki = K × w >> 8
	ld	(ki), hl
	ex	de, hl
	pop	hl
	or	a, a
	sbc	hl, de
	ld	(kj), hl		; Kj = K − Ki
	jr	10$
8$:
	ld	(kj), hl		; i は休んでいる → j だけ動かす
	ld	hl, #0
	ld	(ki), hl
	jr	10$
9$:
	ld	(ki), hl		; j は休んでいる → i だけ動かす
	ld	hl, #0
	ld	(kj), hl
10$:
	; --- x
	ld	a, (dxw + 1)
	ld	(dsg), a
	ld	a, (adx)
	ld	hl, #A_SX
	call	push_axis
	; --- y
	ld	a, (dyw + 1)
	ld	(dsg), a
	ld	a, (ady)
	ld	hl, #A_SY
	call	push_axis
	; 速く動いている石に深くめり込まれた「ほぼ止まっている」石を起こす（指示書 6.3 衝撃を伝える）。
	;   ゆっくり押し合っているだけなら起こさない（起こした石がもとの深い重なりで次々に起こしていくのを防ぐ）
	ld	a, (pen)
	cp	a, #WAKE_PEN
	ret	c
	ld	a, (ci)
	add	a, #A_REST & 0xFF
	ld	e, a
	ld	d, #A_REST >> 8
	ld	a, (cj)
	add	a, #A_REST & 0xFF
	ld	l, a
	ld	h, d
	ld	a, (de)
	cp	a, #REST_N
	jr	c, 7$
	ld	a, (hl)
	cp	a, #REST_N
	ret	nc
	ld	a, (cj)			; j が動いている
	or	a, #A_SPD & 0xFF
	ld	l, a
	ld	h, #A_SPD >> 8
	ld	a, (hl)
	cp	a, #WAKE_V
	ret	c
	xor	a, a
	ld	(de), a			; i を起こす
	ret
7$:
	ld	a, (hl)
	cp	a, #REST_N
	ret	c
	ex	de, hl
	ld	a, (ci)			; i が動いている
	or	a, #A_SPD & 0xFF
	ld	l, a
	ld	h, #A_SPD >> 8
	ld	a, (hl)
	cp	a, #WAKE_V
	ret	c
	xor	a, a
	ld	(de), a			; j を起こす
	ret

; 1 つの軸の押し戻し。A = |d|（1/8）、HL = 配列（A_SX か A_SY）、dsg = d（j − i）の上位バイト
;   i へ |d| × Ki >> 8、j へ |d| × Kj >> 8。d >= 0 なら i を負、j を正の向きへ
push_axis:
	ld	(pa_arr), hl
	ld	(pa_a), a
	ld	bc, (ki)
	ld	a, b
	or	a, c
	jr	z, 1$
	ld	a, (pa_a)
	ld	l, a
	ld	h, #0
	multuw	hl, bc
	ld	l, h
	ld	h, e
	ex	de, hl			; DE = i の動き
	ld	hl, (pa_arr)
	ld	a, (ci)
	add	a, a
	add	a, l
	ld	l, a
	ld	a, (dsg)
	bit	7, a
	jr	nz, 2$
	call	sub_de			; d >= 0: i −= 
	jr	1$
2$:
	call	add_de			; d < 0: i += 
1$:
	ld	bc, (kj)
	ld	a, b
	or	a, c
	ret	z
	ld	a, (pa_a)
	ld	l, a
	ld	h, #0
	multuw	hl, bc
	ld	l, h
	ld	h, e
	ex	de, hl			; DE = j の動き
	ld	hl, (pa_arr)
	ld	a, (cj)
	add	a, a
	add	a, l
	ld	l, a
	ld	a, (dsg)
	bit	7, a
	jp	z, add_de		; d >= 0: j += 
	jp	sub_de			; d < 0: j −= 

; (HL) の 16 ビットに DE を足す / 引く。HL は変えない
add_de:
	ld	a, (hl)
	add	a, e
	ld	(hl), a
	inc	l
	ld	a, (hl)
	adc	a, d
	ld	(hl), a
	dec	l
	ret
sub_de:
	ld	a, (hl)
	sub	a, e
	ld	(hl), a
	inc	l
	ld	a, (hl)
	sbc	a, d
	ld	(hl), a
	dec	l
	ret

; HL = |HL|
absw:
	bit	7, h
	ret	z
	xor	a, a
	sub	a, l
	ld	l, a
	sbc	a, a
	sub	a, h
	ld	h, a
	ret

; ---------------------------------------------------------------------------
; void phys_pre(void) — 積分（Verlet）。order に入っている石のうち idle でないものを g_nf フレーム（1 か 2）進める。
;   速さ v = 今 − 前。横は空気の抵抗で v −= v >> 5、縦は重力 GRAV を足す。上限 ±VMAX。
;   30fps のときは 1 回の呼び出しで 2 フレーム分を進める（前は 2 回呼んでいた。結果は同じ）。
;   ついでに合体の印を消し、演出の揺れを g_nf 減らす。idle かどうかを idl[] に書く。
;   前の位置の配列は今の位置の 0x100 後ろ（A_QX = A_SX + 0x100、A_QY = A_SY + 0x100）。
; ---------------------------------------------------------------------------
GRAV	= 9
VMAX	= 320
BOX_L88	= 2 * 256
BOX_R88	= 42 * 256
FLOOR88	= 47 * 256
DEAD88	= 10 * 256	; game.c の DEAD_Y
REST_TH	= 20		; |vx| + |vy| がこれ未満なら静かなフレームとして数える
REST_MOVE = 64		; これ以上なら動いている（休みの数えを 0 に戻す）

_phys_pre::
	ld	a, (_nord)
	or	a, a
	ret	z
	ld	b, a
	ld	c, #A_ORD & 0xFF
pp_loop:
	push	bc
	ld	h, #A_ORD >> 8
	ld	l, c
	ld	a, (hl)			; i
	ld	(ci), a
	ld	e, a			; E = i
	ld	l, a
	ld	h, #A_ST >> 8
	ld	a, (hl)
	or	a, a
	jp	z, pp_next
	ld	a, (_g_nf)
	ld	d, a			; D = nf
	; 合体したばかり: nf フレーム分減らし、残っていれば F_MERGED を残す（まだ合体させない）
	ld	a, e
	or	a, #A_MCOOL & 0xFF
	ld	l, a
	ld	h, #A_MCOOL >> 8
	ld	a, (hl)
	sub	a, d
	jr	c, 1$
	ld	(hl), a
	jr	2$
1$:
	ld	(hl), #0
	ld	a, e
	add	a, #A_FLG & 0xFF
	ld	l, a
	ld	h, #A_FLG >> 8
	res	0, (hl)			; F_MERGED を消す
2$:
	; 演出の揺れを nf 減らす
	ld	l, e
	ld	h, #A_SHK >> 8
	ld	a, (hl)
	sub	a, d
	jr	nc, 3$
	xor	a, a
3$:
	ld	(hl), a
	; idle（ほぼ止まっていて、このステップは更新しない）か
	ld	a, e
	or	a, #A_IDL & 0xFF
	ld	l, a
	ld	h, #A_IDL >> 8
	ld	(hl), #0
	ld	a, e
	and	a, #GRP_MASK
	ld	b, a
	ld	a, (_grp)
	cp	a, b
	jr	z, 4$			; 更新するグループ
	ld	a, e
	add	a, #A_REST & 0xFF
	ld	c, a
	ld	b, #A_REST >> 8
	ld	a, (bc)
	cp	a, #REST_N
	jr	c, 4$
	ld	(hl), #1
	ld	a, e
	or	a, #A_SPD & 0xFF
	ld	l, a
	ld	h, #A_SPD >> 8
	ld	(hl), #0
	jp	pp_next
4$:
	; --- x: v −= v >> 5 を nf 回
	ld	a, e
	add	a, a
	ld	l, a
	ld	h, #A_SX >> 8
	call	pp_axis_x
	call	absbc
	ld	(pa_a), a		; |vx|
	; --- y: v += GRAV を nf 回
	ld	a, (ci)
	add	a, a
	add	a, #A_SY & 0xFF
	ld	l, a
	ld	h, #A_SY >> 8
	call	pp_load
	ld	a, (_g_nf)
5$:
	push	af
	ld	hl, #GRAV
	add	hl, bc
	ld	b, h
	ld	c, l
	call	clampv
	ex	de, hl
	add	hl, bc
	ex	de, hl			; s += v
	pop	af
	dec	a
	jr	nz, 5$
	call	pp_store
	call	absbc			; |vy|
	ld	hl, #pa_a
	add	a, (hl)
	jr	nc, 7$
	ld	a, #255
7$:
	ld	b, a
	ld	a, (ci)
	or	a, #A_SPD & 0xFF
	ld	l, a
	ld	h, #A_SPD >> 8
	ld	(hl), b
pp_next:
	pop	bc
	inc	c
	dec	b
	jp	nz, pp_loop
	ret

; x 軸: HL = &sx[i]
pp_axis_x:
	call	pp_load
	ld	a, (_g_nf)
1$:
	push	af
	ld	h, b
	ld	l, c
	add	hl, hl
	add	hl, hl
	add	hl, hl
	ld	a, h			; A = v >> 5（|v| <= VMAX なので 16 ビットに収まる）
	ld	l, a
	rla
	sbc	a, a
	ld	h, a
	ld	a, c
	sub	a, l
	ld	c, a
	ld	a, b
	sbc	a, h
	ld	b, a
	call	clampv
	ex	de, hl
	add	hl, bc
	ex	de, hl			; s += v
	pop	af
	dec	a
	jr	nz, 1$
	jp	pp_store

; A = min(|BC|, 255)
absbc:
	bit	7, b
	jr	z, 1$
	xor	a, a
	sub	a, c
	ld	c, a
	sbc	a, a
	sub	a, b
	ld	b, a
1$:
	ld	a, b
	or	a, a
	ld	a, c
	ret	z
	ld	a, #255
	ret

; HL = &s（下位）→ DE = s、BC = v = s − q、(pp) = &s
pp_load:
	ld	(pp), hl
	ld	e, (hl)
	inc	l
	ld	d, (hl)
	inc	h
	ld	b, (hl)
	dec	l
	ld	c, (hl)			; BC = q
	ex	de, hl
	push	hl
	or	a, a
	sbc	hl, bc
	ld	b, h
	ld	c, l
	pop	de
	ret

; DE = s、BC = 最後の v → s と q = s − v を (pp) に書く
pp_store:
	ld	hl, (pp)
	ld	(hl), e
	inc	l
	ld	(hl), d
	ex	de, hl
	or	a, a
	sbc	hl, bc
	ex	de, hl			; DE = q
	inc	h
	ld	(hl), d
	dec	l
	ld	(hl), e
	ret

; HL = &s（下位）→ BC = s − q、DE = s、q = s。HL は戻す
load_v:
	ld	e, (hl)
	inc	l
	ld	d, (hl)
	dec	l
	inc	h
	ld	a, e
	sub	a, (hl)
	ld	c, a
	ld	(hl), e
	inc	l
	ld	a, d
	sbc	a, (hl)
	ld	b, a
	ld	(hl), d
	dec	l
	dec	h
	ret

; BC を ±VMAX に収める
clampv:
	bit	7, b
	jr	nz, 1$
	ld	a, c
	sub	a, #VMAX & 0xFF
	ld	a, b
	sbc	a, #VMAX >> 8
	ret	c
	ld	bc, #VMAX
	ret
1$:
	ld	a, c
	sub	a, #(-VMAX) & 0xFF
	ld	a, b
	sbc	a, #((-VMAX) >> 8) & 0xFF
	ret	nc
	ld	bc, #-VMAX
	ret

; ---------------------------------------------------------------------------
; void phys_post(void) — 壁と床、「ほぼ止まっている」の数え上げ（指示書 6.2。game.c の旧 walls() と同じ式）
;   床に着いた落としたての石（F_GRACE）には F_TOUCH を付ける（C が landed() を呼ぶ）。
;   g_nstones = 石の数、g_nrest = ほぼ止まっている石の数、g_ntouch = F_TOUCH の付いた石の数
;   位置は ±16384 の内に収まるので、16 ビットの差の符号で大小を比べてよい。
; ---------------------------------------------------------------------------
_phys_post::
	xor	a, a
	ld	(_g_dead), a
	ld	(_g_nstones), a
	ld	(_g_nrest), a
	ld	(_g_ntouch), a
	ld	a, (_nord)
	or	a, a
	ret	z
	ld	b, a
	ld	c, #A_ORD & 0xFF
po_loop:
	push	bc
	ld	h, #A_ORD >> 8
	ld	l, c
	ld	a, (hl)
	ld	(ci), a
	ld	l, a
	ld	h, #A_ST >> 8
	ld	a, (hl)
	or	a, a
	jp	z, po_next
	add	a, a
	add	a, #A_R88 & 0xFF
	ld	l, a
	ld	h, #A_R88 >> 8
	ld	e, (hl)
	inc	l
	ld	d, (hl)
	ld	(pr), de		; 半径（8.8）
	ld	hl, #_g_nstones
	inc	(hl)
	; デッドライン: 落としたて（F_GRACE）でない石の上端 sy − r が DEAD_Y より上か（休んでいる石も見る）
	ld	a, (ci)
	add	a, #A_FLG & 0xFF
	ld	l, a
	ld	h, #A_FLG >> 8
	bit	1, (hl)
	jr	nz, 12$
	ld	a, (ci)
	add	a, a
	add	a, #A_SY & 0xFF
	ld	l, a
	ld	h, #A_SY >> 8
	ld	a, (hl)
	inc	l
	ld	h, (hl)
	ld	l, a
	or	a, a
	sbc	hl, de
	ld	de, #DEAD88
	or	a, a
	sbc	hl, de
	bit	7, h
	jr	z, 12$
	ld	a, #1
	ld	(_g_dead), a
12$:
	ld	a, (ci)
	add	a, #A_REST & 0xFF
	ld	l, a
	ld	h, #A_REST >> 8
	ld	a, (hl)
	cp	a, #REST_N
	jr	c, 1$
	ld	hl, #_g_nrest
	inc	(hl)
	; いぶし: g_tarn_go のステップに、ほぼ止まっている石を 1% 進める（100 まで。動いても戻らない）
	ld	a, (_g_tarn_go)
	or	a, a
	jr	z, 1$
	ld	a, (ci)
	add	a, #A_AGE & 0xFF
	ld	l, a
	ld	h, #A_AGE >> 8
	ld	a, (hl)
	cp	a, #100
	jr	nc, 1$
	inc	(hl)
1$:
	ld	a, (ci)
	or	a, #A_IDL & 0xFF
	ld	l, a
	ld	h, #A_IDL >> 8
	ld	a, (hl)
	or	a, a
	jr	z, 13$
	ld	a, (ci)			; 休んでいる石は動いていない（collide でも動かさない）。
	add	a, #A_FLG & 0xFF	; collide が付けた F_CONT だけ消す
	ld	l, a
	ld	h, #A_FLG >> 8
	ld	a, (hl)
	and	a, #~(F_CONT | F_NEAR)
	ld	(hl), a
	jp	po_next
13$:
	; --- 動かし直した「ほぼ止まっている」石（このステップのグループ）。
	;   何かに触れていたか床に着いていたら、動かす前の位置（q）へ戻して休んだままにする
	;   （休んでいる石に囲まれて押し戻され、速さをもらって山が揺れ続けるのを防ぐ）。
	;   1/8 ブロック以内に近づいただけなら、下がった位置で休ませる。何にも近づいていなければ、支えが無くなったので起こす。
	ld	a, (ci)
	add	a, #A_REST & 0xFF
	ld	l, a
	ld	h, #A_REST >> 8
	ld	a, (hl)
	cp	a, #REST_N
	jr	c, 16$
	ld	a, (ci)
	add	a, #A_FLG & 0xFF
	ld	l, a
	ld	h, #A_FLG >> 8
	bit	4, (hl)
	jr	nz, 14$			; 触れている（押し戻された）
	bit	5, (hl)
	jr	nz, 15$			; 1/8 ブロック以内に近づいただけ
	ld	hl, #FLOOR88
	ld	bc, (pr)
	or	a, a
	sbc	hl, bc
	ex	de, hl			; DE = 床の高さ
	ld	a, (ci)
	add	a, a
	add	a, #A_SY & 0xFF
	ld	l, a
	ld	h, #A_SY >> 8
	call	cmpv
	jr	nc, 14$			; 床に着いている
	ld	a, (ci)
	add	a, #A_REST & 0xFF
	ld	l, a
	ld	h, #A_REST >> 8
	ld	(hl), #0
	jr	16$
14$:
	ld	a, (ci)
	add	a, #A_FLG & 0xFF
	ld	l, a
	ld	h, #A_FLG >> 8
	ld	a, (hl)
	and	a, #~(F_CONT | F_NEAR)
	ld	(hl), a
	ld	a, (ci)
	add	a, a
	ld	l, a
	ld	h, #A_SX >> 8
	call	back_q
	ld	a, (ci)
	add	a, a
	add	a, #A_SY & 0xFF
	ld	l, a
	ld	h, #A_SY >> 8
	call	back_q
	jp	po_next
15$:
	; 近づいただけ: 重力で下がった位置をそのまま採り、速さは 0 にして休んだままにする
	;   （わずかに浮いて止まった石が、動かし直すたびに少しずつ下りて接する）
	res	5, (hl)
	ld	a, (ci)
	add	a, a
	ld	l, a
	ld	h, #A_SX >> 8
	call	fwd_q
	ld	a, (ci)
	add	a, a
	add	a, #A_SY & 0xFF
	ld	l, a
	ld	h, #A_SY >> 8
	call	fwd_q
	jp	po_next
16$:
	ld	a, (ci)
	add	a, #A_FLG & 0xFF
	ld	l, a
	ld	h, #A_FLG >> 8
	res	5, (hl)			; F_NEAR はこのステップだけ
	; --- 左右の壁
	ld	a, (ci)
	add	a, a
	ld	l, a
	ld	h, #A_SX >> 8
	ld	(pp), hl
	ld	de, (pr)
	ld	hl, #BOX_L88
	add	hl, de
	ex	de, hl			; DE = lo
	ld	hl, (pp)
	call	cmpv
	jr	nc, 2$
	call	put_both_de		; sx < lo
	jr	3$
2$:
	ld	hl, #BOX_R88
	ld	bc, (pr)
	or	a, a
	sbc	hl, bc
	ex	de, hl			; DE = hi
	ld	hl, (pp)
	call	cmpv
	jr	c, 3$
	jr	z, 3$
	call	put_both_de		; sx > hi
3$:
	; --- 床
	ld	a, (ci)
	add	a, a
	add	a, #A_SY & 0xFF
	ld	l, a
	ld	h, #A_SY >> 8
	ld	(pp), hl
	ld	hl, #FLOOR88
	ld	bc, (pr)
	or	a, a
	sbc	hl, bc
	ex	de, hl			; DE = fl
	ld	hl, (pp)
	call	cmpv
	jr	c, 5$
	jr	z, 5$
	push	de
	call	load_v			; BC = vy
	pop	de
	sra	b
	rr	c
	sra	b
	rr	c
	sra	b
	rr	c
	ld	(hl), e			; sy = fl
	inc	l
	ld	(hl), d
	dec	l
	inc	h
	ex	de, hl
	add	hl, bc
	ex	de, hl
	ld	(hl), e			; qy = fl + (vy >> 3)（小さく跳ねる）
	inc	l
	ld	(hl), d
	; 床の摩擦: qx = sx − (vx − (vx >> 2))
	ld	a, (ci)
	add	a, a
	ld	l, a
	ld	h, #A_SX >> 8
	call	load_v			; BC = vx、DE = sx
	push	hl
	ld	h, b
	ld	l, c
	sra	h
	rr	l
	sra	h
	rr	l
	ld	a, c
	sub	a, l
	ld	c, a
	ld	a, b
	sbc	a, h
	ld	b, a
	ex	de, hl
	or	a, a
	sbc	hl, bc
	ex	de, hl
	pop	hl
	inc	h
	ld	(hl), e
	inc	l
	ld	(hl), d
	ld	a, (ci)
	add	a, #A_FLG & 0xFF
	ld	l, a
	ld	h, #A_FLG >> 8
	bit	1, (hl)			; F_GRACE
	jr	z, 5$
	set	3, (hl)			; F_TOUCH
5$:
	; --- 天井（sy < r）
	ld	de, (pr)
	ld	hl, (pp)
	call	cmpv
	jr	nc, 6$
	call	put_both_de
6$:
	ld	a, (ci)
	add	a, #A_FLG & 0xFF
	ld	l, a
	ld	h, #A_FLG >> 8
	bit	3, (hl)
	jr	z, 7$
	ld	hl, #_g_ntouch
	inc	(hl)
7$:
	; --- 押し戻された石は速さを 1/4 落とす（積み上がった山が暴れないように）
	ld	a, (ci)
	add	a, #A_FLG & 0xFF
	ld	l, a
	ld	h, #A_FLG >> 8
	bit	4, (hl)
	jr	z, 11$
	res	4, (hl)
	ld	a, (ci)
	add	a, a
	ld	l, a
	ld	h, #A_SX >> 8
	call	damp
	ld	a, (ci)
	add	a, a
	add	a, #A_SY & 0xFF
	ld	l, a
	ld	h, #A_SY >> 8
	call	damp
11$:
	; --- 「ほぼ止まっている」の数え上げ（休んでいる石はここまで来ない）
	ld	a, (ci)
	add	a, a
	ld	l, a
	ld	h, #A_SX >> 8
	call	absd
	ld	e, a
	ld	a, (ci)
	add	a, a
	add	a, #A_SY & 0xFF
	ld	l, a
	ld	h, #A_SY >> 8
	call	absd
	add	a, e
	jr	c, 8$
	ld	c, a
	ld	a, (_g_nf)
	dec	a
	ld	a, c
	jr	z, 9$
	srl	a			; 2 フレーム分まとめて進めたときは、しきい値を 2 倍にするのと同じ
9$:
	cp	a, #REST_MOVE
	jr	nc, 8$			; はっきり動いている → 数え直し
	cp	a, #REST_TH
	jr	nc, po_next		; 押し戻しの段差（1/8 ブロック = 32）ほどの揺れ → 数えも戻しもしない
	ld	a, (ci)
	add	a, #A_REST & 0xFF
	ld	l, a
	ld	h, #A_REST >> 8
	ld	a, (_g_nf)
	add	a, (hl)
	jr	nc, 10$
	ld	a, #255			; 255 で止める
10$:
	ld	(hl), a
	jr	po_next
8$:
	ld	a, (ci)
	add	a, #A_REST & 0xFF
	ld	l, a
	ld	h, #A_REST >> 8
	ld	(hl), #0
po_next:
	pop	bc
	inc	c
	dec	b
	jp	nz, po_loop
	ret

; HL = &s → q = s − (v − v >> 2)（速さを 3/4 にする）
damp:
	call	load_v			; BC = v、DE = s
	push	hl
	ld	h, b
	ld	l, c
	sra	h
	rr	l
	sra	h
	rr	l
	ld	a, c
	sub	a, l
	ld	c, a
	ld	a, b
	sbc	a, h
	ld	b, a
	ex	de, hl
	or	a, a
	sbc	hl, bc
	ex	de, hl
	pop	hl
	inc	h
	ld	(hl), e
	inc	l
	ld	(hl), d
	ret

; (HL) − DE を比べる。carry = 小さい、Z = 等しい、どちらでもない = 大きい。HL・DE は戻す（A・C を壊す）
cmpv:
	ld	a, (hl)
	sub	a, e
	ld	c, a
	inc	l
	ld	a, (hl)
	sbc	a, d
	dec	l
	rlca
	ret	c
	rrca
	or	a, c
	ret

; HL = &s → A = min(|s − q|, 255)。q は s の 0x100 後ろ（B・C を壊す）
absd:
	ld	a, (hl)
	inc	h
	sub	a, (hl)
	ld	c, a
	dec	h
	inc	l
	ld	a, (hl)
	inc	h
	sbc	a, (hl)
	jp	m, 1$
	or	a, a
	ld	a, c
	ret	z
	ld	a, #255
	ret
1$:
	cpl
	ld	b, a
	ld	a, c
	neg
	ld	c, a
	jr	nz, 2$
	inc	b
2$:
	ld	a, b
	or	a, a
	ld	a, c
	ret	z
	ld	a, #255
	ret

; HL = &s → s = q（前の位置へ戻す）
back_q:
	inc	h
	ld	e, (hl)
	inc	l
	ld	d, (hl)
	dec	h
	ld	(hl), d
	dec	l
	ld	(hl), e
	ret

; HL = &s → q = s（速さを 0 にする）
fwd_q:
	ld	e, (hl)
	inc	l
	ld	d, (hl)
	inc	h
	ld	(hl), d
	dec	l
	ld	(hl), e
	ret

; (HL) と (HL + 0x100) に DE を書く（今と前の位置）
put_both_de:
	ld	(hl), e
	inc	l
	ld	(hl), d
	dec	l
	inc	h
	ld	(hl), e
	inc	l
	ld	(hl), d
	dec	l
	dec	h
	ret
