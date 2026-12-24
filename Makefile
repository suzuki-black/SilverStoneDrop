# ============================================================================
#  SilverStoneDrop — 「石×シルバーアクセ」落ちもの合体パズル（MSX turbo R 専用）
#
#  make          build/SilverStoneDrop.rom（ASCII8 メガロム 256KB）
#  make test     openMSX で自動プレイして、画面と計測値を build/run に残す（RAM 512KB の機械）
#  make test256  同じ試験を、増設していない RAM 256KB の機械で（結果は build/run256）
#  make release  配布の zip（build/SilverStoneDrop-$(VERSION).zip。ROM とライセンス）
#  make run      作者が遊ぶ起動（~/.openMSX/share/settings_play.xml を使う）
#  make clean
# ============================================================================
.DELETE_ON_ERROR:
.SECONDARY:

CC = sdcc
AS = sdasz80
PYTHON = python3
B = build
NAME = SilverStoneDrop
# 版の番号。上げるときは CHANGELOG.md の見出しと README のダウンロードの節も合わせる
VERSION = 0.1.0
ROM = $(B)/$(NAME).rom
MACHINE ?= My_FS-A1ST_512K
OPENMSX ?= openmsx
TIMEOUT ?= 120

CFLAGS = -mr800 --std-c11 -I$(B) --opt-code-speed $(EXTRA_CFLAGS)
# 常駐部: コードはページ1（0x4000〜）、変数はページ3（0xC700〜。0xC000〜0xC0FF は固定番地、0xC100〜0xC6FF は裏画面）
RES_LD = -mr800 --no-std-crt0 --code-loc 0x4010 --data-loc 0xC700 -Wl-m -Wl-j
# ページ2 のモジュール: コードは 0x8000〜、変数は 0xD000〜
MOD_LD = -mr800 --no-std-crt0 --code-loc 0x8010 --data-loc 0xD000 -Wl-m -Wl-j
# ゲームの区画は 16KB ぎりぎりなので、コンパイラの探索を増やして短いコードを出させる（既定 3000。約 1050 バイト縮む）
$(B)/game.rel: CFLAGS += --max-allocs-per-node 30000
# ゲームは 0xD000〜0xE23F を物理の配列（固定番地、src/game/phys.inc）に使うので、変数は 0xE240〜0xE3FF
GAME_LD = -mr800 --no-std-crt0 --code-loc 0x8010 --data-loc 0xE240 -Wl-m -Wl-j

RES_OBJ = $(B)/crt0.rel $(B)/sys.rel $(B)/main.rel $(B)/scr.rel $(B)/snd.rel $(B)/gfx_res.rel $(B)/music.rel $(B)/themesyms.rel
GAME_OBJ = $(B)/modhead.rel $(B)/game.rel $(B)/fast.rel $(B)/phys.rel $(B)/gfx_game.rel $(B)/ressyms.rel
TITLE_OBJ = $(B)/modhead.rel $(B)/boomhead.rel $(B)/title.rel $(B)/boom.rel $(B)/ressyms.rel
HDR = src/res/sys.h $(B)/music.h

.PHONY: all clean test test256 run release
all: $(ROM)

$(B):
	@mkdir -p $(B)

# --- 生成データ
$(B)/gfx_res.s: tools/gen_gfx.py tools/stones.py tools/gen_music.py tools/songs.py | $(B)
	$(PYTHON) tools/gen_gfx.py res $@
$(B)/gfx_game.s: tools/gen_gfx.py tools/stones.py | $(B)
	$(PYTHON) tools/gen_gfx.py game $@
# テーマの塊（宝石版・PR 版）と、その固定部分の番地
$(B)/themesyms.s: tools/gen_gfx.py tools/stones.py tools/theme_pr.py tools/gen_music.py tools/songs.py src/res/mem.inc assets/ref/author_icon.png | $(B)
	$(PYTHON) tools/gen_gfx.py themes $(B)
$(B)/theme0.bin $(B)/theme1.bin: $(B)/themesyms.s
$(B)/music.s: tools/gen_music.py tools/songs.py | $(B)
	$(PYTHON) tools/gen_music.py $(B)/music.s
$(B)/music.h $(B)/music.bin: $(B)/music.s
$(B)/pic.bin: tools/gen_pic.py tools/gen_gfx.py $(wildcard assets/title/*.png) | $(B)
	$(PYTHON) tools/gen_pic.py $@ $(B)/pic_preview.png
$(B)/pcm.bin: tools/gen_pcm.py assets/voice_title.u8 | $(B)
	$(PYTHON) tools/gen_pcm.py $@

# --- アセンブル・コンパイル
$(B)/boot.rel: src/boot/boot.s src/res/mem.inc | $(B)
	$(AS) -g -o $@ $<
$(B)/crt0.rel: src/res/crt0.s | $(B)
	$(AS) -g -o $@ $<
$(B)/sys.rel: src/res/sys.s src/res/mem.inc src/res/vdp.inc | $(B)
	$(AS) -g -o $@ $<
$(B)/modhead.rel: src/modhead.s | $(B)
	$(AS) -g -o $@ $<
$(B)/%.rel: $(B)/%.s
	$(AS) -g -o $@ $<
$(B)/%.rel: src/res/%.c $(HDR)
	$(CC) $(CFLAGS) -c -o $@ $<
$(B)/game.rel: src/game/game.c $(HDR)
	$(CC) $(CFLAGS) -c -o $@ $<
$(B)/title.rel: src/title/title.c $(HDR)
	$(CC) $(CFLAGS) -c -o $@ $<
$(B)/boom.rel: src/title/boom.c $(HDR)
	$(CC) $(CFLAGS) -c -o $@ $<
$(B)/boomhead.rel: src/title/boomhead.s | $(B)
	$(AS) -g -o $@ $<

# --- リンク
$(B)/boot.ihx: $(B)/boot.rel
	$(CC) -mr800 --no-std-crt0 --code-loc 0x4000 --data-loc 0xC000 -o $@ $<
$(B)/res.ihx: $(RES_OBJ)
	$(CC) $(RES_LD) -o $@ $(RES_OBJ)
# 常駐部の関数・変数の番地を、モジュールのリンク用に書き出す
$(B)/ressyms.s: $(B)/res.ihx tools/ressyms.py
	$(PYTHON) tools/ressyms.py $(B)/res.noi $@
$(B)/game.ihx: $(GAME_OBJ)
	$(CC) $(GAME_LD) -o $@ $(GAME_OBJ)
$(B)/title.ihx: $(TITLE_OBJ)
	$(CC) $(MOD_LD) -o $@ $(TITLE_OBJ)

$(ROM): $(B)/boot.ihx $(B)/res.ihx $(B)/game.ihx $(B)/title.ihx $(B)/pcm.bin $(B)/theme0.bin $(B)/theme1.bin $(B)/pic.bin $(B)/music.bin tools/mkrom.py
	$(PYTHON) tools/mkrom.py $@ $(B)/boot.ihx $(B)/res.ihx $(B)/game.ihx $(B)/title.ihx $(B)/pcm.bin $(B)/theme0.bin $(B)/theme1.bin $(B)/pic.bin $(B)/music.bin

# --- 実行
# 検証の openMSX は設定の写し（build/run/settings.xml）で動かす。作者の settings.xml を書き換えないため。
#   音量（*_volume）は触らない。音を止めるのは mute だけ。
RUN = $(B)/run
OMSX_SET = $(RUN)/settings.xml
$(OMSX_SET):
	@mkdir -p $(RUN)
	cp ~/.openMSX/share/settings.xml $@

test: $(ROM) | $(OMSX_SET)
	@mkdir -p $(RUN)
	SSD_OUT=$(abspath $(RUN)) SSD_NOI=$(abspath $(B)/game.noi) SSD_RES=$(abspath $(B)/res.noi) SSD_SEC=$${SSD_SEC:-60} \
	  timeout $(TIMEOUT) $(OPENMSX) -setting $(abspath $(OMSX_SET)) -command "set mute on" \
	  -machine $(MACHINE) -carta $(ROM) -romtype ASCII8 -script $(abspath tools/test.tcl) ; true
	@cat $(RUN)/log.txt

# 増設していない RAM 256KB の turbo R でも同じ試験をする（作者の決まり、docs/決定記録.md 2026-12-09）。
#   作者の 512KB の機械の定義を写して、大きさだけ 256KB にする。定義は build/run256/ud に置き、
#   作者の ~/.openMSX/share/machines には足さない。openMSX が作る persistent のフォルダは終わったら消す。
RUN256 = $(B)/run256
M256 = SSD_A1ST_256K
test256: $(ROM) | $(OMSX_SET)
	@mkdir -p $(RUN256)/ud/machines
	sed 's|<size>512</size>|<size>256</size>|' ~/.openMSX/share/machines/My_FS-A1ST_512K.xml > $(RUN256)/ud/machines/$(M256).xml
	@grep -q '<size>256</size>' $(RUN256)/ud/machines/$(M256).xml
	ln -sfn ~/.openMSX/share/systemroms $(RUN256)/ud/systemroms
	OPENMSX_USER_DATA=$(abspath $(RUN256)/ud) \
	SSD_OUT=$(abspath $(RUN256)) SSD_NOI=$(abspath $(B)/game.noi) SSD_RES=$(abspath $(B)/res.noi) SSD_SEC=$${SSD_SEC:-60} \
	  timeout $(TIMEOUT) $(OPENMSX) -setting $(abspath $(OMSX_SET)) -command "set mute on" \
	  -machine $(M256) -carta $(ROM) -romtype ASCII8 -script $(abspath tools/test.tcl) ; true
	rm -rf ~/.openMSX/persistent/$(M256)
	@cat $(RUN256)/log.txt

run: $(ROM)
	$(OPENMSX) -setting ~/.openMSX/share/settings_play.xml -machine $(MACHINE) -carta $(ROM) -romtype ASCII8

# 配布の zip: 「SilverStoneDrop [ASCII8].rom」（WebMSX などが中身の種類を名前で見分ける）と LICENSE
DIST = $(B)/dist/$(NAME)-$(VERSION)
release: $(ROM)
	@grep -q '^## \[$(VERSION)\]' CHANGELOG.md || { echo "CHANGELOG.md に [$(VERSION)] の見出しが無い"; exit 1; }
	@grep -q '$(NAME)-$(VERSION).zip' README.md || { echo "README.md のダウンロードの節が $(VERSION) になっていない"; exit 1; }
	rm -rf $(DIST) $(B)/$(NAME)-$(VERSION).zip
	mkdir -p $(DIST)
	cp $(ROM) "$(DIST)/$(NAME) [ASCII8].rom"
	cp LICENSE $(DIST)/
	cd $(B)/dist && zip -q -X -r ../$(NAME)-$(VERSION).zip $(NAME)-$(VERSION)
	@echo "$(B)/$(NAME)-$(VERSION).zip"
	@shasum -a 256 $(ROM) | sed 's/ .*//; s/^/ROM SHA-256: /'

clean:
	rm -rf $(B)
$(B)/fast.rel: src/game/fast.s | $(B)
	$(AS) -g -o $@ $<
$(B)/phys.rel: src/game/phys.s src/game/phys.inc | $(B)
	$(AS) -g -o $@ $<
