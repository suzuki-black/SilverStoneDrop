# SILVER STONE DROP

> ⚠️ **Work in progress.** Published for feedback and experimentation.
> **開発中の作品です。** フィードバックと実験のために公開しています。

A falling-and-merging puzzle for the **MSX turboR** (R800 · ASCII8 MegaROM). Drop stones into the box; two
stones of the same kind merge into the next one, from a plain loose stone up through silver settings and
engraved charms to a jewelled silver skull and, last, a silver dragon.

**Language:** [🇬🇧 English](#english) · [🇯🇵 日本語](#japanese)

---

<a name="english"></a>
## English

- [Features](#features)
- [Controls](#controls)
- [Requirements](#requirements)
- [Building](#building)
- [Running](#running)
- [Project structure](#project-structure)
- [Documentation](#documentation)
- [Scope & honest positioning](#scope--honest-positioning)
- [Credits](#credits)
- [License](#license)

### Features
- 12 stages of stones, from a cubic zirconia loose to a silver dragon holding a pearl. Two dragons vanish with a bonus.
- A merge scores 2^(n−1) for the stage n it makes (1, 2, 4 … 2048); two dragons give 4096. Scores have 6 digits.
- **Tarnish (いぶし銀):** resting stones slowly tarnish (0–100%). A merge averages the two, and the score is
  multiplied by the tarnish: ×1 bright, ×1.5 light, ×2 oxidized silver, ×0.5 when it has gone black.
- **Hammer:** now and then a hammer comes instead of a stone. It knocks the first stone it hits down one stage.
- **Crucible:** more rarely, a crucible comes instead. It melts every stone of the same stage as the first one it touches —
  a lucky way out of a crowded box.
- **Two themes:** the silver jewels, and **MERGE MODE**, where the stones are pull requests. Small ones are black-and-white
  screens of code; then come version numbers (0.1, 0.2, 0.3), a release candidate, v1.0 and v2.0. The hammer becomes a revert,
  the crucible a bulk close of duplicates, and stale pull requests turn grey. Colours, sounds, the title and the game-over text
  change with the theme; the rules and scores stay the same. Switch themes on a hidden config screen reached from the title.
- Fixed-point (8.8) physics for up to 64 stones, written for the R800. Falls back from 60 to 30 fps when busy.
- SCREEN 3 play field with a SCREEN 1 score band (line interrupt).
- OPLL (FM) music with a PSG detuned double and PSG noise drums. The title voice is PCM, generated with Flite.

### Controls
| Key | Action |
|---|---|
| ← → (cursor / joystick) | move the stone |
| Space / trigger A | drop |
| F1 | pause (software pause) |
| ESC (while paused) | give up |

### Requirements
An MSX turboR (FS-A1ST / FS-A1GT), or openMSX with a turboR machine. The R800 and the turboR PCM are required.

### Building
Requires [SDCC](https://sdcc.sourceforge.net/) and Python 3 with Pillow. [Flite](http://www.festvox.org/flite/)
is needed only to regenerate the title voice (`python3 tools/gen_voice.py assets/voice_title.u8`).

```bash
make
```

This produces `build/SilverStoneDrop.rom`, a 256 KB ASCII8 MegaROM image. If the default `python3` has no Pillow,
pass the interpreter: `make PYTHON=python3.14`.

### Running
```bash
openmsx -machine Panasonic_FS-A1ST -carta build/SilverStoneDrop.rom -romtype ASCII8
```

`make test` runs an autoplay test in openMSX and leaves screenshots and measurements in `build/run`.

### Project structure
```
src/boot/      cartridge loader
src/res/       resident part: VDP and line interrupt, input, sound (OPLL / PSG / PCM), font
src/game/      the game: rules and drawing (game.c), physics in R800 assembly (phys.s)
src/title/     title screen and the hidden config screen
tools/         generators: stones.py / gen_gfx.py (stones, sprites, band font, theme blocks),
               theme_pr.py (MERGE MODE art and palette), gen_music.py,
               gen_pcm.py, gen_voice.py (title voice, Flite), mkrom.py (MegaROM packer),
               test.tcl (openMSX autoplay test)
assets/        generated title voice (voice_title.u8), so a normal build needs no Flite;
               ref/author_icon.png (the author's own profile icon, drawn on MERGE MODE's large stones)
docs/          development notes
```

### Documentation
- **[Design spec / 指示書](docs/指示書.md)** — what the game is and how it is built.
- **[Decisions / 決定記録](docs/決定記録.md)** — the author's decisions and where the game departs from the spec, with dates and reasons.
- **[Received materials / 台帳](docs/台帳.md)**.

### Scope & honest positioning
The basic play is the familiar "drop and merge" puzzle. The tarnish score, the hammer and the crucible are this game's own rules,
added to make it more than a copy of that genre.
- Tested in openMSX only. It has not been run on real hardware yet.
- In normal play it runs at about 50 fps on average. In a stress test with 64 stones that never merge it runs at about
  36 fps on average (27–40 fps depending on how the pile settles); the spec asks for at least a 30 fps fallback.
- The spec's tarnish was visual only and reset on a merge. It is now a scoring rule and is averaged on a merge
  (see [Decisions](docs/決定記録.md)).

### Credits
- **Original Concept / Direction:** suzuki-black
- **Program / Graphics / Music:** Claude Code (Anthropic Claude) — all music is original
- **Voices:** [Flite](http://www.festvox.org/flite/) (Carnegie Mellon University), `rms` voice

### License
**MIT** © 2026 suzuki-black. See [LICENSE](LICENSE).

### Disclaimer
The stones and silver pieces only borrow the names of real gemstones and kinds of silverwork. They are not modelled
on any brand's products. No specific game's names, characters, images or audio are used.
MERGE MODE borrows only the general ideas of version control (pull requests, reviews, releases). It uses no service's or tool's
names, logos or mascots. The icon on its large stones is the author's own.

---

<a name="japanese"></a>
## 日本語

- [特徴](#特徴)
- [操作](#操作)
- [動作環境](#動作環境)
- [ビルド](#ビルド)
- [実行](#実行)
- [ディレクトリ構成](#ディレクトリ構成)
- [ドキュメント](#ドキュメント)
- [位置づけ](#位置づけ)
- [クレジット](#クレジット)
- [ライセンス](#ライセンス)

### 特徴
- 石は 12 段階。キュービックジルコニアのルースから、真珠を抱いたシルバーのドラゴンまで。ドラゴン 2 つは、ボーナスと一緒に消えます。
- 合体の得点は、できた石の段階を n として 2^(n−1)（1, 2, 4 … 2048）。ドラゴン 2 つが消えると 4096。得点は 6 桁です。
- **いぶし銀:** 止まっている石は少しずついぶされます（0〜100%）。合体すると 2 つの平均になり、得点にいぶしの倍率が掛かります。
  明るい銀 ×1、うすいいぶし ×1.5、いぶし銀 ×2、真っ黒 ×0.5。
- **金槌:** ときどき石の代わりに金槌が来ます。最初に当たった石を 1 段階下げます。
- **るつぼ:** もっとまれに、るつぼが来ます。最初に触れた石と同じ段階の石を、箱の中からまとめて溶かします。運がよければ一発逆転です。
- **2 つのテーマ:** 銀と宝石の版と、石がプルリクエストになる **MERGE MODE**。小さい石は白黒のソースの画面、
  そこから版の数字（0.1・0.2・0.3）、リリース候補、v1.0、v2.0 へ。金槌は revert、るつぼは重複の一括クローズになり、放置された PR は灰色になります。
  色・音・タイトル・ゲームオーバーの言葉がテーマで変わり、ルールと得点は同じです。テーマはタイトルから入る隠しのコンフィグ画面で替えます。
- 8.8 固定小数点の物理で、石は最大 64 個。R800 向けに書いています。重いときは 60fps から 30fps に落とします。
- 遊ぶ場所は SCREEN 3、得点の帯は SCREEN 1（走査線割り込み）。
- 音楽は OPLL（FM）に、PSG のデチューンとノイズのドラムを重ねています。タイトルの声は PCM で、Flite で作りました。

### 操作
| キー | 動き |
|---|---|
| ← →（カーソル・ジョイスティック） | 石を動かす |
| スペース・トリガ A | 落とす |
| F1 | 一時停止（ソフトウェアの一時停止） |
| ESC（一時停止中） | やめる |

### 動作環境
MSX turboR（FS-A1ST / FS-A1GT）、または turboR の機械を選んだ openMSX。R800 と turboR の PCM を使います。

### ビルド
[SDCC](https://sdcc.sourceforge.net/) と、Pillow の入った Python 3 が要ります。
[Flite](http://www.festvox.org/flite/) はタイトルの声を作り直すときだけ使います（`python3 tools/gen_voice.py assets/voice_title.u8`）。

```bash
make
```

`build/SilverStoneDrop.rom`（256KB の ASCII8 メガロム）ができます。既定の `python3` に Pillow が無いときは、
`make PYTHON=python3.14` のように指定してください。

### 実行
```bash
openmsx -machine Panasonic_FS-A1ST -carta build/SilverStoneDrop.rom -romtype ASCII8
```

`make test` は openMSX で自動プレイして、画面と計測値を `build/run` に残します。

### ディレクトリ構成
```
src/boot/      カートリッジのローダー
src/res/       常駐部: VDP と走査線割り込み、入力、音（OPLL・PSG・PCM）、フォント
src/game/      ゲーム本体: ルールと描画（game.c）、R800 のアセンブリで書いた物理（phys.s）
src/title/     タイトル画面と隠しのコンフィグ画面
tools/         生成ツール: stones.py / gen_gfx.py（石・スプライト・帯の文字・テーマの塊）、
               theme_pr.py（MERGE MODE の絵とパレット）、gen_music.py、
               gen_pcm.py、gen_voice.py（タイトルの声、Flite）、mkrom.py（メガロムの組み立て）、
               test.tcl（openMSX の自動プレイ試験）
assets/        作ったタイトルの声（voice_title.u8）。ふだんのビルドに Flite は要りません。
               ref/author_icon.png は作者自身のプロフィールのアイコン（MERGE MODE の大きい石に描く）
docs/          開発の記録
```

### ドキュメント
- **[指示書](docs/指示書.md)** — どんなゲームで、どう作るか。
- **[決定記録](docs/決定記録.md)** — 作者の決定と、指示書から外れたところ（日付と理由つき）。
- **[台帳](docs/台帳.md)** — 受け取った資料。

### 位置づけ
基本の遊びは、おなじみの「落として合体させる」パズルです。いぶし銀の得点・金槌・るつぼは本作の独自のルールで、
このジャンルの写しにとどまらないように足しました。
- 確かめたのは openMSX だけです。実機ではまだ動かしていません。
- ふつうに遊んでいるときは平均 50fps ほどで動きます。合体しない 64 個の石を積む負荷試験では平均 36fps ほど
  （積もり方によって 27〜40fps）です。指示書は「ダメなら 30fps」です。
- 指示書のいぶし（硫化）は見た目だけで、合体すると元に戻るものでした。本作では得点のルールにして、合体すると平均になるようにしています
  （[決定記録](docs/決定記録.md)）。

### クレジット
- **原案・監督:** suzuki-black
- **プログラム・グラフィック・音楽:** Claude Code (Anthropic Claude)。曲はすべてオリジナル
- **声:** [Flite](http://www.festvox.org/flite/)（Carnegie Mellon University）の `rms` の声

### ライセンス
**MIT** © 2026 suzuki-black。[LICENSE](LICENSE) を参照してください。

### 免責
石や銀細工は、実在の宝石や銀細工の種類の名前を借りただけのものです。特定のブランドの商品をもとにしたものではありません。
特定のゲームの名前・キャラクター・画像・音声は使っていません。
MERGE MODE は、バージョン管理の一般的な考え方（プルリクエスト・レビュー・リリース）だけを借りています。特定のサービスやツールの名前・ロゴ・
マスコットは使っていません。大きい石に描いたアイコンは作者自身のものです。
