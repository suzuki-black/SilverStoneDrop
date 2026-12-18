#!/usr/bin/env python3
"""受け取ったタイトルの絵（大きな絵）を、タイトルの絵の帯（横 256 × 縦 84）に合わせる（docs/決定記録.md 2026-12-18）。

  prep_title.py 元の絵 テーマ(0/1) 出力.png [fit|fill] [y0 y1]

- 地の色を合わせる: 元の絵の地（四隅などの平均）を、ゲームの地の色（tools/gen_pic.py の BG3）へずらす。
  明るい所ほどずらさない（ロゴや石の色は変えない）。
- 中身の範囲（地と違う所）を探して切り出す。y0 y1 を渡すと、縦はその範囲にする。
- fit: 中身が全部入るように縮める（横に余りが出る）。fill: 横いっぱいに縮め、はみ出した上下を切る。
- 端の 4 ドットは地の色そのもの、その内側 4 ドットで地の色へなじませる（依頼書の決まり）。
出力は tools/gen_pic.py が読む assets/title/theme0.png・theme1.png。
"""
import sys

from PIL import Image

import gen_pic

W, H = 256, gen_pic.PIC_H
EDGE = 4   # 地の色そのものにする幅
FADE = 4   # その内側で、地の色へなじませる幅


def lum(c):
    return c[0] * 0.3 + c[1] * 0.59 + c[2] * 0.11


def main(src, theme, out, mode='fit', y0=None, y1=None):
    theme = int(theme)
    target = tuple(gen_pic.c5(v) * 255 // 31 for v in gen_pic.BG3[theme])
    im = Image.open(src).convert('RGB')
    w, h = im.size
    corners = [im.getpixel(p) for p in [(5, 5), (w - 6, 5), (5, h - 6), (w - 6, h - 6), (w // 2, 30), (w // 2, h - 30)]]
    bg = tuple(sum(c[i] for c in corners) // len(corners) for i in range(3))

    # 地の色を合わせる
    lb = lum(bg)
    px = im.load()
    for y in range(h):
        for x in range(w):
            c = px[x, y]
            k = max(0.0, min(1.0, 1 - (lum(c) - lb) / 80))
            px[x, y] = tuple(max(0, min(255, round(c[i] + (target[i] - bg[i]) * k))) for i in range(3))

    # 中身の範囲
    def far(c):
        return sum(abs(a - b) for a, b in zip(c, target)) > 40
    rows = [y for y in range(h) if sum(far(px[x, y]) for x in range(0, w, 4)) > 3]
    cols = [x for x in range(w) if sum(far(px[x, y]) for y in range(0, h, 4)) > 3]
    bx0, bx1 = cols[0], cols[-1] + 1
    by0, by1 = (int(y0), int(y1)) if y0 is not None else (rows[0], rows[-1] + 1)
    box = im.crop((bx0, by0, bx1, by1))

    iw, ih = W - 2 * EDGE, H - 2 * EDGE
    if mode == 'fill':
        s = iw / box.width
    else:
        s = min(iw / box.width, ih / box.height)
    sw, sh = max(1, round(box.width * s)), max(1, round(box.height * s))
    small = box.resize((sw, sh), Image.LANCZOS)
    canvas = Image.new('RGB', (W, H), target)
    canvas.paste(small, ((W - sw) // 2, (H - sh) // 2))

    # 端を地の色へ
    cp = canvas.load()
    for y in range(H):
        for x in range(W):
            d = min(x, y, W - 1 - x, H - 1 - y)
            if d < EDGE:
                cp[x, y] = target
            elif d < EDGE + FADE:
                a = (d - EDGE + 1) / (FADE + 1)
                c = cp[x, y]
                cp[x, y] = tuple(round(target[i] + (c[i] - target[i]) * a) for i in range(3))
    canvas.save(out)
    print('prep_title: %s → %s（%s、元の範囲 %d,%d-%d,%d、縮めた大きさ %dx%d）' % (src, out, mode, bx0, by0, bx1, by1, sw, sh))


if __name__ == '__main__':
    main(*sys.argv[1:])
