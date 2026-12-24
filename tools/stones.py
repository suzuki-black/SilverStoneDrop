#!/usr/bin/env python3
"""石の絵（12段階）とパレットの定義。指示書 7章（12 段階・得点 2^(n-1) は docs/決定記録.md 2026-12-06）。

各段階の絵は d×d ブロックの2次元配列（None = 透明、数字 = パレット番号）。
gen_data.py がこれを描画用のデータ（マスク＋色、偶数・奇数の位置の2通り）に変える。
preview() で拡大した PNG を作って見た目を確かめる。
"""
import math

# 指示書 7.2。RGB 各 3 ビット（0〜7）。実機の画面を見て調整する前提の仮の値
PALETTE = [
    (0, 0, 2),  # 0 背景（濃い紺）
    (4, 2, 1),  # 1 箱の壁（茶）
    (6, 6, 6),  # 2 シルバー（明）
    (3, 3, 4),  # 3 シルバー（いぶし）
    (7, 7, 7),  # 4 白（ジルコニア）
    (1, 1, 3),  # 5 背景の格子（インク）。前の薄い水色（水晶）は 11 にまとめた（docs/決定記録.md 2026-12-17）
    (0, 0, 0),  # 6 黒（オニキス）
    (5, 4, 1),  # 7 黄土色（タイガーアイ）
    (5, 0, 1),  # 8 深い赤（ガーネット、スカルの目）
    (4, 1, 5),  # 9 紫（アメジスト）
    (1, 1, 6),  # 10 濃い青（ラピスラズリ）
    (5, 6, 7),  # 11 青白（ムーンストーン）
    (1, 5, 5),  # 12 青緑（ターコイズ）
    (7, 4, 5),  # 13 ピンク（オパール）
    (7, 7, 2),  # 14 文字・UI（黄色）
    (7, 2, 1),  # 15 デッドライン・警告
]

# 指示書 7.1 を変えた（docs/決定記録.md 2026-12-06）: 12 段階目にドラゴンを足し、10〜11 段階目を詰めた。
# 直径は 20 まで（2 つの半径の和が 1/8 ブロックで 160 を超えると、物理の √ の表に入らない）。
# 得点はその段階の石ができたときの点で、2^(n-1)
DIAM = [2, 3, 4, 5, 6, 8, 10, 12, 14, 16, 18, 20]
SCORE = [1 << n for n in range(12)]
NAMES = ['CZ', 'QUARTZ', 'ONYX', 'TIGER EYE', 'GARNET', 'AMETHYST',
         'LAPIS', 'MOONSTONE', 'TURQUOISE', 'OPAL', 'SKULL', 'DRAGON']
# 進化表・NEXT の小さな印（本体の色, 枠の色）
ICON = [(4, None), (11, None), (6, 2), (7, 2), (8, 3), (9, 3), (10, 3), (11, 3), (12, 2), (13, 2), (2, 8), (11, 2)]

S, O = 2, 3  # シルバー（明・いぶし）


def disc(d, slack=0.0):
    """直径 d の円に入るブロックの集合。ブロックの中心で判定する"""
    r = d / 2
    cells = set()
    for y in range(d):
        for x in range(d):
            dx, dy = x + 0.5 - r, y + 0.5 - r
            if dx * dx + dy * dy <= r * r + slack:
                cells.add((x, y))
    return cells


def ring(cells):
    """円の外周（上下左右のどれかが円の外）"""
    out = set()
    for (x, y) in cells:
        for (ax, ay) in ((x - 1, y), (x + 1, y), (x, y - 1), (x, y + 1)):
            if (ax, ay) not in cells:
                out.add((x, y))
                break
    return out


def grid(d):
    return [[None] * d for _ in range(d)]


def put(g, cells, c):
    for (x, y) in cells:
        g[y][x] = c


def stage1():
    g = grid(2)
    put(g, disc(2, 1), 4)
    g[0][0] = 5
    return g


def stage2():
    g = grid(3)
    put(g, disc(3, 0.6), 5)
    g[0][1] = 4
    g[1][0] = 4
    g[0][0] = None
    g[0][2] = None
    g[2][0] = None
    g[2][2] = None
    return g


def stage3():
    # オニキス・シンプル爪留め: 黒い石の四隅に爪
    g = grid(4)
    c = disc(4, 1.0)
    put(g, c, 6)
    for (x, y) in ((0, 0), (3, 0), (0, 3), (3, 3)):
        g[y][x] = S
    g[1][1] = O  # 黒の照り（いぶし色で鈍く光る）
    return g


def stage4():
    # タイガーアイ・フクリン留め: 明るい銀の縁で全周を包む
    g = grid(5)
    c = disc(5, 0.7)
    put(g, c, 7)
    put(g, ring(c), S)
    g[2][1] = 14  # 光の帯（キャッツアイ）
    g[2][2] = 14
    g[2][3] = 7
    return g


def stage5():
    # ガーネット・いぶし銀チャーム
    g = grid(6)
    c = disc(6, 0.8)
    put(g, c, 8)
    put(g, ring(c), O)
    g[0][2] = S  # 吊り輪
    g[0][3] = S
    g[2][2] = 13
    g[2][3] = 4
    return g


def stage6():
    # アメジスト・唐草彫り: いぶしの2重の枠に明るい点で唐草
    g = grid(8)
    c = disc(8, 0.5)
    put(g, c, 9)
    r1 = ring(c)
    put(g, r1, O)
    for (x, y) in r1:
        if (x + y) % 3 == 0:
            g[y][x] = S
    g[2][3] = 13
    g[3][2] = 4
    return g


def stage7():
    # ラピスラズリ・銀の羽根
    d = 10
    g = grid(d)
    c = disc(d, 0.5)
    put(g, c, 10)
    put(g, ring(c), O)
    # 羽根: 左下から右上への軸と羽枝
    for i in range(2, 8):
        g[9 - i][i] = S
    for i in range(3, 8):
        g[9 - i][i - 1] = O if i % 2 else S
        g[10 - i][i] = O
    g[5][2] = 14  # 金の点（ラピスのパイライト）
    g[2][4] = 14
    return g


def stage8():
    # ムーンストーン・ゴシック枠: 十字の飾りが上下左右に突き出す
    d = 12
    g = grid(d)
    c = disc(d, 0.0)
    put(g, c, 11)
    put(g, ring(c), O)
    inner = disc(d, -8.0)
    for (x, y) in c - inner:
        if g[y][x] is None:
            g[y][x] = O
    for (x, y) in ((5, 0), (6, 0), (5, 11), (6, 11), (0, 5), (0, 6), (11, 5), (11, 6)):
        g[y][x] = S
    for (x, y) in ((5, 1), (6, 1), (5, 10), (6, 10), (1, 5), (1, 6), (10, 5), (10, 6)):
        g[y][x] = S
    # 青い光（シラー）と白い照り
    for (x, y) in ((4, 4), (5, 4), (4, 5), (7, 7), (6, 7)):
        g[y][x] = 5
    g[3][4] = 4
    g[4][3] = 4
    return g


def stage9():
    # ターコイズ・コンチョ: 明るい銀の皿に、いぶしの縁取りとホタテ形の刻み
    d = 14
    g = grid(d)
    c = disc(d, 0.5)
    put(g, c, S)
    r1 = ring(c)
    put(g, r1, O)
    for (x, y) in r1:
        a = math.atan2(y + 0.5 - 7, x + 0.5 - 7)
        if int((a + math.pi) / (2 * math.pi) * 16) % 2 == 0:
            g[y][x] = S
    stone = disc(d, -24.0)
    off = 0
    for (x, y) in stone:
        g[y][x] = 12
    # 母岩の筋
    for (x, y) in ((5, 6), (6, 6), (7, 7), (8, 7), (6, 9), (5, 8)):
        if (x, y) in stone:
            g[y][x] = O
    g[4][5] = 5
    # 石の周りに小さな粒（いぶし）
    for (x, y) in ring(disc(d, -12.0)):
        if (x + y) % 2 == 0 and (x, y) not in stone:
            g[y][x] = O
    return g


def stage10():
    # オパール・クラウン: 遊色のまだら＋上に明るい銀の王冠
    d = 16
    g = grid(d)
    # 石（下寄りの円）
    c = set()
    for y in range(d):
        for x in range(d):
            dx, dy = x + 0.5 - 8.0, y + 0.5 - 9.6
            if dx * dx + dy * dy <= 6.2 * 6.2:
                c.add((x, y))
    rng = 12345
    cols = [13, 11, 12, 13, 11, 5]
    for (x, y) in sorted(c):
        rng = (rng * 1103515245 + 12345) & 0x7FFFFFFF
        g[y][x] = cols[(rng >> 16) % len(cols)]
    # まだらを大きめの塊にする（2×2単位でそろえる）
    for (x, y) in sorted(c):
        bx, by = x & ~1, y & ~1
        if (bx, by) in c:
            g[y][x] = g[by][bx]
    put(g, ring(c), S)
    # 王冠（上部。石の縁に載せる）
    crown = [
        ".......SS.......",
        "..S...SSSS...S..",
        "..SS..S88S..SS..",
        "..SSS.SSSS.SSS..",
        "..SSSSSSSSSSSS..",
        "..OS8SSSSSS8SO..",
        "..OOOOOOOOOOOO..",
    ]
    for y, row in enumerate(crown):
        for x, ch in enumerate(row):
            if ch in 'SO8':
                g[y][x] = {'S': S, 'O': O, '8': 8}[ch]
    g[9][4] = 4
    g[10][3] = 4
    return g


def stage11():
    # 宝石入りシルバースカル（実在の製品の意匠に寄せない、素朴な形）。20 の絵の外側の空き 1 列・1 行を落として 18 にした
    rows = [r[1:19] for r in [
        ".......SSSSSS.......",
        ".....SSSSSSSSSS.....",
        "....SSSSSSSSSSSS....",
        "...SSSSSSSSSSSSSS...",
        "..SSSSSSSSSSSSSSSS..",
        "..SSSSSOSSSSSOSSSS..",
        "..SSSSSSSSSSSSSSSS..",
        "..SSOOOOSSSSOOOOSS..",
        "..SOO88OOSSOO88OOS..",
        "..SO8848OSSO8848OS..",
        "..SOO88OOSSOO88OOS..",
        "...SOOOOSSSSOOOOS...",
        "...SSSSSSOOSSSSSS...",
        "....SSSSOOOOSSSS....",
        ".....SSSSSSSSSS.....",
        ".....SOSOSOSOSS.....",
        "......SOSOSOSS......",
        ".......SSSSSS.......",
        "....................",
    ][1:19]]
    g = grid(18)
    m = {'S': S, 'O': O, '8': 8, '4': 4}
    for y, row in enumerate(rows):
        for x, ch in enumerate(row):
            if ch in m:
                g[y][x] = m[ch]
    return g


def stage12():
    # シルバーのドラゴン: 銀の体が輪になって自分の尾をくわえ（ウロボロス）、真ん中に真珠（青白）を抱く。
    #   外側に背のうろこ、内側はいぶしの腹。頭は右上で左を向き、赤い目と角
    d = 20
    g = grid(d)
    for y in range(d):
        for x in range(d):
            dx, dy = x + 0.5 - 10, y + 0.5 - 10
            r = math.hypot(dx, dy)
            a = math.degrees(math.atan2(dy, dx))  # 右 = 0、下 = 90、上 = −90
            if r <= 4.4:
                g[y][x] = 11                      # 真珠
            elif 5.4 <= r <= 9.4 and not (-125 <= a <= -62):  # 体（上は頭と尾のすき間）
                k = int((a + 180) / 15)
                if r >= 8.4:
                    g[y][x] = O if k % 2 else S   # 背のうろこ
                elif r <= 6.4:
                    g[y][x] = O                   # 腹（いぶし）
                else:
                    g[y][x] = S
    for (x, y) in ((8, 7), (7, 8), (8, 8)):       # 真珠の照り
        g[y][x] = 4
    for (x, y) in ((12, 13), (13, 12), (11, 13), (13, 11)):  # 真珠の陰
        g[y][x] = 5
    head = [                                       # 左を向いた頭（x = 8〜17、y = 0〜7）
        "......O.O.",
        ".....OSOSO",
        "..SSSSSSSS",
        ".SSSSS8SSS",
        "SS.4SSSSSO",
        "...4SSSSO.",
        "..OOSSSO..",
        "....OSS...",
    ]
    for y, row in enumerate(head):
        for x, ch in enumerate(row):
            if ch in 'SO84':
                g[y][x + 8] = {'S': S, 'O': O, '8': 8, '4': 4}[ch]
    for (x, y, c) in ((6, 3, S), (7, 4, S), (5, 2, S), (4, 1, O), (6, 2, O)):  # 尾の先を口へ
        g[y][x] = c
    return g


STAGES = [stage1, stage2, stage3, stage4, stage5, stage6, stage7, stage8, stage9, stage10, stage11, stage12]


BG_INK = 5  # 背景の格子の色の番号（石の絵には使わない）


def art(stage):
    """stage: 0〜11。絵の中の 5（前の薄い水色）は 11（青白）にする。5 は背景の格子に空けた"""
    g = STAGES[stage]()
    assert len(g) == DIAM[stage], stage
    return [[11 if c == BG_INK else c for c in row] for row in g]


TARN_LEVELS = 4  # いぶしの見た目の段階（docs/決定記録.md 2026-12-05）


def tarnish(stage, g, level=2):
    """いぶし（硫化）の見た目。level 0 = 明るい銀、1 = うすいいぶし（市松に混ぜる）、
    2 = いぶし銀、3 = 真っ黒。スカルは陰影もいぶしの色なので、2 で陰影を黒、3 で全部黒にする"""
    out = []
    for y, row in enumerate(g):
        r = []
        for x, c in enumerate(row):
            if level == 1 and c == S and (x + y) & 1:
                c = O
            elif level == 2:
                if c == S:
                    c = O
                elif c == O and stage == 10:
                    c = 6
            elif level == 3 and c in (S, O):
                c = 6
            r.append(c)
        out.append(r)
    return out


# 金槌（指示書には無い。docs/決定記録.md 2026-12-05 の B）。6×6、None は透明
HAMMER = [  # 柄が上、頭が下（下へ振り下ろす向き）
    [None, None, 1, 1, None, None],
    [None, None, 1, 1, None, None],
    [None, None, 1, 1, None, None],
    [None, O, O, O, O, None],
    [O, S, S, S, S, O],
    [None, S, S, S, S, None],
]

# るつぼ（指示書には無い。docs/決定記録.md 2026-12-06）。6×6。溶けた銀（白・黄）が赤く光る、茶色の壺
CRUCIBLE = [
    [1, 1, 1, 1, 1, 1],
    [1, 14, 4, 4, 14, 1],
    [1, 15, 14, 14, 15, 1],
    [None, 1, 15, 15, 1, None],
    [None, 1, 1, 1, 1, None],
    [None, None, 1, 1, None, None],
]

# 賢者の石（指示書には無い。docs/決定記録.md 2026-12-18）。6×6。
# 青緑に光る十字の星。先は黄、真ん中に白い光。るつぼ（赤・黄の壺）と形も色も分けた（2026-12-19、作者の指摘）
PHILO = [
    [None, None, 14, 14, None, None],
    [None, None, 12, 12, None, None],
    [14, 12, 4, 11, 12, 14],
    [14, 12, 11, 12, 12, 14],
    [None, None, 12, 12, None, None],
    [None, None, 14, 14, None, None],
]

# ふるい（EASY だけ。docs/決定記録.md 2026-12-23）。6×6。平たい銀の輪に網、下にこぼれる小石
SIEVE = [
    [2, 2, 2, 2, 2, 2],
    [2, 11, 3, 11, 3, 2],
    [2, 2, 2, 2, 2, 2],
    [None, None, None, None, None, None],
    [7, None, 7, None, 7, None],
    [None, 7, None, 7, None, 7],
]

# 竜の笛（EASY だけ。docs/決定記録.md 2026-12-23）。6×6。穴の開いた桃色の斜めの笛と、白い音の粒
FLUTE = [
    [4, None, None, None, 13, 13],
    [4, 4, None, 13, 6, 13],
    [None, None, 13, 6, 13, None],
    [None, 13, 6, 13, None, 4],
    [13, 6, 13, None, 4, 4],
    [13, 13, None, None, None, None],
]


def has_tarnish(stage):
    return any(c == S for row in art(stage) for c in row)


def rgb8(i):
    r, g, b = PALETTE[i]
    return (r * 255 // 7, g * 255 // 7, b * 255 // 7)


def preview(path, scale=8):
    from PIL import Image
    w = sum(DIAM) + len(DIAM) + 1
    h = 20 * 2 + 3
    im = Image.new('RGB', (w * scale, h * scale), rgb8(0))
    px = im.load()
    x0 = 1
    for s in range(len(DIAM)):
        for v, g in enumerate((art(s), tarnish(s, art(s)))):
            for y, row in enumerate(g):
                for x, c in enumerate(row):
                    if c is None:
                        continue
                    for yy in range(scale):
                        for xx in range(scale):
                            px[(x0 + x) * scale + xx, (1 + v * 21 + y) * scale + yy] = rgb8(c)
        x0 += DIAM[s] + 1
    im.save(path)


if __name__ == '__main__':
    import sys
    preview(sys.argv[1] if len(sys.argv) > 1 else 'build/stones.png')
