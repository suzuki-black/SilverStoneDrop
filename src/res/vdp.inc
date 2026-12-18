; vdp.inc — VRAM の配置と VDP レジスタの値（asm 用。C 側は src/res/sys.h）
;
; 画面は 2 つの帯（指示書 5.4）:
;   ライン 0〜15    SCREEN 1（文字）: スコア
;   ライン 16〜191  SCREEN 3（マルチカラー）: プレイフィールド・パネル
; スプライトはどちらの帯もモード1（SCREEN 1 と 3 はどちらもモード1なので、帯でモードは変わらない）。

VR_PGT3A	= 0x0000	; SCREEN 3 のパターンジェネレータ（表裏 2 枚、R#4 = 0 / 1）
VR_PGT3B	= 0x0800
VR_PNT3		= 0x1000	; SCREEN 3 のパターンネーム（R#2 = 4）
VR_PNT1		= 0x1400	; SCREEN 1 のパターンネーム（R#2 = 5）
VR_CT1		= 0x1800	; SCREEN 1 のカラーテーブル（R#3 = 0x60）
VR_SAT		= 0x1B00	; スプライト属性（R#5 = 0x36）
VR_FONT		= 0x2000	; SCREEN 1 の文字（R#4 = 4）
VR_SPG		= 0x3800	; スプライトの絵（R#6 = 7）

R1_TXT		= 0x62		; 表示 ON・垂直帰線割込み・16×16 スプライト
R1_MC		= 0x6A		; ＋マルチカラー（M2）
R0_VAL		= 0x10		; 走査線割込み（IE1）
R2_TXT		= 5
R2_MC		= 4
R4_TXT		= 4
SPLIT_LINE	= 15		; R#19: この行の終わりで SCREEN 3 に切り替える

; タイトルの絵の帯（SCREEN 12 = G7 ＋ YJK。docs/決定記録.md 2026-12-18）
R0_PIC		= 0x1E		; G7 ＋ 走査線割込み
R2_PIC		= 0x3F		; 表示するページ = 1
R25_YJK		= 0x08		; R#25: YJK
VR_BLANK	= 0xFC00	; 切り替えの途中（SCREEN 1 で R#2 = R2_PIC）に見える名前の表。全部空白（scr_init）

BB_HI		= 0xC1		; 裏画面（1536 バイト）は 0xC100〜0xC6FF。256 境界にそろえる
SHADOW_A	= 0xE400	; 影（パターンジェネレータ A に送った内容）0xE400〜0xE9FF
SHADOW_B	= 0xEA00	; 影（B）0xEA00〜0xEFFF
