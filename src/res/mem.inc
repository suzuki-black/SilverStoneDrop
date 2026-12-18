; mem.inc — メモリの割り当て（asm 用。C 側は src/res/sys.h に同じ値を書く）
;
; ROM（ASCII8、8KB バンク）→ マッパーのセグメント（16KB）
;   bank 0      ROM ヘッダ・起動・ローダー（src/boot/boot.s）
;   bank 2-3    常駐部（ページ1、0x4000〜）      → SEG_RES
;   bank 4-5    ゲーム（ページ2、0x8000〜）       → SEG_GAME
;   bank 6-7    タイトル・結果（ページ2、0x8000〜）→ SEG_TITLE
;   bank 8-9    PCM（ページ2 の窓で読む）          → SEG_PCM
;   bank 10-11  PCM の続き（声など）                → SEG_PCM2
;   bank 12-13  テーマ 0（宝石版）の塊              → SEG_THEME0
;   bank 14-15  テーマ 1（MERGE MODE、PR 版）の塊   → SEG_THEME1
;   bank 16-22  タイトルの絵（SCREEN 12）         → 起動のとき VRAM へ（セグメントには写さない）
;   bank 24-27  曲（tools/gen_music.py の music.bin） → SEG_MUSIC・SEG_MUSIC2
;
; ページ3（0xC000〜）
;   0xC000-0xC00F  ローダーと常駐部が共有する固定番地（下）
;   0xC700-0xC8FF  常駐部の変数（Makefile の --data-loc）
;   0xC900-0xCFFF  テーマの塊の B（下の THEME_B）
;   0xD000-0xE3FF  ページ2 のモジュール（ゲーム／タイトル）の変数
;   0xE000-        起動時のローダー（起動後は使わない。モジュールの変数・影と重なってよい）
;   0xE400-0xEFFF  転送の影（present が使う。src/res/vdp.inc）
;   〜0xF37F       スタック（0xF380 から下へ）

BANK_RES	= 2
BANK_GAME	= 4
BANK_TITLE	= 6
BANK_PCM	= 8
BANK_PCM2	= 10
BANK_THEME0	= 12
BANK_THEME1	= 14
BANK_MUSIC	= 24
BANK_PIC	= 16		; bank 16-22  タイトルの絵（SCREEN 12。tools/gen_pic.py）。起動のとき VRAM のページ1 へ写す

; タイトルの絵の VRAM の番地（ページ1 の行 16〜。tools/gen_pic.py の PIC_Y0・THEME_ROWS・PIC_H と合わせる）
PIC_VADDR	= 0x11000
PIC_PAGES	= 216		; 256 バイトの数（行 16〜231）

SEG_GAME	= 1
SEG_RES		= 2
SEG_TITLE	= 3
SEG_PCM		= 4
SEG_PCM2	= 5
SEG_THEME0	= 6
SEG_THEME1	= 7
SEG_MUSIC	= 8		; 曲（docs/決定記録.md 2026-12-18。音のドライバが割り込みの中でページ2 に出す）
SEG_MUSIC2	= 9
SEG_NEED	= 10		; 使うセグメント 0〜9

V_CART		= 0xC000	; カートリッジのスロット ID
V_RAM		= 0xC001	; マッパー RAM のスロット ID（F000SSPP）
V_SEGS		= 0xC002	; マッパーのセグメント数（0xFF = 256 以上）
V_SEG2		= 0xC003	; いまページ2 に割り当てているセグメント（ポートは読み戻さない）

; テーマの塊（指示書 13章、docs/決定記録.md 2026-12-06。tools/gen_gfx.py の gen_themes がこの値を読む）
;   A: ページ1 の後ろ（常駐部のコードはこの手前で終わる。tools/mkrom.py が確かめる）
;   B: ページ3 の空き。パレット・表・効果音などの固定部分はここの頭
;   テーマのセグメントの中身は 0x0000〜 が A、THEME_A_SIZE〜 が B（_theme_set が写す）
THEME_A		= 0x5C00
THEME_A_SIZE	= 0x2400
THEME_B		= 0xC900
THEME_B_SIZE	= 0x0700
