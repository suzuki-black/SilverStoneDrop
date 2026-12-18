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
1 ティック = 1/60 秒。効果音は 16分音符 = 7 ティック（約 128 BPM）。曲のテンポは tools/songs.py の曲ごと。

曲のデータは常駐部ではなく、マッパーの専用のセグメント（SEG_MUSIC〜、ページ2 の 0x8000〜）に置く
（out.s と同じ場所に music.bin を書く。docs/決定記録.md 2026-12-18）。
  SEG_MUSIC の頭: 曲ごとに 3 バイト（セグメントの番号の差、曲の頭の番地 2 バイト）
  曲の頭: 自作の音色 8 バイト、PSG B で重ねるチャンネル（0xFF = 重ねない）、その音量、
          主旋律のビブラートの深さ（0 = かけない。1024 分の n だけ周波数を揺らす）、
          トラック 6 つの番地（メロディ 0〜4、リズム）
"""
import sys

import songs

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


# BGM は tools/songs.py（曲ごとの音色・旋律・伴奏）。ここでは、それをバイト列にしてセグメントへ詰める。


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


name = songs.name


def sfx(text, inst=0xC1, gate=0):
    return track(text, inst=inst, gate=gate, loop=False)


SFX = {
    'DROP': sfx('g4.1 c5.1', inst=0xC3),
}
# 合体（できた段階 2〜11）。小さいほど高い音。研磨のキラキラ（指示書 9章: 小さい合体は OPLL の短い音）
# 効果音には自作の音色を使わない（自作の音色は曲ごとに替わるため。2026-12-18 からビブラフォンとハープシコード）
for st in range(2, 12):
    base = 96 - st * 2
    SFX['MERGE%d' % st] = sfx('%s.1 %s.1 %s.2' % (name(base), name(base + 7), name(base + 12)), inst=0xC1)
# 中くらいの合体（5〜8）: 金槌のカンカン（OPLL 版）
SFX['HAMMER'] = sfx('c6.1 r.1 c6.1 r.1 g6.3', inst=0xC0)  # 自作の音色は主旋律に使うのでビブラフォン
SFX['BONUS'] = sfx('c6.1 e6.1 g6.1 c7.1 e7.1 g7.1 c8.4', inst=0xC0)
SFX['OVER'] = sfx('e5.4 c5.4 a4.4 e4.8', inst=0x63)
SFX['PAUSE'] = sfx('c6.1 g5.1', inst=0xB1)
SFX['START'] = sfx('c5.1 e5.1 g5.1 c6.3', inst=0xB1)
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


MUSIC_SEGS = 2  # src/res/mem.inc と合わせる
HEAD = 8 + 2 + 1 + 12  # 曲の頭の大きさ（音色、PSG B、ビブラート、トラックの番地）


def song_tracks(sg):
    """tools/songs.py の Song → トラック 6 つのバイト列"""
    lens = [sg.ticks(t[2]) for t in sg.tracks] + [sg.ticks(sg.drums)]
    assert len(set(lens)) == 1, '%s: トラックの長さがそろっていない %s' % (sg.key, lens)  # くり返すとずれていくため
    out = []
    for inst, gate, text in sg.tracks:
        b = [0x81, inst, 0x84, gate]
        if sg.loop:
            b.append(0x82)
        for tok in text.split():
            if tok[0] == '@':
                b += [0x81, int(tok[1:], 16)]
                continue
            if tok[0] == '~':
                b += [0x84, int(tok[1:])]
                continue
            nm, ln = tok.split('.')
            d = int(ln) * sg.unit
            assert d <= 255, '%s: 長すぎる音（%s）' % (sg.key, tok)
            b += [0x80, d] if nm == 'r' else [songs.midi(nm), d]
        b.append(0x83 if sg.loop else 0xFF)
        out.append(b)
    bits = {'B': 16, 'S': 8, 'T': 4, 'C': 2, 'H': 1}
    r = [0x82] if sg.loop else []
    for tok in sg.drums.split():
        nm, ln = tok.split('.')
        m = 0
        if nm != 'r':
            for ch in nm:
                m |= bits[ch]
        d = int(ln) * sg.unit
        while d > 0:
            dd = min(d, 255)
            r += [m, dd]
            m = 0
            d -= dd
    r.append(0x83 if sg.loop else 0xFF)
    out.append(r)
    return out


def music_bin(all_songs):
    """曲をセグメント（16KB ずつ、0x8000 から）に詰める。1 つの曲はセグメントをまたがない"""
    segs = [bytearray()]
    table = []
    pos = 3 * len(all_songs)
    segs[0] += bytes(pos)
    for sg in all_songs:
        trs = song_tracks(sg)
        size = HEAD + sum(len(t) for t in trs)
        if len(segs[-1]) + size > 0x4000:
            segs.append(bytearray())
        seg = segs[-1]
        base = 0x8000 + len(seg)
        head = list(sg.patch) + ([sg.psgb[0], sg.psgb[1]] if sg.psgb else [0xFF, 0]) + [sg.vib]
        addr = base + HEAD
        ptrs = []
        for t in trs:
            ptrs += [addr & 0xFF, addr >> 8]
            addr += len(t)
        seg += bytes(head + ptrs)
        for t in trs:
            seg += bytes(t)
        table.append((len(segs) - 1, base))
    assert len(segs) <= MUSIC_SEGS, '曲が MUSIC_SEGS に入らない'
    for i, (sn, base) in enumerate(table):
        segs[0][i * 3:i * 3 + 3] = bytes([sn, base & 0xFF, base >> 8])
    while len(segs) < MUSIC_SEGS:
        segs.append(bytearray())
    out = bytearray()
    for sg in segs:
        out += sg + bytes(0x4000 - len(sg))
    return bytes(out), [len(s) for s in segs if s]


def main(out):
    L = ['; tools/gen_music.py が生成。手で編集しない', '\t.module\tmusic', '\t.area\t_CODE']

    def emit(label, data):
        L.append(label + ':')
        for i in range(0, len(data), 16):
            L.append('\t.db\t' + ', '.join('0x%02X' % b for b in data[i:i + 16]))

    # 効果音の表（_sfx_tab）と中身はテーマの塊に置く（tools/gen_gfx.py の themes。テーマごとに音を変えるため）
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
    al = songs.all_songs()
    for i, sg in enumerate(al):
        hdr.append('#define BGM_%s %d' % (sg.key, i))
    hdr.append('#define BGM_OFF 0xFF')
    hdr.append('#define NBGM %d' % len(al))
    hdr.append('#define BGM_GAME %d   /* ゲーム中に選べる曲の最初 */' % len(songs.OTHER_SONGS))
    hdr.append('#define NBGM_GAME %d' % len(songs.GAME_SONGS))
    hdr.append('#define BGM_NAMES {%s}' % ', '.join('"%s"' % sg.title for sg in al))
    open(out.rsplit('.', 1)[0] + '.h', 'w').write('\n'.join(hdr) + '\n')
    data, used = music_bin(al)
    open(out.rsplit('/', 1)[0] + '/music.bin', 'wb').write(data)
    print('gen_music: 曲 %d（セグメントの使用 %s バイト）, sfx %d' % (len(al), used, len(SFX)))


if __name__ == '__main__':
    main(sys.argv[1])
