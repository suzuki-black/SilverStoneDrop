#!/usr/bin/env python3
"""タイトルの声「Silver Stone Drop!」を作る（作者の頼み 2026-12-05）。

  gen_voice.py assets/voice_title.u8

CMU Flite（音声合成。BSD に似た自由なライセンスで、作った音声は配布してよい）で読み上げ、
PCM の形（8 ビット符号なし、約 7990Hz）にして書き出す。macOS の say は、作った音声の配布に制限があるので使わない。
出来上がりはリポジトリに入れておくので、ふだんのビルドに flite は要らない（声を作り直すときだけ、このスクリプトを回す）。
"""
import array
import math
import os
import subprocess
import sys
import tempfile
import wave

TEXT = 'Silver Stone Drop!'
VOICE = 'rms'            # 低めの男声
STRETCH = '0.85'         # 少し早口にして短くする
PITCH = '95'             # 声の高さの中心（Hz）
RATE = 1.0 / (32 * 3.911e-6)  # gen_pcm.py と同じ（約 7990Hz）


def main(out):
    with tempfile.TemporaryDirectory() as d:
        wav = os.path.join(d, 'v.wav')
        subprocess.run(['flite', '-voice', VOICE, '--setf', 'duration_stretch=' + STRETCH,
                        '--setf', 'int_f0_target_mean=' + PITCH, '-t', TEXT, '-o', wav], check=True)
        w = wave.open(wav)
        src_rate = w.getframerate()
        a = [x / 32768.0 for x in array.array('h', w.readframes(w.getnframes()))]
    # 前後の無音を落とす
    peak = max(abs(x) for x in a)
    th = peak * 0.04
    i = next(k for k, x in enumerate(a) if abs(x) > th)
    j = len(a) - next(k for k, x in enumerate(reversed(a)) if abs(x) > th)
    a = a[max(0, i - 40):j + 80]
    # 間引く前に高い音を落とす（窓付き sinc、遮断は新しいサンプル周波数の半分の少し下）
    fc = RATE * 0.45 / src_rate
    taps = 31
    h = []
    for k in range(taps):
        m = k - taps // 2
        s = 2 * fc if m == 0 else math.sin(2 * math.pi * fc * m) / (math.pi * m)
        h.append(s * (0.54 - 0.46 * math.cos(2 * math.pi * k / (taps - 1))))
    n_out = int(len(a) * RATE / src_rate)
    y = []
    for n in range(n_out):
        c = n * src_rate / RATE
        k0 = int(c)
        v = 0.0
        for k in range(taps):
            idx = k0 + k - taps // 2
            if 0 <= idx < len(a):
                v += a[idx] * h[k]
        y.append(v)
    # 音量をそろえ、軽く圧縮して小さな PCM でも聞き取りやすくする
    pk = max(abs(v) for v in y) or 1.0
    y = [math.tanh(2.2 * v / pk) / math.tanh(2.2) for v in y]
    # 終わりを短くフェード
    fade = int(RATE * 0.02)
    for k in range(fade):
        y[-1 - k] *= k / fade
    data = bytes(max(0, min(255, int(round(128 + v * 120)))) for v in y)
    open(out, 'wb').write(data)
    print('gen_voice: %s %d bytes (%.2fs)' % (out, len(data), len(data) / RATE))


if __name__ == '__main__':
    main(sys.argv[1])
