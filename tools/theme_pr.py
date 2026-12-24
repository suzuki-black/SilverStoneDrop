#!/usr/bin/env python3
"""テーマ 1「MERGE MODE」（PR 版）の絵とパレット。指示書 13.4、docs/決定記録.md 2026-12-06。

丸い石を「コミットの丸」に見立てる。宝石版の「石の色＋枠」の作りをそのまま使う。
  石の色・中の模様 → PR の種類と差分の行（緑 = 追加行、赤 = 削除行のしま）
  枠 → 状態（なし = 下書き、黄 = CI 実行中、緑 = CI 通過、紫＋チェック = 承認済み）
  いぶし → stale（放置された PR が灰色になる）
大きさ・得点・ルールは宝石版と同じ（tools/stones.py の DIAM・SCORE）。
名前のルール（指示書 13.4）: 特定のサービスやツールの名前・ロゴ・マスコットは使わない。Git のロゴも描かない。

  python3 tools/theme_pr.py build/theme_pr.png   拡大した見本（いぶし 0〜3）を作る
"""
import math
import os

from stones import DIAM, disc, ring, grid, put

# 指示書 13.4 のパレット案。RGB 各 3 ビット
PALETTE = [
    (1, 1, 2),  # 0 背景（青みの暗い灰色。前は (1,1,1)。タイトルの絵（YJK）でも同じ色が出せる色にした。docs/決定記録.md 2026-12-18）
    (3, 3, 4),  # 1 箱の壁
    (7, 6, 1),  # 2 黄色（CI 実行中の枠）
    (4, 4, 4),  # 3 灰色（stale・下書き）
    (7, 7, 7),  # 4 白
    (5, 5, 5),  # 5 薄い灰色
    (0, 0, 0),  # 6 黒
    (1, 6, 2),  # 7 緑（追加行・CI 通過）
    (7, 2, 2),  # 8 赤（削除行）
    (5, 2, 7),  # 9 紫（マージ・承認済み）
    (3, 1, 4),  # 10 濃い紫
    (2, 4, 7),  # 11 青（リンク・タグ）
    (2, 2, 2),  # 12 背景の格子（インク）。前の濃い緑（いぶしの緑）は灰色にした（docs/決定記録.md 2026-12-17）
    (4, 0, 1),  # 13 濃い赤
    (7, 7, 4),  # 14 文字・UI
    (7, 2, 1),  # 15 警告（デッドライン）
]

GREEN, RED, PURPLE, DPURPLE, YELLOW, GREY, LGREY, WHITE, BLUE, DRED = 7, 8, 9, 10, 2, 3, 5, 4, 11, 13
BG_INK = 12  # 背景の格子の色の番号（石の絵には使わない）
BLACK = 6

NAMES = ['TYPO FIX', 'README', 'LINT FIX', 'BUG FIX', 'TESTS', 'SMALL FEATURE',
         'REFACTOR', 'NEW FEATURE', 'DEPS UPDATE', 'RELEASE CANDIDATE', 'V1.0.0', 'V2.0.0']
# 進化表・NEXT の小さな印（本体の色, 枠の色）
ICON = [(GREY, None), (WHITE, None), (BLACK, LGREY), (LGREY, WHITE), (GREY, LGREY), (WHITE, GREY), (BLACK, WHITE),
        (WHITE, LGREY), (PURPLE, YELLOW), (PURPLE, YELLOW), (PURPLE, WHITE), (PURPLE, YELLOW)]  # 1〜8 は白黒（ソースの画面）

# 3×5 の数字（stones の絵の中に「RC」「1.0」「2.0」を描く。tools/gen_gfx.py の FONT と同じ形）
GLYPH = {
    'R': ['##.', '#.#', '##.', '#.#', '#.#'], 'C': ['.##', '#..', '#..', '#..', '.##'],
    '1': ['.#.', '##.', '.#.', '.#.', '###'], '2': ['##.', '..#', '.#.', '#..', '###'],
    '0': ['###', '#.#', '#.#', '#.#', '###'], '.': ['.', '.', '.', '.', '#'],
    '3': ['##.', '..#', '.#.', '..#', '##.'], '4': ['#.#', '#.#', '###', '..#', '..#'],
    '5': ['###', '#..', '##.', '..#', '##.'], '6': ['.##', '#..', '###', '#.#', '###'],
    '7': ['###', '..#', '.#.', '.#.', '.#.'], '8': ['###', '#.#', '###', '#.#', '###'],
    '9': ['###', '#.#', '###', '..#', '##.'],
}


def text(g, x, y, s, c):
    for ch in s:
        rows = GLYPH[ch]
        for j, r in enumerate(rows):
            for i, v in enumerate(r):
                if v == '#':
                    g[y + j][x + i] = c
        x += len(rows[0]) + 1


def stripes(g, cells, cols, thick=1):
    """差分の行: cells の中を、上から cols の色を thick 行ずつ繰り返して塗る"""
    for (x, y) in cells:
        g[y][x] = cols[(y // thick) % len(cols)]


def check(g, x, y, c=WHITE):
    """承認のチェックマーク（4×3）"""
    for (a, b) in ((3, 0), (2, 1), (0, 1), (1, 2)):
        g[y + b][x + a] = c


def code(d, rows, body=BLACK, frame=LGREY, ink=WHITE, slack=0.7):
    """ソースの画面: body の地に frame の枠、中に ink のコードの行（(字下げ, 長さ) を上から。None は空行）。昔の端末の白黒（作者の頼み）"""
    g = grid(d)
    c = disc(d, slack)
    r = ring(c)
    put(g, c, body)
    put(g, r, frame)
    inner = c - r
    top = min(y for _, y in inner)
    for k, row in enumerate(rows):
        if row is None:  # 空行
            continue
        ind, ln = row
        y = top + k
        xs = sorted(x for x, yy in inner if yy == y)
        if not xs:
            continue
        for x in range(xs[0] + ind, xs[0] + ind + ln):
            if (x, y) in inner:
                g[y][x] = ink
    return g


def stage1():
    g = grid(2)  # typo 修正: 灰色の地に白い 1 行
    g[0] = [WHITE, WHITE]
    g[1] = [GREY, GREY]
    return g


def stage2():
    g = grid(3)  # README 更新: 白い紙に黒い 1 行
    put(g, disc(3, 0.6), WHITE)
    for (x, y) in ((0, 0), (2, 0), (0, 2), (2, 2)):
        g[y][x] = None
    g[1] = [BLACK, BLACK, WHITE]
    return g


def stage3():
    return code(4, [(0, 2)])  # lint 修正: 黒地に白い 1 行


def framed(d, frame, cols, thick=1, slack=0.7, frame2=None):
    g = grid(d)
    c = disc(d, slack)
    r = ring(c)
    inner = c - r
    stripes(g, inner, cols, thick)
    put(g, r, frame)
    if frame2 is not None:  # 内側にもう 1 本の枠
        put(g, ring(inner), frame2)
    return g


def stage4():
    return code(5, [(0, 2), (1, 2)], LGREY, WHITE, BLACK)  # バグ修正: 薄い灰色の地に黒い 2 行


def stage5():
    return code(6, [(0, 3), None, (1, 3)], GREY, LGREY, WHITE)  # テスト追加: 灰色の地に白い 2 行


def stage6():
    return code(8, [(0, 4), None, (1, 3), None, (0, 4)], WHITE, GREY, BLACK)  # 小さな機能追加: 白い紙に黒い 3 行


def author_icon():
    """作者自身のプロフィールのアイコン（自動生成の模様、assets/ref/author_icon.png、docs/台帳.md）を 5×5 の真偽で読む"""
    from PIL import Image
    im = Image.open(os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', 'assets', 'ref',
                                 'author_icon.png')).convert('RGB')
    w = im.width
    m = w / 12  # まわりの余白（模様の 1 マスの半分）
    c = (w - 2 * m) / 5
    bg = im.getpixel((1, 1))
    return [[im.getpixel((int(m + c * (k + 0.5)), int(m + c * (r + 0.5)))) != bg for k in range(5)]
            for r in range(5)]


def text_w(s):
    return sum(len(GLYPH[ch][0]) + 1 for ch in s) - 1


def label(g, s, icon=False, back=6, dy=0, ink=WHITE):
    """石の真ん中に版の数字（icon なら上に作者のアイコン）。読めるように下地を back で塗る"""
    d = len(g)
    w = text_w(s)
    h = 11 if icon else 5
    x0, y0 = (d - w) // 2, (d - h) // 2 + dy
    for y in range(y0 - 1, y0 + h + 1):
        for x in range(x0 - 1, x0 + w + 1):
            if 0 <= x < d and 0 <= y < d and g[y][x] is not None:
                g[y][x] = back
    if icon:
        ix = (d - 5) // 2
        for j, row in enumerate(author_icon()):
            for i, on in enumerate(row):
                g[y0 + j][ix + i] = BLUE if on else WHITE
        y0 += 6
    text(g, x0, y0, s, ink)
    return g


def stage7():
    return label(code(10, [], frame=WHITE), '0.1', back=BLACK)  # リファクタリング: 黒地に白い版の数字


def stage8():
    g = label(code(12, [], WHITE, LGREY), '0.2', back=WHITE, dy=-1, ink=BLACK)  # 新機能: 白い紙に黒い版の数字＋承認のレ点
    check(g, 4, 8, BLACK)  # 承認のレ点（数字の下）
    return g


def stage9():
    g = label(framed(14, PURPLE, [GREEN, RED], frame2=DPURPLE), '0.3', True, DPURPLE)  # 依存関係の大型更新
    check(g, 9, 3, GREEN)  # 承認のレ点（アイコンの右。白い地とまぎれないよう緑）
    return g


def stage10():
    g = label(framed(16, YELLOW, [PURPLE, DPURPLE], frame2=PURPLE), 'RC', True, DPURPLE)  # リリース候補
    for j, r in enumerate(['.###', '#o##', '.###']):  # タグの形（アイコンの右）
        for i, v in enumerate(r):
            if v != '.':
                g[3 + j][10 + i] = YELLOW if v == '#' else DPURPLE
    return g


def release(d, label_s, nodes, branches, node_col):
    """リリース: 紫の丸の中に作者のアイコンと版の数字、まわりに枝分かれの線（コミットの点と、外へ伸びる枝）"""
    g = grid(d)
    rc = d / 2
    r_line = rc - 0.8
    r_body = rc - 2.0
    body = set()
    for y in range(d):
        for x in range(d):
            dx, dy = x + 0.5 - rc, y + 0.5 - rc
            dd = math.hypot(dx, dy)
            if dd <= r_body:
                body.add((x, y))
            elif abs(dd - r_line) <= 0.55:
                g[y][x] = LGREY
    put(g, body, PURPLE)
    put(g, ring(body), DPURPLE)
    for k in range(nodes):  # コミットの点
        a = 2 * math.pi * k / nodes - math.pi / 2
        x, y = int(rc + r_line * math.cos(a)), int(rc + r_line * math.sin(a))
        g[y][x] = node_col
    for a_deg in branches:  # 枝: 線から外へ斜めに伸びて、先に点
        a = math.radians(a_deg)
        for t in (0.6, 1.1):
            rr = r_line + t
            x = int(rc + rr * math.cos(a) + 0.5 * math.cos(a + 0.9))
            y = int(rc + rr * math.sin(a) + 0.5 * math.sin(a + 0.9))
            if 0 <= x < d and 0 <= y < d:
                g[y][x] = LGREY if t < 1 else node_col
    return label(g, label_s, True, PURPLE)


def stage11():
    return release(18, '1.0', 8, (-30, 150), BLUE)  # v1.0.0 リリース


def stage12():
    return release(20, '2.0', 12, (-60, 0, 60, 120, 180, 240), YELLOW)  # v2.0.0 メジャーリリース（作者の決定）


STAGES = [stage1, stage2, stage3, stage4, stage5, stage6, stage7, stage8, stage9, stage10, stage11, stage12]


def art(stage):
    g = STAGES[stage]()
    assert len(g) == DIAM[stage], stage
    return g


TARN_LEVELS = 4
# stale の色の置き換え: 1 = 枠だけ灰色、2 = 中の色もくすむ、3 = 全部が暗い灰色と黒
DULL = {GREEN: GREY, RED: DRED, PURPLE: DPURPLE, WHITE: LGREY, YELLOW: GREY, BLUE: GREY, LGREY: GREY}
FRAMES = (YELLOW, GREEN, PURPLE, DPURPLE)


def has_tarnish(stage):
    return True


def tarnish(stage, g, level):
    """stale の見た目。level 0 = そのまま、1 = 枠が灰色（市松）、2 = 枠が灰色で中もくすむ、3 = 暗い灰色と黒"""
    d = len(g)
    edge = ring({(x, y) for y in range(d) for x in range(d) if g[y][x] is not None})
    out = []
    for y, row in enumerate(g):
        r = []
        for x, c in enumerate(row):
            if c is not None:
                if level == 1 and (x, y) in edge and (x + y) & 1:
                    c = GREY
                elif level == 2:
                    c = GREY if (x, y) in edge else DULL.get(c, c)
                elif level == 3:
                    c = GREY if (x, y) in edge or (x + y) % 3 == 0 else 6
            r.append(c)
        out.append(r)
    return out


N = None
# 金槌の代わり: revert（戻る矢印）。6×6
REVERT = [
    [N, RED, N, N, N, N],
    [RED, RED, RED, RED, RED, N],
    [N, RED, N, N, N, RED],
    [N, N, N, N, N, RED],
    [N, WHITE, WHITE, WHITE, RED, N],
    [N, N, N, N, N, N],
]
# るつぼの代わり: 一括クローズ（閉じた PR の印を重ねたもの）。6×6
X = WHITE
CLOSE_ALL = [
    [DRED, DRED, DRED, DRED, DRED, N],
    [DRED, X, RED, RED, RED, X],
    [DRED, RED, X, RED, X, RED],
    [DRED, RED, RED, X, RED, RED],
    [DRED, RED, X, RED, X, RED],
    [N, X, RED, RED, RED, X],
]
# 賢者の石の代わり: squash merge（3 本の枝が 1 本にまとまる印）。6×6
SQUASH = [
    [PURPLE, N, PURPLE, N, PURPLE, N],
    [PURPLE, N, PURPLE, N, PURPLE, N],
    [N, PURPLE, PURPLE, PURPLE, N, N],
    [N, N, PURPLE, N, N, N],
    [N, WHITE, WHITE, WHITE, N, N],
    [N, WHITE, WHITE, WHITE, N, N],
]
# ふるいの代わり: 小さい PR の片付け（じょうごの印）。6×6
CLEANUP = [
    [BLUE, BLUE, BLUE, BLUE, BLUE, BLUE],
    [BLUE, WHITE, WHITE, WHITE, WHITE, BLUE],
    [N, BLUE, WHITE, WHITE, BLUE, N],
    [N, N, BLUE, BLUE, N, N],
    [N, N, BLUE, BLUE, N, N],
    [N, N, BLUE, N, N, N],
]
# 竜の笛の代わり: 版を 1 つ上げる（上向きの二重の矢）。6×6
BUMP = [
    [N, N, GREEN, GREEN, N, N],
    [N, GREEN, GREEN, GREEN, GREEN, N],
    [GREEN, GREEN, N, N, GREEN, GREEN],
    [N, N, WHITE, WHITE, N, N],
    [N, WHITE, WHITE, WHITE, WHITE, N],
    [WHITE, WHITE, N, N, WHITE, WHITE],
]

# 合体のエフェクト（スプライト 16×16 を 2 コマ）: 2 本の線が 1 本に合わさる印（紫）
SPARK = [
    "................",
    "..##........##..",
    "..##........##..",
    "...#........#...",
    "....#......#....",
    ".....#....#.....",
    "......#..#......",
    ".......##.......",
    ".......##.......",
    ".......##.......",
    ".......##.......",
    "......####......",
    "......####......",
    "................",
    "................",
    "................",
]
SPARK2 = [
    "................",
    "................",
    "................",
    "....#......#....",
    ".....#....#.....",
    "......#..#......",
    ".......##.......",
    ".......##.......",
    "......####......",
    "................",
    "................",
    "................",
    "................",
    "................",
    "................",
    "................",
]


def rgb8(i):
    r, g, b = PALETTE[i]
    return (r * 255 // 7, g * 255 // 7, b * 255 // 7)


def preview(path, scale=8):
    from PIL import Image
    w = sum(DIAM) + len(DIAM) + 1 + 21
    h = 21 * 4 + 1
    im = Image.new('RGB', (w * scale, h * scale), rgb8(0))
    px = im.load()

    def blit(g, x0, y0):
        for y, row in enumerate(g):
            for x, c in enumerate(row):
                if c is None:
                    continue
                for yy in range(scale):
                    for xx in range(scale):
                        px[(x0 + x) * scale + xx, (y0 + y) * scale + yy] = rgb8(c)
    x0 = 1
    for s in range(len(DIAM)):
        for v in range(TARN_LEVELS):
            blit(tarnish(s, art(s), v), x0, 1 + v * 21)
        x0 += DIAM[s] + 1
    blit(REVERT, x0, 1)
    blit(CLOSE_ALL, x0 + 7, 1)
    blit(SQUASH, x0 + 14, 1)
    blit(CLEANUP, x0 + 21, 1)
    blit(BUMP, x0 + 28, 1)
    im.save(path)


if __name__ == '__main__':
    import sys
    preview(sys.argv[1] if len(sys.argv) > 1 else 'build/theme_pr.png')
