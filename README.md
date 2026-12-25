# SILVER STONE DROP

<p align="center">
  <img src="docs/media/title.png" width="640" alt="SILVER STONE DROP — title screen">
</p>

> ⚠️ **Work in progress.** Published for feedback and experimentation.
> **開発中の作品です。** フィードバックと実験のために公開しています。

A falling-and-merging puzzle for the **MSX turboR** (R800 · ASCII8 MegaROM). Drop stones into the box; two
stones of the same kind merge into the next one, from a plain loose stone up through silver settings and
engraved charms to a jewelled silver skull and, last, a silver dragon.

**Repository:** <https://github.com/suzuki-black/SilverStoneDrop>.

<table>
  <tr>
    <td><img src="docs/media/play.png" width="320" alt="Silver theme"><br><sub><b>SILVER</b> — the ceiling glows as the stones pile up / 積み上がると天井が光る</sub></td>
    <td><img src="docs/media/title_merge.png" width="320" alt="MERGE MODE title"><br><sub><b>MERGE MODE</b> — the hidden theme / 隠しのテーマ</sub></td>
  </tr>
  <tr>
    <td><img src="docs/media/merge_v1.png" width="320" alt="MERGE MODE, v1.0"><br><sub><b>v1.0</b> — a release / リリース</sub></td>
    <td><img src="docs/media/merge_v2.png" width="320" alt="MERGE MODE, v2.0"><br><sub><b>v2.0</b> — two v1.0 releases merged / v1.0 が 2 つで v2.0</sub></td>
  </tr>
  <tr>
    <td><img src="docs/media/select.png" width="320" alt="Choosing the music"><br><sub><b>MUSIC</b> — choose one of five songs / 5 曲から選ぶ</sub></td>
    <td><img src="docs/media/ranking.png" width="320" alt="Ranking"><br><sub><b>RANKING</b> — enter a name of up to three letters / 名前は 3 文字まで</sub></td>
  </tr>
  <tr>
    <td><img src="docs/media/twin_dragons.png" width="320" alt="Two dragons vanish"><br><sub><b>TWIN DRAGONS!</b> — two dragons vanish together / 竜が 2 つそろうと</sub></td>
    <td><img src="docs/media/all_shipped.png" width="320" alt="Two v2.0 releases vanish in MERGE MODE"><br><sub><b>ALL SHIPPED!</b> — the same in MERGE MODE / MERGE MODE では</sub></td>
  </tr>
</table>

**Language:** [🇬🇧 English](#english) · [🇯🇵 日本語](#japanese)

---

<a name="english"></a>
## English

- [Overview](#overview)
- [Features](#features)
- [Stones](#stones)
- [Controls](#controls)
- [Requirements](#requirements)
- [Download](#download)
- [Building](#building)
- [Running](#running)
- [Project structure](#project-structure)
- [Documentation](#documentation)
- [Scope & honest positioning](#scope--honest-positioning)
- [Credits](#credits)
- [License](#license)
- [Disclaimer](#disclaimer)

### Overview
- **Platform:** MSX turboR software (2 Mbit (256 KB) ASCII8 MegaROM). The physics assumes the R800.
- **Genre:** Single-player falling-and-merging puzzle.
- **Screen:** the top 16 lines are the score band in SCREEN 1; the rest is the play field, NEXT and the evolution chart
  in SCREEN 3, split by a line interrupt. The title adds a band of SCREEN 12 (YJK) for the picture.
- **Structure:** title → choose the music → play until the box overflows (a stone stays above the dotted line for 2.5 seconds)
  → top-5 ranking → back to the title. The ranking starts at 5,000 / 4,000 / 3,000 / 2,000 / 1,000. In the top 5 you enter
  a name of up to three letters (kept, like the scores, until the power goes off). Leave the title screen alone
  for 20 seconds and the ranking comes up there too. If you miss the top 5,
  it shows your score, how many more points the 5th place needs, and the biggest stone you made.

### Features
- **12 stages of stones**, from a cubic zirconia loose to a silver dragon holding a pearl. Two dragons vanish with a bonus.
- **Scores:** a merge scores 2^(n−1) for the stage n it makes (1, 2, 4 … 2048); two dragons give 4096. Scores have 6 digits.
- **Tarnish (いぶし銀):** resting stones slowly tarnish (0–100%). A merge averages the two, and the score is
  multiplied by the tarnish: ×1 bright, ×1.5 light, ×2 oxidized silver, ×0.5 when it has gone black.
- **Hammer:** now and then a hammer comes instead of a stone. It knocks the first stone it hits down one stage.
  Tools hit only with their tip: a dotted line shows which stone the tool will land on, marked with a red ×.
- **Crucible:** more rarely, a crucible comes instead. It melts every stone of the same stage as the first one it touches —
  a lucky way out of a crowded box.
- **Philosopher's stone:** only when the box is crowded, then as often as the hammer. It gathers every stone of the same stage as the
  first one it touches into a single new stone one stage up (two stages up when it gathers four or more), polished like new,
  grown in place of the lowest of them. For 1.5 seconds afterwards, any stone that was already in the box and ends up above
  the dotted line simply vanishes, so the rescue never ends your game.
- **Chains:** when a freshly merged stone merges again right away, it is a chain. Each step of a chain plays the merge sound
  a little higher and lights up a wider area. A 3-chain turns your NEXT into a hammer, a 4-chain into a philosopher's stone
  ("CHAIN BONUS!"). Chains do not change the score.
- **NORMAL / EASY:** choose on the title screen. EASY brings tools more often (the hammer only once the stones are piled high) and adds two of its own: the **sieve** (once the box
  holds 12 stones) clears every stage 1–3 stone, and the **dragon flute** (while a stage 9 or bigger stone is in the box) raises the biggest stone below a
  dragon by one stage. Both are followed by the same 1.5 seconds of tidying up as the philosopher's stone. Each difficulty keeps its own ranking.
- **Ceiling glow:** when settled stones come close to the dotted line, the line heats up and a red glow spreads down from it,
  longer the closer they get. In EASY, tools are sure to come while it glows (once five stones have come since the last one
  and the box holds ten).
- **Two dragons:** when two silver dragons meet, the game stops for a full-screen show of light, colour and big letters.
- **Two themes:** the silver jewels, and **MERGE MODE**, where the stones are pull requests. Small ones are black-and-white
  screens of code; then come version numbers (0.1, 0.2, 0.3), a release candidate, v1.0 and v2.0. The hammer becomes a revert,
  the crucible a bulk close of duplicates, the philosopher's stone a squash merge, the sieve a clean-up of small ones, the dragon flute a version bump, and stale pull requests turn grey. Colours, sounds, the title and the game-over text
  change with the theme; the rules and scores stay the same. Switch themes on a hidden config screen reached from the title.
- **Sound test** on the same config screen: every song, every sound effect and the PCM sounds of the current theme.
- **Background:** a quilted diamond lattice over the whole game screen, the score band and NEXT included, in a dark colour
  that no stone uses, so the stones stay easy to see.
- **Physics:** fixed-point (8.8) for up to 64 stones, written in R800 assembly. Falls back from 60 to 30 fps when busy.
- **Music:** eight original songs on MSX-MUSIC (YM2413), each with its own custom lead voice, doubled by PSG and with PSG
  noise on the drums. Pick one of five game songs (baroque pop, jazz, rock, techno, celtic) with LEFT/RIGHT before each game. The title voice is turboR
  internal PCM, generated with Flite.

### Stones
| # | Silver | MERGE MODE | Score |
|---|---|---|---|
| 1 | Cubic zirconia (loose) | Typo fix | 1 |
| 2 | Quartz | README | 2 |
| 3 | Onyx | Lint fix | 4 |
| 4 | Tiger's eye | Bug fix | 8 |
| 5 | Garnet | Tests | 16 |
| 6 | Amethyst | Small feature | 32 |
| 7 | Lapis lazuli | Refactor (0.1) | 64 |
| 8 | Moonstone | New feature (0.2) | 128 |
| 9 | Turquoise | Deps update (0.3) | 256 |
| 10 | Opal | Release candidate (RC) | 512 |
| 11 | Jewelled silver skull | v1.0 | 1024 |
| 12 | Silver dragon | v2.0 | 2048 |

Stones you drop are stages 1–5. Two stage-12 stones vanish together for 4096. The tarnish multiplier applies to every score.

### Controls
| Input | Action |
|-------|--------|
| ← → (cursor / joystick) | Move the stone · NORMAL / EASY on the title screen |
| Space / trigger A | Drop · start |
| Move a tool out past either wall, then Space | Throw the tool away without using it (stones cannot leave the box) |
| **F1** | Pause / resume (a software pause). Please don't use the turboR's own pause key |
| ESC (while paused) | Give up |
| Name entry: ← → / Space / ESC or trigger B | Change the letter / set it (a blank ends the name) / go back one letter |
| ↑↑↓↓←→←→ B A on the title screen | Hidden config screen (THEME: silver / MERGE MODE; SOUND: sound test). ↑↓ choose, ←→ change, Space plays a sound, ESC returns |

### Requirements
- **Target hardware: MSX turboR** (FS-A1ST / FS-A1GT). The R800 and the turboR PCM are required.
- The turboR system ROM is copyrighted and is **not** included. Development and testing are done in
  [openMSX](https://openmsx.org/) with a machine built from a dumped turboR BIOS.
- It has not been run on real hardware yet. The author's machine is not in good shape, so testing on real hardware may have to wait.

### Download
The ROM is on the [Releases page](https://github.com/suzuki-black/SilverStoneDrop/releases/latest). `SilverStoneDrop-0.2.0.zip` holds
`SilverStoneDrop [ASCII8].rom`, a 256 KB ASCII8 MegaROM image, and the license. It needs an MSX turboR (or openMSX with a turboR machine).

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
               theme_pr.py (MERGE MODE art and palette), songs.py / gen_music.py (songs and sound effects),
               gen_pic.py / prep_title.py (title pictures for SCREEN 12),
               gen_pcm.py, gen_voice.py (title voice, Flite), mkrom.py (MegaROM packer),
               test.tcl (openMSX autoplay test)
assets/        generated title voice (voice_title.u8), so a normal build needs no Flite;
               title/ (the title pictures, 256 wide);
               ref/author_icon.png (the author's own profile icon, drawn on MERGE MODE's large stones)
showcase/      scripts for recording play videos with TurboRShowcase
docs/          development notes; media/ holds the screenshots in this README
```

### Documentation
- **[Design spec / 指示書](docs/指示書.md)** — what the game is and how it is built.
- **[Decisions / 決定記録](docs/決定記録.md)** — the author's decisions and where the game departs from the spec, with dates and reasons.
- **[Received materials / 台帳](docs/台帳.md)**.
- **[CHANGELOG](CHANGELOG.md)**.

### Scope & honest positioning
The basic play is the familiar "drop and merge" puzzle. The tarnish score, the hammer, the crucible and the philosopher's stone are this game's own rules,
added to make it more than a copy of that genre.
- Tested in openMSX only. It has not been run on real hardware yet.
- In normal play it runs at about 50 fps on average. In a stress test with 64 stones that never merge it runs at about
  36 fps on average (27–40 fps depending on how the pile settles); the spec asks for at least a 30 fps fallback.
- The spec's tarnish was visual only and reset on a merge. It is now a scoring rule and is averaged on a merge
  (see [Decisions](docs/決定記録.md)).

### Credits
- **Original Concept / Direction:** suzuki-black
- **Program / Graphics / Music:** Claude Code (Anthropic Claude) — all music is original
- **Title pictures:** drawn by an image-generation AI at the author's request, fitted to SCREEN 12 by `tools/prep_title.py`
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

- [概要](#概要)
- [特徴](#特徴)
- [石](#石)
- [操作](#操作)
- [動作環境](#動作環境)
- [ダウンロード](#ダウンロード)
- [ビルド](#ビルド)
- [実行](#実行)
- [ディレクトリ構成](#ディレクトリ構成)
- [ドキュメント](#ドキュメント)
- [位置づけ](#位置づけ)
- [クレジット](#クレジット)
- [ライセンス](#ライセンス)
- [免責](#免責)

### 概要
- **対応機種:** MSX turboR 用ソフト（2 メガビット（256KB）の ASCII8 メガROM）。物理は R800 を前提にしています。
- **ジャンル:** 1 人用の、落として合体させるパズル。
- **画面:** 上 16 ラインが SCREEN 1 の得点の帯、残りが SCREEN 3 の箱・NEXT・進化表。走査線割込みで分けています。
  タイトルは、絵の帯だけ SCREEN 12（YJK）にしています。
- **構成:** タイトル → 曲を選ぶ → 箱があふれる（点線より上に石が 2.5 秒とどまる）までプレイ → 5 位までのランキング → タイトルへ。
  ランキングの初期値は 5000・4000・3000・2000・1000 点。5 位までに入ると、英字 3 文字までの名前を入れます
  （得点と同じく、電源を切るまで残ります）。タイトルで 20 秒待っても、ランキングが出ます。5 位に入らなかったときは、自分の点と、5 位まであと何点かと、
  いちばん大きく育てた石を出します。

### 特徴
- **石は 12 段階。** キュービックジルコニアのルースから、真珠を抱いたシルバーのドラゴンまで。ドラゴン 2 つは、ボーナスと一緒に消えます。
- **得点:** できた石の段階を n として 2^(n−1)（1, 2, 4 … 2048）。ドラゴン 2 つが消えると 4096。得点は 6 桁です。
- **いぶし銀:** 止まっている石は少しずついぶされます（0〜100%）。合体すると 2 つの平均になり、得点にいぶしの倍率が掛かります。
  明るい銀 ×1、うすいいぶし ×1.5、いぶし銀 ×2、真っ黒 ×0.5。
- **金槌:** ときどき石の代わりに金槌が来ます。最初に当たった石を 1 段階下げます。
  道具は先端だけで当たります。持っている間は、当たる石まで点線が伸び、当たる所に赤い × が付きます。
- **るつぼ:** もっとまれに、るつぼが来ます。最初に触れた石と同じ段階の石を、箱の中からまとめて溶かします。運がよければ一発逆転です。
- **賢者の石:** 箱が混んでいるときだけ、金槌と同じくらいの割合で来ます。最初に触れた石と同じ段階の石を箱の中から全部集め、
  1 段階上の新品の石 1 個にまとめます（4 個以上集めたら 2 段階上）。大きくするのは、集めた石のうちいちばん下の石です。
  そのあと 1.5 秒のあいだ、もとから箱にあった石が点線より上に出たら消えるので、助けたせいでゲームオーバーにはなりません。
- **連鎖:** 合体でできた石がすぐまた合体すると連鎖です。連鎖が続くほど合体の音が高くなり、光が広がります。
  3 連鎖で NEXT が金槌に、4 連鎖で賢者の石に替わります（「CHAIN BONUS!」）。連鎖で得点は変わりません。
- **NORMAL と EASY:** タイトル画面で選びます。EASY では道具が早めに来て（金槌は石が高く積まれているときだけ）、EASY だけの道具も 2 つ出ます。**ふるい**（箱の石が 12 個以上のとき）は
  1〜3 段階目の石を全部消し、**竜の笛**（9 段階目以上の石が箱にあるとき）は竜以外でいちばん大きい石を 1 段階上げます。
  どちらも、そのあと 1.5 秒は賢者の石と同じように、点線より上に出た石を片付けます。ランキングは難易度ごとに分かれます。
- **天井の光:** 止まった石が点線に近づくと、線が熱したように光り、赤い光が下へにじみます。近いほど長く伸びます。
  EASY では、光っているあいだは道具が必ず来ます（前の道具から石が 5 個来ていて、箱の石が 10 個以上のとき）。
- **竜と竜:** 銀の竜が 2 つ出会うと、ゲームが止まって、画面いっぱいの光と色と大きな文字の見せ場になります。
- **2 つのテーマ:** 銀と宝石の版と、石がプルリクエストになる **MERGE MODE**。小さい石は白黒のソースの画面、
  そこから版の数字（0.1・0.2・0.3）、リリース候補、v1.0、v2.0 へ。金槌は revert、るつぼは重複の一括クローズ、賢者の石は squash merge、ふるいは小さい PR の片付け、竜の笛は版の繰り上げになり、放置された PR は灰色になります。
  色・音・タイトル・ゲームオーバーの言葉がテーマで変わり、ルールと得点は同じです。テーマはタイトルから入る隠しのコンフィグ画面で替えます。
- **サウンドテスト:** 同じコンフィグ画面で、すべての曲・すべての効果音・いまのテーマの PCM を鳴らせます。
- **背景:** ゲーム画面の全体（得点の帯と NEXT も）に、キルティングのような菱形の格子。石に使わない暗い色で描くので、石は見やすいままです。
- **物理:** 8.8 固定小数点で、石は最大 64 個。R800 のアセンブリで書いています。重いときは 60fps から 30fps に落とします。
- **音楽:** MSX-MUSIC（YM2413）のオリジナル曲 8 曲。曲ごとに自作の主旋律の音色を持ち、PSG を重ね、ドラムに PSG のノイズを重ねています。
  ゲームの前に、5 曲（バロック調のポップ・ジャズ・ロック・テクノ・ケルト）から左右キーで選べます。タイトルの声は turboR 内蔵 PCM で、Flite で作りました。

### 石
| 段階 | 銀 | MERGE MODE | 得点 |
|---|---|---|---|
| 1 | キュービックジルコニア（ルース） | typo 修正 | 1 |
| 2 | 水晶 | README 更新 | 2 |
| 3 | オニキス | lint 修正 | 4 |
| 4 | タイガーアイ | バグ修正 | 8 |
| 5 | ガーネット | テスト追加 | 16 |
| 6 | アメジスト | 小さな機能追加 | 32 |
| 7 | ラピスラズリ | リファクタリング（0.1） | 64 |
| 8 | ムーンストーン | 新機能（0.2） | 128 |
| 9 | ターコイズ | 依存関係の更新（0.3） | 256 |
| 10 | オパール | リリース候補（RC） | 512 |
| 11 | 宝石入りのシルバースカル | v1.0 | 1024 |
| 12 | シルバーのドラゴン | v2.0 | 2048 |

落ちてくる石は 1〜5 段階目です。12 段階目が 2 つそろうと、一緒に消えて 4096。どの得点にも、いぶしの倍率が掛かります。

### 操作
| 入力 | 動作 |
|------|------|
| ← →（カーソル・ジョイスティック） | 石を動かす・タイトル画面で NORMAL / EASY を替える |
| スペース・トリガ A | 落とす・開始 |
| 道具を左右の壁の外へ出してスペース | 道具を使わずに捨てる（石は外へ出せない） |
| **F1** | 一時停止・再開（ソフトウェアの一時停止）。turbo R 本体のポーズキーは使わないでください |
| ESC（一時停止中） | やめる |
| 名前入れ: ← → ／ スペース ／ ESC・トリガ B | 文字を替える ／ 決める（空きを決めると終わり） ／ 1 文字戻る |
| タイトルで ↑↑↓↓←→←→ B A | 隠しのコンフィグ画面（THEME: 銀 / MERGE MODE、SOUND: サウンドテスト）。↑↓ で選ぶ、←→ で替える、スペースで鳴らす、ESC で戻る |

### 動作環境
- **MSX turboR**（FS-A1ST / FS-A1GT）。R800 と turboR の PCM を使います。
- turboR 本体 ROM は著作物のため**同梱していません**。開発と検証は [openMSX](https://openmsx.org/) で、
  実機の BIOS を吸い出した機種定義を使って行っています。
- 実機ではまだ動かしていません。作者の実機の調子が悪く、実機での確認はしばらくできないかもしれません。

### ダウンロード
ROM は [Releases のページ](https://github.com/suzuki-black/SilverStoneDrop/releases/latest)にあります。`SilverStoneDrop-0.2.0.zip` の中身は
256KB の ASCII8 メガROM イメージ `SilverStoneDrop [ASCII8].rom` とライセンスです。MSX turboR（または turboR の機種を使う openMSX）で動きます。

### ビルド
[SDCC](https://sdcc.sourceforge.net/) と Python 3（Pillow）が必要です。
[Flite](http://www.festvox.org/flite/) はタイトルの声を作り直すときだけ使います（`python3 tools/gen_voice.py assets/voice_title.u8`）。

```bash
make
```

`build/SilverStoneDrop.rom`（256KB の ASCII8 メガROM）ができます。既定の `python3` に Pillow が無いときは、
`make PYTHON=python3.14` のように Python を指定してください。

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
               theme_pr.py（MERGE MODE の絵とパレット）、songs.py / gen_music.py（曲と効果音）、
               gen_pic.py / prep_title.py（SCREEN 12 のタイトルの絵）、
               gen_pcm.py、gen_voice.py（タイトルの声、Flite）、mkrom.py（メガROM の組み立て）、
               test.tcl（openMSX の自動プレイ試験）
assets/        作ったタイトルの声（voice_title.u8）。ふだんのビルドに Flite は要りません。
               title/ はタイトルの絵（横 256）。
               ref/author_icon.png は作者自身のプロフィールのアイコン（MERGE MODE の大きい石に描く）
showcase/      TurboRShowcase でプレイ動画を録るための台本
docs/          開発ノート。media/ はこの README の画面写真
```

### ドキュメント
- **[指示書](docs/指示書.md)** — どんなゲームで、どう作るか。
- **[決定記録](docs/決定記録.md)** — 作者の決定と、指示書から外れたところ（日付と理由つき）。
- **[台帳](docs/台帳.md)** — 受け取った資料。
- **[CHANGELOG](CHANGELOG.md)**。

### 位置づけ
基本の遊びは、おなじみの「落として合体させる」パズルです。いぶし銀の得点・金槌・るつぼ・賢者の石は本作の独自のルールで、
このジャンルの写しにとどまらないように足しました。
- 確かめたのは openMSX だけです。実機ではまだ動かしていません。
- ふつうに遊んでいるときは平均 50fps ほどで動きます。合体しない 64 個の石を積む負荷試験では平均 36fps ほど
  （積もり方によって 27〜40fps）です。指示書は「ダメなら 30fps」です。
- 指示書のいぶし（硫化）は見た目だけで、合体すると元に戻るものでした。本作では得点のルールにして、合体すると平均になるようにしています
  （[決定記録](docs/決定記録.md)）。

### クレジット
- **原案・監督:** suzuki-black
- **プログラム・グラフィック・音楽:** Claude Code (Anthropic Claude)。曲はすべてオリジナル
- **タイトルの絵:** 作者の頼みで画像生成 AI が描いたもの。`tools/prep_title.py` で SCREEN 12 に合わせています
- **声:** [Flite](http://www.festvox.org/flite/)（Carnegie Mellon University）の `rms` の声

### ライセンス
**MIT** © 2026 suzuki-black。[LICENSE](LICENSE) を参照してください。

### 免責
石や銀細工は、実在の宝石や銀細工の種類の名前を借りただけのものです。特定のブランドの商品をもとにしたものではありません。
特定のゲームの名前・キャラクター・画像・音声は使っていません。
MERGE MODE は、バージョン管理の一般的な考え方（プルリクエスト・レビュー・リリース）だけを借りています。特定のサービスやツールの名前・ロゴ・
マスコットは使っていません。大きい石に描いたアイコンは作者自身のものです。
