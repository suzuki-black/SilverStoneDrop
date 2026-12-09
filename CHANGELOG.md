# Changelog

形式は [Keep a Changelog](https://keepachangelog.com/ja/1.1.0/)、バージョンは [SemVer](https://semver.org/lang/ja/) に従う。

## [Unreleased]

## [0.0.1] - 2026-12-09

最初の公開版。

### Added
- MSX turboR 専用の、落として合体させるパズル。R800・256KB の ASCII8 メガROM。
- 12 段階の石（キュービックジルコニアのルースから、真珠を抱いたシルバーのドラゴンまで）。合体の得点は 2^(n−1)、ドラゴン 2 つで 4096。
- いぶし銀: 止まっている石が少しずついぶされ、得点に倍率が掛かる（×1・×1.5・×2・真っ黒は ×0.5）。合体すると 2 つの平均になる。
- 金槌（最初に当たった石を 1 段階下げる）と、まれに来るるつぼ（同じ段階の石をまとめて溶かす）。
- 8.8 固定小数点の物理（石は最大 64 個、R800 のアセンブリ）。重いときは 60fps から 30fps に落とす。
- 遊ぶ場所は SCREEN 3、得点の帯は SCREEN 1（走査線割り込み）。タイトルは SCREEN 1 と 3 を 5 つの帯に分けて文字を出す。
- 音楽は OPLL（FM）に PSG のデチューンとノイズのドラムを重ねたオリジナル曲。タイトルの声と大きい合体の音は turboR の PCM。
- 隠しテーマ MERGE MODE: 石がプルリクエストになる（白黒のソースの画面から 0.1・0.2・0.3、RC、v1.0、v2.0）。金槌は revert、
  るつぼは重複の一括クローズ。色・音・タイトル・ゲームオーバーの言葉が替わり、ルールと得点は同じ。
- タイトルの隠しコマンド（↑↑↓↓←→←→ B A）で入るコンフィグ画面: テーマの切り替えと、サウンドテスト（曲・効果音 17・PCM 4）。
- F1 でソフトウェアの一時停止、一時停止中の ESC でやめる。上位 5 つの得点のランキング（電源を切ると消える）。
- `make test`（RAM 512KB の機械）と `make test256`（増設していない RAM 256KB の機械）の openMSX の自動プレイ試験。

[Unreleased]: https://github.com/suzuki-black/SilverStoneDrop/compare/v0.0.1...HEAD
[0.0.1]: https://github.com/suzuki-black/SilverStoneDrop/releases/tag/v0.0.1
