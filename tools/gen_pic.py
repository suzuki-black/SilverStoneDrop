#!/usr/bin/env python3
"""タイトルの絵（SCREEN 12 = YJK）を作る（docs/決定記録.md 2026-12-18）。

  gen_pic.py out.bin [preview.png]

タイトル画面のライン PIC_Y0〜PIC_Y0+PIC_H-1 を SCREEN 12 にして、この絵を出す（src/res/sys.s の sp_title）。
絵は VRAM のページ1（0x10000〜）に、起動のときローダーが写す（src/boot/boot.s）。
  テーマ 0（宝石版）の絵はページ1 の行 PIC_Y0〜、テーマ 1（MERGE MODE）は行 PIC_Y0 + 128〜。
  どちらを出すかは R#23（縦のスクロール）で選ぶ。
  out.bin はページ1 の行 PIC_Y0〜PIC_Y0+128+PIC_H+PAD-1 をそのまま並べたもの（間の行は 0）。
  src/res/mem.inc の PIC_PAGES はこの行数。

絵の元: assets/title/theme0.png・theme1.png（横 256 × 縦 PIC_H。違う大きさなら縮める）。
無いときは試作の絵（グラデーションと、今のロゴを描き直したもの）を使う。

YJK: 横 4 ドットで 1 組。各バイトの上 5 ビットが明るさ Y（ドットごと）、下 3 ビットを 4 バイト分つないで
色 K（バイト 0・1）と J（バイト 2・3）。R = Y + J、G = Y + K、B = (5Y − 2J − K) / 4（どれも 0〜31）。
"""
import os
import sys

from PIL import Image, ImageDraw, ImageFilter

import gen_gfx

PIC_Y0 = 16   # src/res/sys.s の sp_title と合わせる
PIC_H = 84
PAD = 4       # 絵の下に足す地の色の行（SCREEN 1 へ戻す切り替えの途中に見える。src/res/sys.s の split_fh）
THEME_ROWS = 128
ROOT = os.path.join(os.path.dirname(os.path.abspath(__file__)), '..')

# 画面の地の色（パレット 0 番、3 ビット）。絵の上下と左右の端はこの色に寄せる
BG3 = [(0, 0, 2), (1, 1, 2)]  # tools/stones.py・theme_pr.py の PALETTE の 0 番と合わせる


def c5(v3):
    """3 ビットの色の段階 → 5 ビット"""
    return (v3 << 2) | (v3 >> 1)


def clamp(v):
    return 0 if v < 0 else 31 if v > 31 else v


def yjk_rgb(y, j, k):
    return clamp(y + j), clamp(y + k), clamp(int((5 * y - 2 * j - k) / 4))


def encode(img):
    """RGB（8 ビット）の絵 → YJK のバイト列"""
    w, h = img.size
    px = img.load()
    out = bytearray()
    for yy in range(h):
        for x0 in range(0, w, 4):
            p = [tuple(c * 31 / 255 for c in px[x0 + i, yy]) for i in range(4)]
            # J・K は 4 ドットの平均から決め、Y はドットごとに誤差のいちばん小さい値を選ぶ
            best = None
            ys = [b / 2 + r / 4 + g / 8 for r, g, b in p]
            j0 = round(sum(r - y for (r, g, b), y in zip(p, ys)) / 4)
            k0 = round(sum(g - y for (r, g, b), y in zip(p, ys)) / 4)
            for j in range(max(-32, j0 - 1), min(31, j0 + 1) + 1):
                for k in range(max(-32, k0 - 1), min(31, k0 + 1) + 1):
                    err, yv = 0, []
                    for (r, g, b), y0 in zip(p, ys):
                        y0 = round(y0)
                        e, y = min((((rr - r) ** 2 + (gg - g) ** 2 + (bb - b) ** 2), y)
                                   for y in range(max(0, y0 - 3), min(31, y0 + 3) + 1)
                                   for rr, gg, bb in [yjk_rgb(y, j, k)])
                        err += e
                        yv.append(y)
                    if best is None or err < best[0]:
                        best = (err, j, k, yv)
            _, j, k, yv = best
            j &= 63
            k &= 63
            low = [k & 7, k >> 3, j & 7, j >> 3]
            out += bytes((yv[i] << 3) | low[i] for i in range(4))
    return out


def decode(data, w, h):
    img = Image.new('RGB', (w, h))
    px = img.load()
    for yy in range(h):
        for x0 in range(0, w, 4):
            b = data[(yy * w + x0):(yy * w + x0 + 4)]
            k = (b[0] & 7) | ((b[1] & 7) << 3)
            j = (b[2] & 7) | ((b[3] & 7) << 3)
            k = k - 64 if k > 31 else k
            j = j - 64 if j > 31 else j
            for i in range(4):
                px[x0 + i, yy] = tuple(v * 255 // 31 for v in yjk_rgb(b[i] >> 3, j, k))
    return img


# ---------------------------------------------------------------- 試作の絵
def proto(theme):
    """地の色から、ロゴの後ろの光へなめらかにつなぐ。上下左右の端は地の色そのもの"""
    bg = tuple(c5(v) * 255 // 31 for v in BG3[theme])
    glow = [(60, 40, 150), (30, 110, 60)][theme]
    img = Image.new('RGB', (256, PIC_H), bg)
    # 光: 楕円をぼかして重ねる
    m = Image.new('L', (256, PIC_H), 0)
    ImageDraw.Draw(m).ellipse((24, 10, 232, PIC_H - 10), fill=255)
    m = m.filter(ImageFilter.GaussianBlur(14))
    img = Image.composite(Image.new('RGB', img.size, glow), img, m)
    # ロゴ（今の SCREEN 3 のロゴと同じ並び。1 ブロック = 4 ドット）
    face = [(255, 255, 255), (150, 160, 190)] if theme == 0 else [(255, 240, 120), (200, 140, 20)]
    shadow = [(20, 20, 60), (20, 30, 20)][theme]
    d = ImageDraw.Draw(img)

    def text(bx, by, s, scale, shade):
        x = bx * 4
        for ch in s:
            for j, row in enumerate(gen_gfx.FONT[ch]):
                for i, c in enumerate(row):
                    if c != '#':
                        continue
                    x0, y0 = x + i * 4 * scale, (by - PIC_Y0 // 4) * 4 + j * 4 * scale
                    sz = 4 * scale
                    if shade:
                        d.rectangle((x0 + 4, y0 + 4, x0 + sz + 3, y0 + sz + 3), fill=shadow)
            x += 4 * 4 * scale
        x = bx * 4
        for ch in s:
            for j, row in enumerate(gen_gfx.FONT[ch]):
                for i, c in enumerate(row):
                    if c != '#':
                        continue
                    x0, y0 = x + i * 4 * scale, (by - PIC_Y0 // 4) * 4 + j * 4 * scale
                    sz = 4 * scale
                    for yy in range(sz):  # 縦の金属の照り（上が明るく、真ん中で一度暗く）
                        t = ((j * sz + yy) / (5 * sz))
                        a = abs(t - 0.45) * 2
                        col = tuple(int(face[0][q] * (1 - a) + face[1][q] * a) for q in range(3))
                        d.line((x0, y0 + yy, x0 + sz - 1, y0 + yy), fill=col)
            x += 4 * 4 * scale

    text(9, 6, 'SILVER STONE', 1, True)
    text(17, 13, 'DROP', 2, True)
    # 端を地の色に戻す（上下 3 行・左右 4 ドット）
    px = img.load()
    for y in range(PIC_H):
        for x in range(256):
            if y < 3 or y >= PIC_H - 3 or x < 4 or x >= 252:
                px[x, y] = bg
    return img


def source(theme):
    p = os.path.join(ROOT, 'assets', 'title', 'theme%d.png' % theme)
    if os.path.exists(p):
        img = Image.open(p).convert('RGB')
        if img.size != (256, PIC_H):
            img = img.resize((256, PIC_H), Image.LANCZOS)
        return img
    return proto(theme)


def main(out, preview=None):
    rows = THEME_ROWS + PIC_H + PAD
    data = bytearray(256 * rows)
    prev = Image.new('RGB', (256 * 2 + 8, PIC_H * 2 + 8))
    for th in range(2):
        src = source(th)
        full = Image.new('RGB', (256, PIC_H + PAD), tuple(c5(v) * 255 // 31 for v in BG3[th]))
        full.paste(src, (0, 0))
        enc = encode(full)
        data[256 * THEME_ROWS * th:256 * THEME_ROWS * th + len(enc)] = enc
        if preview:
            prev.paste(src, (0, th * (PIC_H + 8)))
            prev.paste(decode(enc, 256, PIC_H + PAD).crop((0, 0, 256, PIC_H)), (264, th * (PIC_H + 8)))
    open(out, 'wb').write(data)
    if preview:
        prev.save(preview)
    print('gen_pic: %s（%d バイト）' % (out, len(data)))


if __name__ == '__main__':
    main(*sys.argv[1:])
