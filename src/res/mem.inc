; mem.inc — メモリの割り当て（asm 用。C 側は src/res/sys.h に同じ値を書く）
;
; ROM（ASCII8、8KB バンク）→ マッパーのセグメント（16KB）
;   bank 0      ROM ヘッダ・起動・ローダー（src/boot/boot.s）
;   bank 2-3    常駐部（ページ1、0x4000〜）      → SEG_RES
;   bank 4-5    ゲーム（ページ2、0x8000〜）       → SEG_GAME
;   bank 6-7    タイトル・結果（ページ2、0x8000〜）→ SEG_TITLE
;   bank 8-9    PCM（ページ2 の窓で読む）          → SEG_PCM
;   bank 10-11  PCM の続き（声など）                → SEG_PCM2
;
; ページ3（0xC000〜）
;   0xC000-0xC00F  ローダーと常駐部が共有する固定番地（下）
;   0xC010-        常駐部の変数（Makefile の --data-loc）
;   0xD000-0xE3FF  ページ2 のモジュール（ゲーム／タイトル）の変数
;   0xE000-        起動時のローダー（起動後は使わない。モジュールの変数・影と重なってよい）
;   0xE400-0xEFFF  転送の影（present が使う。src/res/vdp.inc）
;   〜0xF37F       スタック（0xF380 から下へ）

BANK_RES	= 2
BANK_GAME	= 4
BANK_TITLE	= 6
BANK_PCM	= 8
BANK_PCM2	= 10

SEG_GAME	= 1
SEG_RES		= 2
SEG_TITLE	= 3
SEG_PCM		= 4
SEG_PCM2	= 5
SEG_NEED	= 6		; 使うセグメント 0〜5

V_CART		= 0xC000	; カートリッジのスロット ID
V_RAM		= 0xC001	; マッパー RAM のスロット ID（F000SSPP）
V_SEGS		= 0xC002	; マッパーのセグメント数（0xFF = 256 以上）
V_SEG2		= 0xC003	; いまページ2 に割り当てているセグメント（ポートは読み戻さない）
