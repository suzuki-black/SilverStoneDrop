#!/usr/bin/env python3
"""曲（BGM）。tools/gen_music.py が読む（docs/決定記録.md 2026-12-18）。

どの曲も自作。既存の曲の旋律・進行の写しではない。
チャンネル: 0 = 主旋律（曲ごとの自作の音色）、1・2 = 和音、3 = ベース、4 = 対旋律・アルペジオ、それとリズム。
PSG: A は主旋律をデチューンして重ねる（snd.c）。B は psgb で選んだチャンネルを重ねる。C はドラムのノイズ。

書き方: 'e5.4' = E5 を 4 単位。'r.2' = 休み。'@36' = 音色・音量（音色 << 4 | 音量、音量 0 が最大）。
'~3' = ゲート（音の終わりの 3 ティック前に離す。0 = のばす）。1 単位のティック数は曲ごと（unit）。
リズム: B = バスドラム、S = スネア、T = タム、C = シンバル、H = ハイハット（組み合わせてよい）。
"""

NOTE = {'c': 0, 'd': 2, 'e': 4, 'f': 5, 'g': 7, 'a': 9, 'b': 11}


def midi(tok):
    """'c5' 'g#4' 'bb3' → MIDI 番号（c4 = 60）"""
    n = NOTE[tok[0]]
    i = 1
    while tok[i] in '#b' and not tok[i:].isdigit():
        n += 1 if tok[i] == '#' else -1
        i += 1
    return n + 12 * (int(tok[i:]) + 1)


def name(m):
    return 'c c# d d# e f f# g g# a a# b'.split()[m % 12] + str(m // 12 - 1)


# ---------------------------------------------------------------- 和音
QUAL = {'': (0, 4, 7), 'm': (0, 3, 7), '7': (0, 4, 7, 10), 'm7': (0, 3, 7, 10), 'maj7': (0, 4, 7, 11),
        '6': (0, 4, 7, 9), 'sus4': (0, 5, 7)}


def chord(cname):
    """'Am' 'F' 'Gm7' 'Bbmaj7' → (根音の音名の番号 0〜11, 構成音の間隔)"""
    n = NOTE[cname[0].lower()]
    i = 1
    if i < len(cname) and cname[i] in '#b':
        n += 1 if cname[i] == '#' else -1
        i += 1
    return n % 12, QUAL[cname[i:]]


def root_in(pc, lo):
    """音名 pc の、lo 以上でいちばん低い MIDI 番号"""
    m = lo + (pc - lo) % 12
    return m


def tones(cname, lo, hi):
    """和音の構成音のうち lo〜hi に入るもの（低い順）"""
    pc, iv = chord(cname)
    out = []
    for m in range(lo, hi + 1):
        if (m - pc) % 12 in iv:
            out.append(m)
    return out


def bars(text):
    """'Am F | C G' のように 1 小節を | で区切らず、空白で区切った小節ごとの和音。'Dm/E' は半分ずつ"""
    return [b.split('/') for b in text.split()]


# ---------------------------------------------------------------- 曲
class Song:
    def __init__(self, key, title, unit, bar, patch, psgb=None, loop=True, vib=0):
        self.key = key          # 番号の名前（music.h の BGM_xxx）
        self.title = title      # 画面に出す名前（2 行に分けるところは空白）
        self.unit = unit        # 1 単位のティック数
        self.bar = bar          # 1 小節の単位数
        self.patch = patch      # 自作の音色（OPLL のレジスタ 0〜7）
        self.psgb = psgb        # (重ねるチャンネル, 音量) か None
        self.vib = vib          # 主旋律（ch0）の、遅れてかかるビブラートの深さ（0 = かけない。20 で約 ±34 セント）
        self.loop = loop
        self.tracks = []        # [(音色, ゲート, 文字列)] × 5
        self.drums = ''

    def ticks(self, text):
        t = 0
        for tok in text.split():
            if tok[0] in '@~':
                continue
            t += int(tok.split('.')[1]) * self.unit
        return t


def j(*parts):
    return ' '.join(parts)


def rep(text, n):
    return ' '.join([text] * n)


# ================================================================ 1. SILVER ATELIER（ゲーム）
# 短調のピアノとハープシコード。前の「銀の工房」の 16 小節に、明るい C と、飾りを増やした A' を足して 32 小節にした
def silver_atelier():
    s = Song('ATELIER', 'SILVER ATELIER', 7, 16, [0x62, 0x61, 0x18, 0x04, 0xD4, 0xF1, 0x24, 0x07], psgb=(4, 7))
    A = 'Am F C G Am F Dm/E Am'
    B = 'F G Em Am Dm G C E7'
    C = 'F G Em Am Dm G C E'
    prog = bars(j(A, B, C, A))
    melA = ('e5.4 a5.4 g5.2 e5.2 c5.4 d5.4 c5.2 a4.2 c5.8 e5.4 g5.4 c6.4 b5.2 g5.2 a5.6 g5.2 d5.8 '
            'e5.4 a5.4 b5.2 c6.2 b5.4 a5.4 f5.4 c6.4 a5.4 f5.4 e5.4 d5.4 g#5.4 a5.12 r.4')
    melB = ('c6.6 a5.2 f5.4 a5.4 b5.6 g5.2 d5.4 g5.4 g5.4 e5.4 b4.4 e5.4 c6.6 b5.2 a5.8 '
            'd6.4 c6.2 a5.2 f5.4 a5.4 g5.4 b5.4 d6.4 b5.4 c6.4 g5.4 e5.4 c5.4 b4.4 d5.4 g#5.4 b5.4')
    melC = ('a5.6 g5.2 f5.4 c6.4 b5.6 a5.2 g5.4 d5.4 e5.4 g5.4 b5.4 e6.4 c6.8 a5.8 '
            'd6.4 c6.2 b5.2 a5.4 f5.4 g5.4 a5.2 b5.2 d6.4 b5.4 c6.4 e6.4 g6.4 e6.4 g#5.4 b5.4 e6.8')
    melA2 = ('e6.2 d6.2 c6.2 b5.2 a5.4 e5.4 f5.2 a5.2 c6.2 a5.2 f6.8 e6.4 d6.2 c6.2 g5.4 c6.4 '
             'b5.4 a5.2 g5.2 d6.8 c6.2 b5.2 a5.2 b5.2 c6.4 e6.4 f6.4 e6.2 d6.2 c6.4 a5.4 '
             'd6.2 c6.2 b5.2 a5.2 g#5.4 b5.4 a5.12 r.4')
    lead = j(melA, melB, melC, melA2)

    def bass(sec):
        out = []
        for b in sec:
            if len(b) == 2:
                for c in b:
                    r = root_in(chord(c)[0], 40)
                    out += [name(r) + '.4', name(r + 7) + '.4']
            else:
                r = root_in(chord(b[0])[0], 40)
                out += [name(r) + '.4', name(r + 12) + '.2', name(r) + '.2', name(r + 7) + '.4', name(r) + '.4']
        return ' '.join(out)

    def comp(sec, v, style):
        out = []
        for b in sec:
            cs = b if len(b) == 2 else b * 2
            for c in cs:
                t = tones(c, 62, 77)[v + 1]
                if style == 0:      # 裏打ち（2・4 拍目）
                    out += ['r.4', name(t) + '.4']
                else:               # C は 2 分音符でのばす
                    out += [name(t) + '.8']
        return ' '.join(out)

    def arp(sec, up):
        out = []
        for b in sec:
            cs = b if len(b) == 2 else b * 2
            for c in cs:
                r = root_in(chord(c)[0], 72)
                t = tones(c, 64, 79)
                seq = [r, t[0], t[1], t[0]] if not up else [t[0], t[1], t[2], r + 12]
                out += [name(n) + '.2' for n in seq]
        return ' '.join(out)

    secs = [prog[0:8], prog[8:16], prog[16:24], prog[24:32]]
    styles = [0, 0, 1, 0]
    s.tracks = [
        (0x01, 2, lead),
        (0x36, 3, ' '.join(comp(sc, 0, st) for sc, st in zip(secs, styles))),
        (0x36, 3, ' '.join(comp(sc, 1, st) for sc, st in zip(secs, styles))),
        (0xE2, 1, ' '.join(bass(sc) for sc in secs)),
        (0xB8, 1, ' '.join(arp(sc, i == 2) for i, sc in enumerate(secs))),
    ]
    bar = 'BH.2 H.2 SH.2 H.2 BH.2 BH.2 SH.2 H.2'
    fill = 'BH.2 H.2 SH.2 H.2 BH.2 S.1 S.1 S.2 TS.2'
    half = 'BH.4 H.4 SH.4 H.4'
    s.drums = j(bar.replace('BH', 'BC', 1), rep(bar, 6), fill,
                bar.replace('BH', 'BC', 1), rep(bar, 6), fill,
                half.replace('BH', 'BC', 1), rep(half, 6), fill,
                bar.replace('BH', 'BC', 1), rep(bar, 6), fill)
    return s


# ================================================================ 2. VELVET POLISH（ゲーム）
# スウィングのジャズ。AABA の 32 小節。1 単位 = 3 連の 8 分音符（1 拍 = 3 単位、1 小節 = 12 単位）
def velvet_polish():
    s = Song('VELVET', 'VELVET POLISH', 10, 12, [0x61, 0x61, 0x1C, 0x05, 0x86, 0xF5, 0x13, 0x06], psgb=(4, 6))
    A = bars('Gm7 C7 Fmaj7 Dm7 Gm7 C7 Fmaj7 C7')
    A2 = bars('Gm7 C7 Fmaj7 Dm7 Gm7 C7 F6 F6')
    Bb = bars('Cm7 F7 Bbmaj7 Bbmaj7 Am7 D7 Gm7 C7')
    prog = A + A2 + Bb + A2
    mA = ('r.3 d5.2 f5.1 a5.2 g5.1 f5.3 e5.2 g5.1 bb5.3 a5.2 g5.1 e5.3 f5.6 a5.2 c6.1 e6.3 '
          'd6.3 c6.2 a5.1 f5.6 r.2 bb5.1 a5.2 g5.1 f5.2 d5.1 bb4.3 c5.2 e5.1 g5.2 bb5.1 a5.3 g5.3 '
          'a5.9 r.3 r.6 g5.2 a5.1 bb5.2 b5.1')
    mA2 = ('c6.3 bb5.2 a5.1 g5.2 f5.1 d5.3 e5.2 f5.1 g5.2 bb5.1 db6.3 c6.3 a5.6 r.2 c6.1 a5.3 '
           'f5.3 e5.2 d5.1 a5.6 bb5.2 a5.1 g5.2 f5.1 g5.3 d6.3 c6.2 bb5.1 g5.2 e5.1 g5.3 c5.3 f5.12 ')
    mB = ('g5.3 eb5.2 c5.1 bb4.3 c5.3 eb5.2 f5.1 a5.2 c6.1 eb6.3 d6.3 d6.9 c6.2 bb5.1 a5.3 f5.3 d5.6 '
          'e5.2 g5.1 c6.2 e6.1 d6.3 c6.3 f#5.2 a5.1 c6.2 d6.1 eb6.3 d6.3 bb5.6 a5.2 g5.1 f5.3 '
          'e5.3 g5.3 bb5.2 a5.1 g5.3')
    lead = j(mA, mA2, 'r.6 c5.2 d5.1 eb5.2 e5.1', mB, mA2, 'r.6 g5.2 a5.1 bb5.2 b5.1')

    def walk(prog):
        out = []
        for k, b in enumerate(prog):
            c = b[0]
            pc, iv = chord(c)
            r = root_in(pc, 41)
            nxt = root_in(chord(prog[(k + 1) % len(prog)][0])[0], 41)
            third = r + iv[1]
            fifth = r + iv[2]
            appr = nxt - 1 if (k % 2) else nxt + 1
            out += [name(n) + '.3' for n in (r, third if k % 2 else fifth, fifth if k % 2 else r + 12, appr)]
        return ' '.join(out)

    def comp(prog, v):
        # ガイドトーン（3 度と 7 度）。チャールストンのリズム（1 拍目と 2 拍目の裏）と、4 拍目の前の押し出しを交互に
        out = []
        for k, b in enumerate(prog):
            pc, iv = chord(b[0])
            want = iv[1] if v == 0 else iv[-1]
            t = [m for m in range(58, 72) if (m - pc) % 12 == want][0]
            if k % 2 == 0:
                out += [name(t) + '.2', 'r.3', name(t) + '.1', 'r.6']
            else:
                out += ['r.3', name(t) + '.3', 'r.4', name(t) + '.2']
        return ' '.join(out)

    def vibes(prog):
        # A ではのばした色の音（9 度か 6 度）を 1 小節おきに、B（ブリッジ）では 2 拍ずつ動く
        out = []
        for k, b in enumerate(prog):
            pc, iv = chord(b[0])
            t = root_in((pc + 2) % 12, 74)
            if 16 <= k < 24:
                u = root_in((pc + iv[2]) % 12, 72)
                out += [name(t) + '.6', name(u) + '.6']
            elif k % 2 == 0:
                out += [name(t) + '.9', 'r.3']
            else:
                out += ['r.12']
        return ' '.join(out)

    s.tracks = [
        (0x01, 2, lead),
        (0x34, 1, comp(prog, 0)),
        (0x34, 1, comp(prog, 1)),
        (0xE1, 1, walk(prog)),
        (0xC5, 2, vibes(prog)),
    ]
    ride = 'H.3 H.2 H.1 H.3 H.2 H.1'
    comp_sd = 'H.3 H.2 S.1 H.3 SH.2 H.1'
    kick = 'BH.3 H.2 H.1 H.3 H.2 H.1'
    fill = 'H.3 S.2 S.1 S.3 TS.2 S.1'
    sec = j(kick.replace('BH', 'BC', 1), ride, ride, comp_sd, kick, ride, comp_sd, fill)
    s.drums = rep(sec, 4)
    return s


# ================================================================ 3. ANVIL STRIKE（ゲーム）
# ロック。E マイナー。リフ 4・ヴァース 8・サビ 8・リフ 4・ソロ 8・サビ 8 の 40 小節
def anvil_strike():
    s = Song('ANVIL', 'ANVIL STRIKE', 6, 16, [0x21, 0x21, 0x0F, 0x0E, 0xF2, 0xF3, 0x12, 0x16], psgb=(1, 6))
    riff_p = bars('Em Em Em Em')
    verse_p = bars('Em Em C D Em Em C B')
    chorus_p = bars('C D G Em C D B B')
    solo_p = bars('Am Em Am Em C D B B')
    prog = riff_p + verse_p + chorus_p + riff_p + solo_p + chorus_p
    riff = ('e5.2 e5.2 g5.2 e5.2 a5.2 e5.2 bb5.2 a5.2 e5.2 e5.2 g5.2 e5.2 d6.2 b5.2 a5.2 g5.2 '
            'e5.2 e5.2 g5.2 e5.2 a5.2 e5.2 bb5.2 a5.2 g5.2 a5.2 b5.4 e6.4 r.4')
    riff2 = ('e6.2 e6.2 g6.2 e6.2 a6.2 e6.2 bb6.2 a6.2 e6.2 e6.2 g6.2 e6.2 d7.2 b6.2 a6.2 g6.2 '
             'e6.2 e6.2 g6.2 e6.2 a6.2 e6.2 bb6.2 a6.2 b6.4 a6.4 g6.4 f#6.4')
    verse = ('e5.4 g5.4 a5.2 g5.2 e5.4 d5.4 e5.6 r.6 e5.4 g5.4 c6.4 b5.4 a5.4 f#5.4 d5.8 '
             'e5.4 g5.4 b5.2 a5.2 g5.4 a5.4 b5.6 r.6 c6.4 b5.2 a5.2 g5.4 e5.4 f#5.4 a5.4 b5.8')
    chorus = ('g5.4 g5.2 a5.2 b5.8 a5.4 a5.2 b5.2 c6.4 d6.4 d6.6 b5.2 g5.8 e6.6 d6.2 b5.8 '
              'g5.4 g5.2 a5.2 b5.4 c6.4 d6.4 e6.4 f#6.4 d6.4 d#6.8 b5.8 f#5.4 a5.4 b5.4 d#6.4')
    solo = ('a5.2 c6.2 e6.2 c6.2 a5.2 c6.2 e6.2 a6.2 g6.2 e6.2 b5.2 e6.2 g6.4 e6.4 '
            'a6.2 g6.2 e6.2 c6.2 a5.4 c6.4 b5.2 g5.2 e5.2 g5.2 b5.8 '
            'c6.2 e6.2 g6.2 e6.2 c6.2 e6.2 g6.2 c7.2 d7.4 c7.2 a6.2 f#6.4 d6.4 '
            'd#6.2 f#6.2 b6.2 f#6.2 d#6.2 f#6.2 b6.2 d#7.2 b6.8 f#6.4 d#6.4')
    lead = j(riff, verse, chorus, riff2, solo, chorus)

    def power(prog, interval, lo):
        # 刻み（8 分）。リフの小節は休みを入れて歯切れよく
        out = []
        for k, b in enumerate(prog):
            r = root_in(chord(b[0])[0], lo) + interval
            if k < 4 or 20 <= k < 24:
                out += [name(r) + '.2', name(r) + '.2', 'r.2', name(r) + '.2'] * 2
            else:
                out += [name(r) + '.2'] * 8
        return ' '.join(out)

    def bass(prog):
        out = []
        for k, b in enumerate(prog):
            r = root_in(chord(b[0])[0], 28)
            if k % 4 == 3:
                out += [name(r) + '.2'] * 4 + [name(r + 12) + '.2', name(r) + '.2', name(r + 7) + '.2', name(r + 10) + '.2']
            else:
                out += [name(r) + '.2'] * 8
        return ' '.join(out)

    def organ(prog):
        # サビとソロだけ、オルガンでのばした和音の 3 度
        out = []
        for k, b in enumerate(prog):
            if 12 <= k < 20 or k >= 24:
                t = tones(b[0], 64, 76)[1]
                out += [name(t) + '.16']
            else:
                out += ['r.16']
        return ' '.join(out)

    s.tracks = [
        (0x01, 1, lead),
        (0xF3, 2, power(prog, 0, 40)),
        (0xF4, 2, power(prog, 7, 40)),
        (0xD1, 1, bass(prog)),
        (0x84, 2, organ(prog)),
    ]
    beat = 'BH.2 H.2 SH.2 H.2 BH.2 BH.2 SH.2 H.2'
    beat2 = 'BH.2 H.2 SH.2 BH.2 BH.2 H.2 SH.2 H.2'
    fill = 'BH.2 H.2 SH.2 H.2 S.1 S.1 S.1 S.1 T.2 TS.2'
    crash = beat.replace('BH', 'BC', 1)
    s.drums = j('B.4 B.4 B.4 B.4', 'B.2 B.2 B.2 B.2 B.2 B.2 B.2 B.2', 'BS.4 BS.4 BS.4 BS.4', 'S.1 ' * 15 + 'S.1',
                crash, rep(beat, 2), fill, crash, rep(beat, 2), fill,
                crash, rep(beat2, 2), fill, crash, rep(beat2, 2), fill,
                crash, beat, beat, fill,
                crash, rep(beat2, 2), fill, crash, rep(beat2, 2), fill,
                crash, rep(beat2, 2), fill, crash, rep(beat2, 2), fill)
    return s


# ================================================================ 4. PRISM CIRCUIT（ゲーム）
# テクノ。A マイナー。イントロ 8（積み上げ）・テーマ 8・ブレイク 8（キック抜き、最後にスネアの連打）・テーマ 8
def prism_circuit():
    s = Song('PRISM', 'PRISM CIRCUIT', 7, 16, [0x21, 0x21, 0x10, 0x07, 0xF1, 0xF2, 0x01, 0x04], psgb=(4, 7))
    T = bars('Am F C G Am F C G')
    K = bars('F G Em Am F G E E')
    prog = T + T + K + T
    themeA = ('a5.3 c6.3 e6.2 d6.3 c6.3 b5.2 a5.6 r.2 f5.2 a5.2 c6.4 g5.3 e6.3 d6.2 c6.3 g5.3 e5.2 d6.8 b5.4 g5.4 '
              'a5.3 c6.3 e6.2 a6.3 g6.3 e6.2 f6.6 e6.2 c6.4 a5.4 ')
    endA = 'e6.3 d6.3 c6.2 g6.4 e6.4 d6.12 r.4'
    endB = 'e6.2 g6.2 c7.2 g6.2 e6.2 g6.2 c7.4 b6.4 d7.4 g6.8'
    brk = 'c6.16 d6.16 b5.8 e6.8 c6.16 a5.8 c6.8 b5.8 d6.8 e6.16 g#6.8 b6.4 e6.4'
    # 1〜8 イントロ（旋律なし）、9〜16 テーマ、17〜24 ブレイク、25〜32 テーマ（終わりを高く）
    lead = j(rep('r.16', 8), themeA + endA, brk, themeA + endB)

    def bass(prog):
        out = []
        for k, b in enumerate(prog):
            r = root_in(chord(b[0])[0], 33)
            if 16 <= k < 24:
                out += [name(r) + '.8', name(r + 12) + '.8']     # ブレイクはのばす
            else:
                out += ['r.2', name(r) + '.2', 'r.2', name(r + 12) + '.2'] * 2
        return ' '.join(out)

    def pad(prog, v):
        out = []
        for b in prog:
            out += [name(tones(b[0], 60, 74)[v]) + '.16']
        return ' '.join(out)

    def arp(prog):
        out = []
        for k, b in enumerate(prog):
            if k < 4:
                out += ['r.16']
                continue
            t = tones(b[0], 69, 88)
            seq = [t[0], t[1], t[2], t[3], t[2], t[1]] * 3
            out += [name(n) + '.1' for n in seq[:16]]
        return ' '.join(out)

    s.tracks = [
        (0x01, 1, lead),
        (0xA6, 0, pad(prog, 0)),
        (0xA6, 0, pad(prog, 1)),
        (0xD0, 1, bass(prog)),
        (0xB6, 4, arp(prog)),
    ]
    four = 'B.4 B.4 B.4 B.4'
    kh = 'B.2 H.2 B.2 H.2 B.2 H.2 B.2 H.2'
    full = 'B.2 H.2 BS.2 H.2 B.2 H.2 BS.2 H.2'
    full2 = 'B.2 H.2 BS.2 H.2 B.2 H.2 BS.2 BH.1 H.1'
    brk = 'H.2 H.2 H.2 H.2 H.2 H.2 H.2 H.2'
    roll = 'S.2 S.2 S.2 S.2 S.1 S.1 S.1 S.1 S.1 S.1 S.1 S.1'
    s.drums = j(rep(four, 4), rep(kh, 3), roll,
                full.replace('B', 'BC', 1), rep(full, 2), full2, full, full, full, full2,
                rep(brk, 6), 'S.4 S.4 S.4 S.4', roll,
                full.replace('B', 'BC', 1), rep(full, 2), full2, full, full, full, full2)
    return s


# ================================================================ 5. MOONSTONE GLEN（ゲーム）
# ケルト。8 分の 6 拍子のジグを 2 つつなげた組曲（D 長調の AABB、E マイナーの CCDD）。1 単位 = 8 分音符、1 小節 = 6 単位
def moonstone_glen():
    s = Song('GLEN', 'MOONSTONE GLEN', 10, 6, [0x62, 0x62, 0x2A, 0x00, 0xA6, 0xC5, 0x14, 0x15], psgb=(4, 6))
    A = bars('D D G A D D G/A D')
    B = bars('Bm Bm G D Bm Bm G/A D')
    C = bars('Em Em D D Em Em D Em')
    D = bars('G G D D C C D Em')
    prog = A + A + B + B + C + C + D + D
    a = ('a5.1 f#5.1 a5.1 d6.2 a5.1 b5.1 a5.1 f#5.1 e5.2 d5.1 g5.1 b5.1 d6.1 b5.2 g5.1 a5.1 b5.1 a5.1 f#5.2 e5.1 '
         'd5.1 f#5.1 a5.1 d6.2 e6.1 f#6.1 e6.1 d6.1 a5.2 f#5.1 g5.1 b5.1 d6.1 c#6.1 e6.1 a5.1 ')
    b = ('f#6.1 e6.1 d6.1 b5.2 d6.1 f#6.1 a6.1 f#6.1 e6.2 d6.1 b5.1 d6.1 g6.1 b6.2 g6.1 a6.1 f#6.1 d6.1 a5.2 d6.1 '
         'f#6.1 e6.1 d6.1 b5.2 c#6.1 d6.1 f#6.1 a6.1 b6.2 a6.1 g6.1 f#6.1 e6.1 c#6.1 e6.1 a5.1 ')
    c = ('e5.1 g5.1 b5.1 e6.2 b5.1 d6.1 b5.1 a5.1 g5.2 e5.1 f#5.1 a5.1 d6.1 f#6.2 d6.1 e6.1 d6.1 b5.1 a5.2 f#5.1 '
         'g5.1 b5.1 e6.1 g6.2 e6.1 f#6.1 e6.1 d6.1 b5.2 a5.1 g5.1 f#5.1 e5.1 d5.1 f#5.1 a5.1 ')
    d = ('b5.1 d6.1 g6.1 d6.2 b5.1 c6.1 b5.1 a5.1 g5.2 b5.1 a5.1 d6.1 f#6.1 a6.2 f#6.1 g6.1 f#6.1 e6.1 d6.2 a5.1 '
         'g5.1 c6.1 e6.1 g6.2 e6.1 e6.1 d6.1 c6.1 e6.2 g6.1 f#6.1 e6.1 d6.1 a5.1 d6.1 f#6.1 ')
    lead = j(a, 'd6.3 r.2 a5.1', a, 'd6.5 e6.1', b, 'd6.3 r.2 e6.1', b, 'd6.3 r.2 b4.1',
             c, 'e5.3 r.2 b4.1', c, 'e5.3 r.2 a5.1', d, 'e6.3 r.2 b5.1', d, 'e6.3 r.2 f#5.1')

    def strum(prog, v):
        # 付点 4 分ずつ（1 小節に 2 回）。半分ずつの小節はそれぞれの和音
        out = []
        for b in prog:
            cs = b if len(b) == 2 else b * 2
            for cn in cs:
                t = tones(cn, 62, 76)[v]
                out += [name(t) + '.2', 'r.1']
        return ' '.join(out)

    def bass(prog):
        out = []
        for b in prog:
            cs = b if len(b) == 2 else b * 2
            for k, cn in enumerate(cs):
                r = root_in(chord(cn)[0], 38)
                out += [name(r) + '.2', name(r + 7) + '.1']
        return ' '.join(out)

    def fiddle(prog):
        # 前半（AABB）は根音と 5 度ののばし（ドローン）、後半（CCDD）は 3 度下の掛け合い
        out = []
        for k, b in enumerate(prog):
            pc, iv = chord(b[0])
            if k < 32:
                out += [name(root_in(pc, 62)) + '.6']
            else:
                out += [name(root_in((pc + iv[1]) % 12, 64)) + '.3', name(root_in((pc + iv[2]) % 12, 64)) + '.3']
        return ' '.join(out)

    s.tracks = [
        (0x01, 1, lead),
        (0x25, 1, strum(prog, 0)),
        (0x25, 1, strum(prog, 1)),
        (0xE1, 1, bass(prog)),
        (0x16, 2, fiddle(prog)),
    ]
    jig = 'B.1 H.1 H.1 T.1 H.1 H.1'
    jig2 = 'B.1 H.1 T.1 BT.1 H.1 S.1'
    end = 'B.1 S.1 S.1 TS.1 T.1 T.1'
    sec = j(jig.replace('B', 'BC', 1), jig, jig2, jig, jig, jig2, jig, end)
    s.drums = rep(sec, 8)
    return s


# ================================================================ タイトル: FIRST LIGHT
# 主旋律は歌うように: 弦のような自作の音色（変調器の立ち上がりを遅くして、音の頭から明るさがふくらむ）に、
# 遅れてかかるビブラート（snd.c）と、フレーズごとの強弱（@）を付けた（2026-12-18 作者の指摘: 音色に感情が無い）
def first_light():
    s = Song('TITLE', 'FIRST LIGHT', 8, 16, [0x21, 0x21, 0x14, 0x06, 0x72, 0xA1, 0x05, 0x16], psgb=(4, 6), vib=20)
    prog = bars('C G Am F C F G C Am Em F C F G Am G')
    lead = ('@02 c5.2 e5.2 g5.4 c6.8 b5.2 a5.2 g5.4 d5.8 @01 c6.2 b5.2 a5.4 e6.8 d6.4 c6.4 @02 a5.8 '
            '@01 g5.6 c6.2 e6.8 @00 f6.4 e6.4 c6.8 @01 d6.4 e6.2 d6.2 b5.4 g5.4 @02 c6.12 r.4 '
            '@03 e6.4 d6.2 c6.2 a5.8 b5.4 a5.2 g5.2 e5.8 @02 f5.4 a5.4 c6.4 @01 f6.4 e6.12 r.4 '
            '@01 a6.4 g6.4 f6.4 e6.4 @00 d6.4 e6.4 f6.4 g6.4 e6.8 c6.8 @01 d6.12 r.4')

    def pad(v):
        return ' '.join(name(tones(b[0], 60, 74)[v]) + '.8 ' + name(tones(b[0], 60, 74)[v]) + '.8' for b in prog)

    def bass():
        out = []
        for b in prog:
            r = root_in(chord(b[0])[0], 36)
            out += [name(r) + '.6', name(r) + '.2', name(r + 7) + '.4', name(r + 12) + '.4']
        return ' '.join(out)

    def arp():
        out = []
        for b in prog:
            t = tones(b[0], 67, 86)
            out += [name(n) + '.2' for n in (t + t)[:8]]
        return ' '.join(out)

    s.tracks = [(0x01, 1, lead), (0x15, 1, pad(0)), (0x15, 1, pad(1)), (0xE1, 1, bass()), (0xB7, 1, arp())]
    beat = 'BH.4 H.2 H.2 SH.4 H.2 BH.2'
    s.drums = j(beat.replace('BH', 'BC', 1), rep(beat, 6), 'BH.4 S.2 S.2 S.2 S.2 TS.4',
                beat.replace('BH', 'BC', 1), rep(beat, 6), 'S.2 S.2 S.2 S.2 T.2 T.2 BC.4')
    return s


# ================================================================ ランキング: HALL OF GEMS
def hall_of_gems():
    s = Song('RANK', 'HALL OF GEMS', 7, 16, [0x23, 0x21, 0x1E, 0x04, 0xF4, 0xF2, 0x24, 0x15], psgb=(4, 5))
    prog = bars('F C Dm Bb F C Bb C Dm Am Bb F Gm C F C')
    lead = ('a5.6 g5.2 f5.4 c5.4 e5.6 f5.2 g5.8 a5.4 d6.4 c6.4 a5.4 bb5.8 f5.8 '
            'a5.4 c6.4 f6.4 e6.4 d6.4 c6.2 bb5.2 g5.8 d6.4 bb5.4 f5.4 d6.4 c6.12 r.4 '
            'f5.4 a5.4 d6.8 c6.4 a5.4 e5.8 d6.4 c6.4 bb5.4 f5.4 a5.12 r.4 '
            'bb5.4 a5.4 g5.4 d6.4 c6.4 bb5.4 g5.4 e5.4 f5.8 a5.8 g5.12 r.4')

    def pad(v):
        return ' '.join(name(tones(b[0], 60, 74)[v]) + '.16' for b in prog)

    def bass():
        return ' '.join(name(root_in(chord(b[0])[0], 36)) + '.8 ' + name(root_in(chord(b[0])[0], 36) + 7) + '.8'
                        for b in prog)

    def arp():
        out = []
        for b in prog:
            t = tones(b[0], 65, 84)
            out += [name(n) + '.2' for n in (t[:3] + [t[3]] + t[:3][::-1] + [t[0]])]
        return ' '.join(out)

    s.tracks = [(0x01, 2, lead), (0x25, 0, pad(0)), (0x25, 0, pad(1)), (0xE2, 1, bass()), (0xC6, 1, arp())]
    s.drums = rep('B.4 H.4 H.4 H.2 H.2', 15) + ' B.4 H.4 S.4 S.2 S.2'
    return s


# ================================================================ ゲームオーバー: TARNISHED（くり返さない）
def tarnished():
    s = Song('OVER', 'TARNISHED', 6, 16, [0x62, 0x61, 0x18, 0x04, 0xD4, 0xF1, 0x24, 0x07], psgb=None, loop=False)
    s.tracks = [
        (0x01, 0, 'e6.4 d6.4 c6.4 b5.4 a5.4 g#5.4 a5.4 e5.4 a4.16'),
        (0x35, 0, 'c5.8 a4.8 a4.8 g#4.8 a4.16'),
        (0x35, 0, 'e5.8 c5.8 d5.8 b4.8 c5.16'),
        (0xE1, 0, 'a2.8 f2.8 d3.8 e2.8 a2.16'),
        (0xC6, 0, 'r.8 r.8 r.8 r.8 a5.16'),
    ]
    s.drums = 'BC.8 r.8 r.8 S.4 S.4 BC.16'
    return s


# 並び（music.h の番号の順）。ゲーム中に選べる曲は GAME_SONGS の順
GAME_SONGS = [silver_atelier, velvet_polish, anvil_strike, prism_circuit, moonstone_glen]
OTHER_SONGS = [first_light, hall_of_gems, tarnished]


def all_songs():
    return [f() for f in OTHER_SONGS + GAME_SONGS]
