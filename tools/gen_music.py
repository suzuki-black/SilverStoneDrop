#!/usr/bin/env python3
"""BGM・効果音（OPLL ＋ PSG）のデータを作る。指示書 8.1。

  gen_music.py out.s

トラックのバイト列（src/res/snd.c が読む）:
  0x00〜0x7F n d   音符（MIDI ノート番号 n、長さ d ティック）
  0x80 d           休符
  0x81 v           音色と音量（OPLL の 0x30+ch に書く値: 音色 << 4 | 音量。音量は 0 が最大）
  0x82             ここをループの戻り先にする
  0x83             ループの戻り先へ（無ければ終わり）
  0x84 g           ゲート（音の終わりの g ティック前にキーオフ。0 = 次の音までのばす）
  0xFF             終わり
リズムのトラックは、音符の代わりに 0x00〜0x1F（bit4 BD / 3 SD / 2 TOM / 1 CYM / 0 HH）＋長さ。

BGM はメロディ 5ch（0〜4）＋リズム。ch5 は効果音に空けておく（指示書 8.1）。
1 ティック = 1/60 秒。16分音符 = 7 ティック（約 128 BPM）。
"""
import sys

T16 = 7
NOTE = {'c': 0, 'd': 2, 'e': 4, 'f': 5, 'g': 7, 'a': 9, 'b': 11}


def midi(tok):
    """'c5' 'g#4' 'bb3' → MIDI 番号（c4 = 60）"""
    n = NOTE[tok[0]]
    i = 1
    while tok[i] in '#b' and not tok[i:].isdigit():
        n += 1 if tok[i] == '#' else -1
        i += 1
    return n + 12 * (int(tok[i:]) + 1)


def track(text, inst=None, gate=2, loop=True):
    """'e5.4 a5.4 r.2' → バイト列。長さは16分音符の数"""
    out = []
    if inst is not None:
        out += [0x81, inst]
    out += [0x84, gate]
    if loop:
        out.append(0x82)
    for tok in text.split():
        if tok.startswith('@'):          # @iv: 音色・音量の変更（16進2桁）
            out += [0x81, int(tok[1:], 16)]
            continue
        name, ln = tok.split('.')
        d = int(ln) * T16
        while d > 0:
            dd = min(d, 255)
            if name == 'r':
                out += [0x80, dd]
            else:
                out += [midi(name), dd]
            d -= dd
    out.append(0x83 if loop else 0xFF)
    return out


def rhythm(text, loop=True):
    """'BH.2 H.2 SH.2' → リズムのバイト列。B=BD S=SD T=TOM C=CYM H=HH"""
    bits = {'B': 16, 'S': 8, 'T': 4, 'C': 2, 'H': 1}
    out = [0x82] if loop else []
    for tok in text.split():
        name, ln = tok.split('.')
        m = 0
        if name != 'r':
            for ch in name:
                m |= bits[ch]
        out += [m, int(ln) * T16]
    out.append(0x83 if loop else 0xFF)
    return out


# ---------------------------------------------------------------- BGM「銀の工房」
# 和音: | Am | F | C | G | Am | F | Dm E | Am | F | G | Em | Am | Dm | G | C | E7 |
MELODY = """
e5.4 a5.4 g5.2 e5.2 c5.4   d5.4 c5.2 a4.2 c5.8   e5.4 g5.4 c6.4 b5.2 g5.2   a5.6 g5.2 d5.8
e5.4 a5.4 b5.2 c6.2 b5.4   a5.4 f5.4 c6.4 a5.4   f5.4 e5.4 d5.4 g#5.4       a5.12 r.4
c6.6 a5.2 f5.4 a5.4        b5.6 g5.2 d5.4 g5.4   g5.4 e5.4 b4.4 e5.4        c6.6 b5.2 a5.8
d6.4 c6.2 a5.2 f5.4 a5.4   g5.4 b5.4 d6.4 b5.4   c6.4 g5.4 e5.4 c5.4        b4.4 d5.4 g#5.4 b5.4
"""
CHORDS = [  # (根音, 3度, 5度)  ※7小節目は Dm と E を半分ずつ
    ('a2', 'c5', 'e5'), ('f2', 'a4', 'c5'), ('c3', 'e4', 'g4'), ('g2', 'b4', 'd5'),
    ('a2', 'c5', 'e5'), ('f2', 'a4', 'c5'), ('d3', 'f4', 'a4', 'e2', 'g#4', 'b4'), ('a2', 'c5', 'e5'),
    ('f2', 'a4', 'c5'), ('g2', 'b4', 'd5'), ('e2', 'g4', 'b4'), ('a2', 'c5', 'e5'),
    ('d3', 'f4', 'a4'), ('g2', 'b4', 'd5'), ('c3', 'e4', 'g4'), ('e2', 'g#4', 'd5'),
]


def up(n, k):
    return midi(n) + k


def name(m):
    return 'c c# d d# e f f# g g# a a# b'.split()[m % 12] + str(m // 12 - 1)


def bass_line():
    s = []
    for ch in CHORDS:
        if len(ch) == 6:
            r1, r2 = ch[0], ch[3]
            s += [r1 + '.4', name(up(r1, 7)) + '.4', r2 + '.4', name(up(r2, 7)) + '.4']
        else:
            r = ch[0]
            s += [r + '.4', name(up(r, 12)) + '.2', r + '.2', name(up(r, 7)) + '.4', r + '.4']
    return ' '.join(s)


def comp_line(voice):
    """ピアノの裏打ち（2拍目・4拍目）"""
    s = []
    for ch in CHORDS:
        if len(ch) == 6:
            s += ['r.4', ch[1 + voice] + '.4', 'r.4', ch[4 + voice] + '.4']
        else:
            s += ['r.4', ch[1 + voice] + '.4', 'r.4', ch[1 + voice] + '.4']
    return ' '.join(s)


def arp_line():
    s = []
    for ch in CHORDS:
        tones = [ch[1], ch[2]] if len(ch) == 3 else [ch[1], ch[2], ch[4], ch[5]]
        if len(ch) == 3:
            r = name(up(ch[0], 24))
            seq = [r, tones[0], tones[1], tones[0]] * 2
        else:
            seq = [name(up(ch[0], 24)), ch[1], ch[2], ch[1], name(up(ch[3], 24)), ch[4], ch[5], ch[4]]
        s += [n + '.2' for n in seq]
    return ' '.join(s)


DRUM_BAR = 'BH.2 H.2 SH.2 H.2 BH.2 BH.2 SH.2 H.2'
DRUM_FILL = 'BH.2 H.2 SH.2 H.2 BH.2 S.1 S.1 S.2 TS.2'


def drums():
    bars = []
    for i in range(16):
        bars.append(DRUM_FILL if i in (7, 15) else DRUM_BAR)
    bars[0] = bars[0].replace('BH.2', 'BC.2', 1)
    bars[8] = bars[8].replace('BH.2', 'BC.2', 1)
    return ' '.join(bars)


# 音色（OPLL の内蔵音色）: 1 バイオリン 2 ギター 3 ピアノ 4 フルート 5 クラリネット 6 オーボエ 7 トランペット
#   8 オルガン 9 ホルン 10 シンセ 11 ハープシコード 12 ビブラフォン 13 シンセベース 14 ウッドベース 15 エレキギター
SONG0 = [
    track(MELODY, inst=0x01, gate=2),          # ch0 自作の音色（主旋律。FM_CUSTOM）
    track(comp_line(0), inst=0x36, gate=3),    # ch1 ピアノ
    track(comp_line(1), inst=0x36, gate=3),    # ch2 ピアノ
    track(bass_line(), inst=0xE2, gate=1),     # ch3 ウッドベース
    track(arp_line(), inst=0xB8, gate=1),      # ch4 ハープシコード
    rhythm(drums()),                           # リズム
]

# ---------------------------------------------------------------- 自作の音色（OPLL は 1 つだけ持てる）
# 主旋律用（作者の頼み 2026-12-05「一番目立たせたい音はオリジナル音色」）。
# モジュレータ ×2・キャリア ×1、両方ビブラートと持続。帰還 4 で少し角を立て、明るくのびる音にする。
FM_CUSTOM = [0x62, 0x61, 0x18, 0x04, 0xD4, 0xF1, 0x24, 0x07]

# ---------------------------------------------------------------- PSG（主旋律の重ね・ドラムのノイズ）
# 主旋律を PSG の矩形波で少しずらして重ね、うなり（デチューン）を作る。合わなければ snd.c の PSG_DETUNE を 0 に。
PSG_DETUNE_CENTS = 8
PSG_CLOCK = 3579545 / 16


def psg_table():
    out = []
    for m in range(128):
        f = 440.0 * 2 ** ((m - 69 + PSG_DETUNE_CENTS / 100) / 12)
        out.append(min(4095, max(1, round(PSG_CLOCK / f))))
    return out


# ---------------------------------------------------------------- 効果音（ch5）


def sfx(text, inst=0x01, gate=0):
    return track(text, inst=inst, gate=gate, loop=False)


SFX = {
    'DROP': sfx('g4.1 c5.1', inst=0xC3),
}
# 合体（できた段階 2〜11）。小さいほど高い音。研磨のキラキラ（指示書 9章: 小さい合体は OPLL の短い音）
for st in range(2, 12):
    base = 96 - st * 2
    SFX['MERGE%d' % st] = sfx('%s.1 %s.1 %s.2' % (name(base), name(base + 7), name(base + 12)), inst=0x01)
# 中くらいの合体（5〜8）: 金槌のカンカン（OPLL 版）
SFX['HAMMER'] = sfx('c6.1 r.1 c6.1 r.1 g6.3', inst=0xC0)  # 自作の音色は主旋律に使うのでビブラフォン
SFX['BONUS'] = sfx('c6.1 e6.1 g6.1 c7.1 e7.1 g7.1 c8.4', inst=0xC0)
SFX['OVER'] = sfx('e5.4 c5.4 a4.4 e4.8', inst=0x63)
SFX['PAUSE'] = sfx('c6.1 g5.1', inst=0x01)
SFX['START'] = sfx('c5.1 e5.1 g5.1 c6.3', inst=0x01)
SFX['WARN'] = sfx('a5.1 r.1', inst=0x72)
SFX_ORDER = ['DROP'] + ['MERGE%d' % i for i in range(2, 12)] + ['HAMMER', 'BONUS', 'OVER', 'PAUSE', 'START', 'WARN']

# テーマ 1（MERGE MODE、PR 版）の効果音。並びは SFX_ORDER と同じ（docs/決定記録.md 2026-12-06）。
# 通知音のような短い音を、シンセサイザーとハープシコードの音色で作る（指示書 13.4: 自作すること）
SFX_PR = {
    'DROP': sfx('c6.1', inst=0xA3),                                   # コミットの「ぽっ」
    'HAMMER': sfx('g6.1 e6.1 c6.2', inst=0xA0),                       # revert: 下がる 3 音
    'BONUS': sfx('c6.1 g6.1 c7.1 e7.1 g7.1 c8.4', inst=0xB0),         # リリース
    'OVER': sfx('c5.2 r.1 c5.2 r.1 c5.6', inst=0x73),                 # ビルド失敗のブザー
    'PAUSE': SFX['PAUSE'], 'START': SFX['START'], 'WARN': SFX['WARN'],
}
for st in range(2, 12):  # 合体: 通知の「ぴこん」（2 音。小さいほど高い）
    base = 96 - st * 2
    SFX_PR['MERGE%d' % st] = sfx('%s.1 %s.2' % (name(base), name(base + 5)), inst=0xB1)


def fnum_table():
    out = []
    for m in range(128):
        f = 440.0 * 2 ** ((m - 69) / 12)
        val = 0
        for b in range(8):
            fn = round(f * 2 ** (19 - b) / 49716)
            if fn < 512:
                val = fn | (b << 9)
                break
        else:
            val = 511 | (7 << 9)
        out.append(val)
    return out


def main(out):
    L = ['; tools/gen_music.py が生成。手で編集しない', '\t.module\tmusic', '\t.area\t_CODE']

    def emit(label, data):
        L.append(label + ':')
        for i in range(0, len(data), 16):
            L.append('\t.db\t' + ', '.join('0x%02X' % b for b in data[i:i + 16]))

    L.append('_bgm_song0::')
    for i in range(6):
        L.append('\t.dw\ts0t%d' % i)
    for i, t in enumerate(SONG0):
        emit('s0t%d' % i, t)
    # 効果音の表（_sfx_tab）と中身はテーマの塊に置く（tools/gen_gfx.py の themes。テーマごとに音を変えるため）
    emit('_fm_custom:', FM_CUSTOM)
    L.append('_psg_tab::')
    pt = psg_table()
    for i in range(0, 128, 8):
        L.append('\t.dw\t' + ', '.join('0x%04X' % v for v in pt[i:i + 8]))
    L.append('_fnum_tab::')
    ft = fnum_table()
    for i in range(0, 128, 8):
        L.append('\t.dw\t' + ', '.join('0x%04X' % v for v in ft[i:i + 8]))
    open(out, 'w').write('\n'.join(L) + '\n')
    # C 側の番号
    hdr = ['/* tools/gen_music.py が生成。手で編集しない */']
    for i, k in enumerate(SFX_ORDER):
        hdr.append('#define SFX_%s %d' % (k, i))
    open(out.rsplit('.', 1)[0] + '.h', 'w').write('\n'.join(hdr) + '\n')
    print('gen_music: song %d bytes, sfx %d' % (sum(len(t) for t in SONG0), len(SFX)))


if __name__ == '__main__':
    main(sys.argv[1])
