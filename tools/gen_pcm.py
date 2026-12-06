#!/usr/bin/env python3
"""PCM の効果音を合成して、PCM のセグメント（16KB）にする。指示書 8.2。

  gen_pcm.py out.bin [preview_dir]

8 ビット符号なし、約 7990Hz（システムタイマ 32 カウントごと）。出力は 32KB（2 セグメント）。
効果音は録音を使わず計算で作る。声は tools/gen_voice.py が作った assets/voice_title.u8 を読む。
1 つめのセグメントの先頭: id ごとに 8 バイト (番地 2, 長さ 2, セグメントの差 1, 予備 3)。
番地はページ2 で見たときの値（0x8000〜）。セグメントの差は SEG_PCM からの差（0 か 1）。
  0 金槌のカンカン（鍛金。7段階目以上の合体・金槌）
  1 バーナー＋研磨（12段階目の誕生）
  2 金床の響き（タイトル・ゲームオーバー）
  3 タイトルの声「Silver Stone Drop!」
  4 通知の「ぴこん」（MERGE MODE の 0 の代わり。指示書 13.4: 通知音のような短い音を自作する）
  5 リリースの上がっていく和音（MERGE MODE の 1 の代わり）
  6 マージの和音（MERGE MODE の 2 の代わり）
テーマごとの読み替えはテーマの塊の _theme_pcm（tools/gen_gfx.py）。
"""
import math
import random
import struct
import sys
import wave

RATE = 1.0 / (32 * 3.911e-6)  # ≈ 7990Hz（システムタイマ 3.911µs × 32）


def clamp(v):
    return max(-1.0, min(1.0, v))


def hammer():
    """金属を叩く音を 2 回: 非整数倍の部分音が速く減衰する＋打撃の雑音"""
    rnd = random.Random(7)
    n = int(RATE * 0.22)
    out = [0.0] * n
    partials = [(1180, 1.0, 22), (2710, 0.6, 30), (3560, 0.35, 45), (1730, 0.4, 26)]
    for hit, (t0, amp) in enumerate(((0.0, 1.0), (0.085, 0.8))):
        s0 = int(t0 * RATE)
        for i in range(s0, n):
            t = (i - s0) / RATE
            v = 0.0
            for (f, a, dec) in partials:
                v += a * math.sin(2 * math.pi * f * (1 + 0.01 * hit) * t) * math.exp(-dec * t)
            v += rnd.uniform(-1, 1) * math.exp(-300 * t) * 0.8
            out[i] += v * amp * 0.45
    return out


def burner():
    """バーナーの「ゴー」→ 研磨の「シャッ」→ 仕上げの「キーン」"""
    rnd = random.Random(11)
    n = int(RATE * 0.36)
    out = []
    lp = 0.0
    for i in range(n):
        t = i / RATE
        noise = rnd.uniform(-1, 1)
        lp += (noise - lp) * 0.25
        v = 0.0
        if t < 0.16:  # バーナー: 低めの雑音がふくらむ
            env = min(1.0, t / 0.04) * (1 - max(0.0, t - 0.12) / 0.04)
            v += lp * env * 0.9
        if 0.12 <= t < 0.24:  # 研磨: 高い雑音
            tt = t - 0.12
            env = math.sin(math.pi * tt / 0.12)
            v += (noise - lp) * env * 0.6
        if t >= 0.2:  # 仕上げの光
            tt = t - 0.2
            v += (math.sin(2 * math.pi * 2093 * tt) * 0.6 + math.sin(2 * math.pi * 3136 * tt) * 0.3) * math.exp(-14 * tt)
        out.append(v * 0.8)
    return out


def anvil():
    """金床の長めの響き"""
    n = int(RATE * 0.5)
    rnd = random.Random(3)
    out = []
    for i in range(n):
        t = i / RATE
        v = (math.sin(2 * math.pi * 880 * t) * 0.7 + math.sin(2 * math.pi * 2370 * t) * 0.45
             + math.sin(2 * math.pi * 3290 * t) * 0.25) * math.exp(-6 * t)
        v += rnd.uniform(-1, 1) * math.exp(-250 * t)
        out.append(v * 0.5)
    return out


def voice():
    import os
    path = os.path.join(os.path.dirname(__file__), '..', 'assets', 'voice_title.u8')
    return open(path, 'rb').read()


def bell(f, t):
    """やわらかいベル: 基音と、少し高めの部分音"""
    return math.sin(2 * math.pi * f * t) * 0.7 + math.sin(2 * math.pi * f * 2.0 * t) * 0.2 \
        + math.sin(2 * math.pi * f * 3.0 * t) * 0.08


def notify():
    """通知の「ぴこん」: 2 つのベルの音（E6 → A6）"""
    n = int(RATE * 0.26)
    out = []
    for i in range(n):
        t = i / RATE
        v = bell(1319, t) * math.exp(-18 * t) if t < 0.09 else 0.0
        if t >= 0.07:
            tt = t - 0.07
            v += bell(1760, tt) * math.exp(-12 * tt)
        out.append(v * 0.75)
    return out


def release():
    """リリースの上がっていく和音（C6 E6 G6 C7）"""
    n = int(RATE * 0.46)
    out = []
    for i in range(n):
        t = i / RATE
        v = 0.0
        for k, f in enumerate((1047, 1319, 1568, 2093)):
            t0 = k * 0.06
            if t >= t0:
                v += bell(f, t - t0) * math.exp(-7 * (t - t0)) * 0.45
        out.append(v)
    return out


def merged():
    """マージの和音（C5 E5 G5 をいっしょに、ゆっくり消える）"""
    n = int(RATE * 0.5)
    out = []
    for i in range(n):
        t = i / RATE
        v = sum(bell(f, t) for f in (523, 659, 784)) * math.exp(-5 * t) * 0.35
        v *= min(1.0, t / 0.01)
        out.append(v)
    return out


SOUNDS = [hammer, burner, anvil, voice, notify, release, merged]
NSEG = 2


def to_u8(samples):
    return bytes(max(0, min(255, int(round(128 + clamp(s) * 120)))) for s in samples)


def main(out, preview=None):
    datas = []
    for f in SOUNDS:
        v = f()
        datas.append(v if isinstance(v, bytes) else to_u8(v))
    segs = [bytearray(8 * len(datas))] + [bytearray() for _ in range(NSEG - 1)]
    hdr = b''
    for d in datas:  # 先に入るセグメントから詰める（1 つの音はセグメントをまたがない）
        for k in range(NSEG):
            if len(segs[k]) + len(d) <= 0x4000:
                hdr += struct.pack('<HHBBBB', 0x8000 + len(segs[k]), len(d), k, 0, 0, 0)
                segs[k] += d
                break
        else:
            raise SystemExit('gen_pcm: 入りきらない（%d バイト）' % len(d))
    segs[0][0:len(hdr)] = hdr
    blob = b''.join(bytes(s) + b'\x80' * (0x4000 - len(s)) for s in segs)
    open(out, 'wb').write(blob)
    if preview:
        for i, d in enumerate(datas):
            w = wave.open('%s/pcm%d.wav' % (preview, i), 'wb')
            w.setnchannels(1)
            w.setsampwidth(1)
            w.setframerate(int(RATE))
            w.writeframes(d)
            w.close()
    print('gen_pcm: %s / %d KB (%s)' % ('+'.join(str(len(s)) for s in segs), 16 * NSEG,
                                         ', '.join('%.2fs' % (len(d) / RATE) for d in datas)))


if __name__ == '__main__':
    main(*sys.argv[1:])
