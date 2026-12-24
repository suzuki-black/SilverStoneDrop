#!/usr/bin/env python3
"""石の絵・パレット・ブロック文字を、アセンブラのデータにする。

  gen_gfx.py game  out.s   ゲーム用（演出のスプライト）
  gen_gfx.py res   out.s   常駐部用（パレット・ブロック文字・小さな印・石と金槌の絵）
  石の絵は 12段階 × いぶし 4段階 × 偶数/奇数の位置。ゲームとタイトルで共有する

石の描画データ（1つの絵、render の bb_stone が読む）:
  ncols
  列ごとに: row0, n, (and, or) × n
  直径 10 以上の絵は詰めた形（ncols の最上位ビットが 1）で、列ごとに:
    row0, n, (and, or) × n, m, or × m, k, (and, or) × k
  （真ん中の m 行は 2 ブロックとも石で埋まっているので or だけ。描くのは常駐部の _stone_col）
  1列 = VRAM の 1 バイト = 横 2 ブロック。偶数の位置（parity 0）では列 k がブロック 2k, 2k+1、
  奇数の位置（parity 1）では 2k-1, 2k を受け持つ。左のブロックが上位 4 ビット。
  書き込みは new = (old & and) | or。
"""
import os
import re
import sys

import gen_music
import stones


PACK_D = 10   # 直径がこれ以上の絵は詰めた形にする（小さい石は呼び出しの手間のほうが重いので詰めない）


def encode(g, parity):
    d = len(g)
    ncols = (d + parity + 1) // 2
    packed = d >= PACK_D
    out = [ncols | (0x80 if packed else 0)]
    for k in range(ncols):
        bl = 2 * k - parity      # 上位4ビットのブロック
        br = bl + 1              # 下位4ビットのブロック
        rows = []
        for y in range(d):
            andm, orm = 0xFF, 0
            for (b, sh) in ((bl, 4), (br, 0)):
                if 0 <= b < d and g[y][b] is not None:
                    andm &= ~(0x0F << sh) & 0xFF
                    orm |= g[y][b] << sh
            rows.append((andm, orm))
        ys = [y for y, (a, o) in enumerate(rows) if a != 0xFF]
        if not ys:
            out += [0, 0, 0, 0] if packed else [0, 0]
            continue
        if not packed:
            out += [ys[0], ys[-1] - ys[0] + 1]
            for y in range(ys[0], ys[-1] + 1):
                out += list(rows[y])
            continue
        seg = rows[ys[0]:ys[-1] + 1]
        # 2 ブロックとも石で埋まった行がいちばん長く続くところを、マスク無しの 1 バイトにする
        i0 = i1 = 0
        i = 0
        while i < len(seg):
            j = i
            while j < len(seg) and seg[j][0] == 0:
                j += 1
            if j - i > i1 - i0:
                i0, i1 = i, j
            i = j + 1
        out.append(ys[0])
        out.append(i0)
        for r in seg[:i0]:
            out += list(r)
        out.append(i1 - i0)
        out += [o for a, o in seg[i0:i1]]
        out.append(len(seg) - i1)
        for r in seg[i1:]:
            out += list(r)
    return out


STAR = [
    "................",
    "................",
    ".......#........",
    ".......#........",
    "......###.......",
    "......###.......",
    ".....#####......",
    "..###########...",
    ".....#####......",
    "......###.......",
    "......###.......",
    ".......#........",
    ".......#........",
    "................",
    "................",
    "................",
]
STAR2 = [
    "................",
    "................",
    "................",
    "................",
    "................",
    ".......#........",
    ".......#........",
    ".....#####......",
    ".......#........",
    ".......#........",
    "................",
    "................",
    "................",
    "................",
    "................",
    "................",
]
WARN = [
    ".......##.......",
    "......####......",
    "......#..#......",
    ".....##..##.....",
    ".....#.##.#.....",
    "....##.##.##....",
    "....#..##..#....",
    "...##..##..##...",
    "...#...##...#...",
    "..##...##...##..",
    "..#..........#..",
    ".##....##....##.",
    ".#.....##.....#.",
    "################",
    "################",
    "................",
]
# スプライトの絵（16×16、番号 0 から）: 0 キラキラ大、1 キラキラ小、2 警告
SPRITES = [STAR, STAR2, WARN]


def sprite16(rows):
    """16×16 のスプライト（モード1）: 左 8 ドットの 16 行、右 8 ドットの 16 行"""
    out = []
    for half in range(2):
        for r in rows:
            b = 0
            for i in range(8):
                if r[half * 8 + i] == '#':
                    b |= 0x80 >> i
            out.append(b)
    return out


def db(lines, data):
    for i in range(0, len(data), 16):
        lines.append('\t.db\t' + ', '.join('0x%02X' % b for b in data[i:i + 16]))


def gen_sprites(out):
    lines = ['; tools/gen_gfx.py が生成。手で編集しない', '\t.module\tgfx_game', '\t.area\t_CODE']
    lines.append('_spr_pats::')  # 0: デッドラインの警告。合体のエフェクト（2 コマ）はテーマの塊（_theme_spk）
    db(lines, sprite16(WARN))
    open(out, 'w').write('\n'.join(lines) + '\n')


# 3×5 のブロック文字（タイトル・パネル・ゲームオーバーで使う）
FONT = {
    'A': ['.#.', '#.#', '###', '#.#', '#.#'], 'B': ['##.', '#.#', '##.', '#.#', '##.'],
    'C': ['.##', '#..', '#..', '#..', '.##'], 'D': ['##.', '#.#', '#.#', '#.#', '##.'],
    'E': ['###', '#..', '##.', '#..', '###'], 'F': ['###', '#..', '##.', '#..', '#..'],
    'G': ['.##', '#..', '#.#', '#.#', '.##'], 'H': ['#.#', '#.#', '###', '#.#', '#.#'],
    'I': ['###', '.#.', '.#.', '.#.', '###'], 'J': ['..#', '..#', '..#', '#.#', '.#.'],
    'K': ['#.#', '#.#', '##.', '#.#', '#.#'], 'L': ['#..', '#..', '#..', '#..', '###'],
    'M': ['#.#', '###', '###', '#.#', '#.#'], 'N': ['##.', '#.#', '#.#', '#.#', '#.#'],
    'O': ['.#.', '#.#', '#.#', '#.#', '.#.'], 'P': ['##.', '#.#', '##.', '#..', '#..'],
    'Q': ['.#.', '#.#', '#.#', '##.', '.##'], 'R': ['##.', '#.#', '##.', '#.#', '#.#'],
    'S': ['.##', '#..', '.#.', '..#', '##.'], 'T': ['###', '.#.', '.#.', '.#.', '.#.'],
    'U': ['#.#', '#.#', '#.#', '#.#', '###'], 'V': ['#.#', '#.#', '#.#', '#.#', '.#.'],
    'W': ['#.#', '#.#', '###', '###', '#.#'], 'X': ['#.#', '#.#', '.#.', '#.#', '#.#'],
    'Y': ['#.#', '#.#', '.#.', '.#.', '.#.'], 'Z': ['###', '..#', '.#.', '#..', '###'],
    '0': ['###', '#.#', '#.#', '#.#', '###'], '1': ['.#.', '##.', '.#.', '.#.', '###'],
    '2': ['##.', '..#', '.#.', '#..', '###'], '3': ['##.', '..#', '.#.', '..#', '##.'],
    '4': ['#.#', '#.#', '###', '..#', '..#'], '5': ['###', '#..', '##.', '..#', '##.'],
    '6': ['.##', '#..', '###', '#.#', '###'], '7': ['###', '..#', '.#.', '.#.', '.#.'],
    '8': ['###', '#.#', '###', '#.#', '###'], '9': ['###', '#.#', '###', '..#', '##.'],
    '+': ['...', '.#.', '###', '.#.', '...'], '-': ['...', '...', '###', '...', '...'],
    '!': ['.#.', '.#.', '.#.', '...', '.#.'], '.': ['...', '...', '...', '...', '.#.'],
    ':': ['...', '.#.', '...', '.#.', '...'], ' ': ['...'] * 5,
    '<': ['..#', '.#.', '#..', '.#.', '..#'], '>': ['#..', '.#.', '..#', '.#.', '#..'],
    '/': ['..#', '..#', '.#.', '#..', '#..'],
}


# 帯（SCREEN 1）の文字。太い縦線の、ずんぐりした形（作者の頼み 2026-12-05）。
# 既存のフォントの写しではなく、ここで描いたもの。書いていない文字は BIOS のフォントのまま。
BANDFONT = {
    '<': ['....##', '...##.', '..##..', '.##...', '..##..', '...##.', '....##'],
    '>': ['##....', '.##...', '..##..', '...##.', '..##..', '.##...', '##....'],
'A': ['..##..', '.####.', '##..##', '##..##', '######', '##..##', '##..##'],
'B': ['#####.', '##..##', '##..##', '#####.', '##..##', '##..##', '#####.'],
'C': ['.####.', '##..##', '##....', '##....', '##....', '##..##', '.####.'],
'D': ['####..', '##.##.', '##..##', '##..##', '##..##', '##.##.', '####..'],
'E': ['######', '##....', '##....', '#####.', '##....', '##....', '######'],
'F': ['######', '##....', '##....', '#####.', '##....', '##....', '##....'],
'G': ['.####.', '##..##', '##....', '##.###', '##..##', '##..##', '.#####'],
'H': ['##..##', '##..##', '##..##', '######', '##..##', '##..##', '##..##'],
'I': ['.####.', '..##..', '..##..', '..##..', '..##..', '..##..', '.####.'],
'J': ['....##', '....##', '....##', '....##', '##..##', '##..##', '.####.'],
'K': ['##..##', '##.##.', '####..', '###...', '####..', '##.##.', '##..##'],
'L': ['##....', '##....', '##....', '##....', '##....', '##....', '######'],
'M': ['##...##', '###.###', '#######', '##.#.##', '##...##', '##...##', '##...##'],
'N': ['##..##', '###.##', '######', '######', '##.###', '##..##', '##..##'],
'O': ['.####.', '##..##', '##..##', '##..##', '##..##', '##..##', '.####.'],
'P': ['#####.', '##..##', '##..##', '#####.', '##....', '##....', '##....'],
'Q': ['.####.', '##..##', '##..##', '##..##', '##.###', '##.##.', '.##.##'],
'R': ['#####.', '##..##', '##..##', '#####.', '####..', '##.##.', '##..##'],
'S': ['.####.', '##..##', '##....', '.####.', '....##', '##..##', '.####.'],
'T': ['######', '..##..', '..##..', '..##..', '..##..', '..##..', '..##..'],
'U': ['##..##', '##..##', '##..##', '##..##', '##..##', '##..##', '.####.'],
'V': ['##..##', '##..##', '##..##', '##..##', '##..##', '.####.', '..##..'],
'W': ['##...##', '##...##', '##...##', '##.#.##', '#######', '###.###', '##...##'],
'X': ['##..##', '##..##', '.####.', '..##..', '.####.', '##..##', '##..##'],
'Y': ['##..##', '##..##', '##..##', '.####.', '..##..', '..##..', '..##..'],
'Z': ['######', '....##', '...##.', '..##..', '.##...', '##....', '######'],
'0': ['.####.', '##..##', '##.###', '######', '###.##', '##..##', '.####.'],
'1': ['..##..', '.###..', '..##..', '..##..', '..##..', '..##..', '.####.'],
'2': ['.####.', '##..##', '....##', '...##.', '..##..', '.##...', '######'],
'3': ['######', '...##.', '..##..', '...##.', '....##', '##..##', '.####.'],
'4': ['...##.', '..###.', '.####.', '##.##.', '######', '...##.', '...##.'],
'5': ['######', '##....', '#####.', '....##', '....##', '##..##', '.####.'],
'6': ['..###.', '.##...', '##....', '#####.', '##..##', '##..##', '.####.'],
'7': ['######', '....##', '...##.', '..##..', '.##...', '.##...', '.##...'],
'8': ['.####.', '##..##', '##..##', '.####.', '##..##', '##..##', '.####.'],
'9': ['.####.', '##..##', '##..##', '.#####', '....##', '...##.', '.###..'],
'!': ['..##..', '..##..', '..##..', '..##..', '..##..', '......', '..##..'],
'-': ['......', '......', '......', '.####.', '......', '......', '......'],
'.': ['......', '......', '......', '......', '......', '..##..', '..##..'],
':': ['......', '..##..', '..##..', '......', '..##..', '..##..', '......'],
'+': ['......', '..##..', '..##..', '######', '..##..', '..##..', '......'],
# ©（タイトルの著作権表示。文字コード 0x7F に置く。BIOS のフォントに無いので描いた。0x00〜0x1F は色を地の色にしたので使わない）
'\x7f': ['.####.', '#....#', '#.##.#', '#.#..#', '#.##.#', '#....#', '.####.'],
}


def bandfont_bytes():
    """(文字コード, 8 バイト) の並び。0 で終わり"""
    out = []
    for ch in sorted(BANDFONT):
        rows = BANDFONT[ch]
        assert len(rows) == 7, ch
        out.append(ord(ch))
        for r in rows + ['']:
            out.append(sum(0x80 >> i for i, c in enumerate(r) if c == '#'))
    out.append(0)
    return out


def font_bytes(ch):
    """1文字 5 バイト。各行の下位 3 ビット（bit2 = 左）"""
    rows = FONT[ch]
    return [sum(1 << (2 - i) for i, c in enumerate(r) if c == '#') for r in rows]


def gen_res(out):
    """常駐部に置く、テーマに関係しないデータ。テーマごとのもの（パレット・石の絵・効果音など）は gen_themes"""
    lines = ['; tools/gen_gfx.py が生成。手で編集しない', '\t.module\tgfx_res', '\t.area\t_CODE']
    # ブロック文字: ASCII 0x20〜0x5F の 64 文字 × 5 バイト
    data = []
    for c in range(0x20, 0x60):
        ch = chr(c)
        data += font_bytes(ch) if ch in FONT else [0] * 5
    lines.append('_bfont::')
    db(lines, data)
    lines.append('_stone_diam::')
    db(lines, stones.DIAM)
    lines.append('_stone_score::')  # u16（2^(n-1)）
    for v in stones.SCORE:
        lines.append('\t.dw\t%d' % v)
    lines.append('_band_font::')
    db(lines, bandfont_bytes())
    open(out, 'w').write('\n'.join(lines) + '\n')
    print('gen_gfx res: ok')


# ---------------------------------------------------------------- テーマ（指示書 13章、docs/決定記録.md 2026-12-06）
# テーマ 1 つ = パレット・進化表の印・石と道具の絵・合体のエフェクト・効果音・得点の表示・ゲームオーバーの文字。
# 塊は 2 か所に分けて置く（番地は src/res/mem.inc の THEME_A / THEME_B）。切り替えは常駐部の theme_set が
# テーマのセグメント（ROM のバンク → マッパー）から写す。前の固定部分の番地はどのテーマでも同じ（themesyms.s）。

def mem_inc():
    v = {}
    for line in open(os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', 'src', 'res', 'mem.inc')):
        m = re.match(r'(THEME_\w+)\s*=\s*(0x[0-9A-Fa-f]+|\d+)', line)
        if m:
            v[m.group(1)] = int(m.group(2), 0)
    return v


def text_bytes(t, n):
    b = [ord(c) for c in t][:n - 1]
    return b + [0] * (n - len(b))


def theme_jewel():
    def tarn(s, g, v):
        return stones.tarnish(s, g, v) if stones.has_tarnish(s) else g
    return dict(name='JEWEL', palette=stones.PALETTE, icon=stones.ICON, art=stones.art, tarnish=tarn,
                levels=stones.TARN_LEVELS, tools=(stones.HAMMER, stones.CRUCIBLE, stones.PHILO, stones.SIEVE, stones.FLUTE), spark=(STAR, STAR2), bg_ink=stones.BG_INK,
                heat_col=8, pop_col=14, pop_suffix=0, spk_cols=(4, 11), pcm=(0, 1, 2, 3), over=('GAME OVER', ''),
                sfx=gen_music.SFX)


def theme_pr():
    import theme_pr as t
    return dict(name='MERGE MODE', palette=t.PALETTE, icon=t.ICON, art=t.art, tarnish=t.tarnish,
                levels=t.TARN_LEVELS, tools=(t.REVERT, t.CLOSE_ALL, t.SQUASH, t.CLEANUP, t.BUMP), spark=(t.SPARK, t.SPARK2), bg_ink=t.BG_INK,
                heat_col=t.DRED, pop_col=t.GREEN, pop_suffix=ord('L'), spk_cols=(t.PURPLE, t.BLUE), pcm=(4, 5, 6, 3),
                over=('TOO MANY', 'OPEN PRS'), sfx=gen_music.SFX_PR)


THEMES = [theme_jewel, theme_pr]


def build_theme(th, mem):
    """塊を作る。戻り値: (16KB のセグメントの中身, {記号: 番地})"""
    # 固定部分（どのテーマでも同じ並び）: (記号, バイト列 or ('ptr', [ラベル…]))
    pal = []
    for (r, g, b) in th['palette']:
        pal += [(r << 4) | b, g]
    ic = []
    for (body, fr) in th['icon']:
        ic += [body, fr if fr is not None else body]
    fixed = [
        ('_palette', pal),                                            # 32: R#16 からの順（0RRR0BBB, 00000GGG）
        ('_stone_icon', ic),                                          # 24: 段階ごとに (本体, 枠)
        ('_theme_spk', sprite16(th['spark'][0]) + sprite16(th['spark'][1])),  # 64: 合体のエフェクト 2 コマ
        ('_theme_par', [th['pop_col'], th['pop_suffix'], th['spk_cols'][0], th['spk_cols'][1], th['bg_ink'], th['heat_col'], 0, 0]),
        ('_theme_pcm', list(th['pcm'])),                              # 4: PCM の番号の読み替え
        ('_theme_over', text_bytes(th['over'][0], 10) + text_bytes(th['over'][1], 10)),
        ('_theme_name', text_bytes(th['name'], 12)),
    ]
    blobs = {}   # 中身 → ラベル
    order = []
    labels = []
    for s in range(len(stones.DIAM)):
        base = th['art'](s)
        assert len(base) == stones.DIAM[s], (th['name'], s)
        for v in range(th['levels']):
            g = th['tarnish'](s, base, v)
            for p in range(2):
                data = tuple(encode(g, p))
                if data not in blobs:
                    blobs[data] = 'sg_%d_%d_%d' % (s, v, p)
                    order.append(data)
                labels.append(blobs[data])
    tools_lab = []
    for k, g in enumerate(th['tools']):
        for p in range(2):
            data = tuple(encode(g, p))
            if data not in blobs:
                blobs[data] = 'tg_%d_%d' % (k, p)
                order.append(data)
            tools_lab.append(blobs[data])
    sfx_lab = []
    for k in gen_music.SFX_ORDER:
        data = tuple(th['sfx'][k])
        if data not in blobs:
            blobs[data] = 'sfx_%s' % k.lower()
            order.append(data)
        sfx_lab.append(blobs[data])
    fixed += [('_stone_gfx', ('ptr', labels)), ('_tool_gfx', ('ptr', tools_lab)),  # game.c の HAMMER〜FLUTE の順に 2 コマずつ
              ('_sfx_tab', ('ptr', sfx_lab))]
    # 番地を割り当てる: 固定部分は B の頭から。中身は B の残り → A の順に、入るところへ
    regions = [[mem['THEME_B'], mem['THEME_B_SIZE'], 0], [mem['THEME_A'], mem['THEME_A_SIZE'], 0]]
    addr = {}
    for sym, d in fixed:
        n = 2 * len(d[1]) if isinstance(d, tuple) else len(d)
        addr[sym] = regions[0][0] + regions[0][2]
        regions[0][2] += n
    assert regions[0][2] <= regions[0][1], 'theme: 固定部分が B に入らない'
    for data in order:
        for r in regions:
            if r[2] + len(data) <= r[1]:
                addr[blobs[data]] = r[0] + r[2]
                r[2] += len(data)
                break
        else:
            raise SystemExit('theme %s: 入りきらない（A %d / B %d）' % (th['name'], regions[1][2], regions[0][2]))
    mem_img = {}

    def put_bytes(a, bs):
        for i, b in enumerate(bs):
            mem_img[a + i] = b
    for sym, d in fixed:
        if isinstance(d, tuple):
            ws = []
            for lab in d[1]:
                ws += [addr[lab] & 0xFF, addr[lab] >> 8]
            put_bytes(addr[sym], ws)
        else:
            put_bytes(addr[sym], d)
    for data in order:
        put_bytes(addr[blobs[data]], list(data))
    # セグメントの中身: 0x0000〜 = A、THEME_A_SIZE〜 = B（theme_set が写す並び）
    seg = bytearray(b'\xFF' * 0x4000)
    for a, b in mem_img.items():
        if mem['THEME_A'] <= a < mem['THEME_A'] + mem['THEME_A_SIZE']:
            seg[a - mem['THEME_A']] = b
        else:
            seg[mem['THEME_A_SIZE'] + a - mem['THEME_B']] = b
    print('gen_gfx theme %-10s A %5d / %5d  B %4d / %4d バイト' % (th['name'], regions[1][2], regions[1][1],
                                                               regions[0][2], regions[0][1]))
    return bytes(seg), {k: v for k, v in addr.items() if k.startswith('_')}


def gen_themes(outdir):
    mem = mem_inc()
    syms = None
    for k, f in enumerate(THEMES):
        seg, sy = build_theme(f(), mem)
        open(os.path.join(outdir, 'theme%d.bin' % k), 'wb').write(seg)
        if syms is None:
            syms = sy
        assert sy == syms, 'テーマで固定部分の番地が違う'
    lines = ['; tools/gen_gfx.py が生成。手で編集しない。テーマの塊の固定部分の番地', '\t.module\tthemesyms']
    for k, v in syms.items():
        lines.append('%s == 0x%04X' % (k, v))
    open(os.path.join(outdir, 'themesyms.s'), 'w').write('\n'.join(lines) + '\n')


if __name__ == '__main__':
    kind, out = sys.argv[1], sys.argv[2]
    if kind == 'res':
        gen_res(out)
    elif kind == 'game':
        gen_sprites(out)
    elif kind == 'themes':
        gen_themes(out)
