"""GitHub の Social preview（1280x640）を作る: python3 tools/social_preview.py

宝石版と MERGE MODE のタイトル画面（docs/media/）を左右に並べ、帯の文字（gen_gfx.BANDFONT）で説明を書く。
出力は docs/media/social_preview.png。リポジトリの Settings から手で登録する。
"""
import sys
sys.path.insert(0, 'tools')
from PIL import Image
import gen_gfx as g
W, H = 1280, 640
BG = (0, 0, 73)        # 宝石版のタイトルの地の色に近い紺
im = Image.new('RGB', (W, H), BG)
a = Image.open('docs/media/title.png').convert('RGB')        # 640x480（元は 320x240 の 2 倍）
b = Image.open('docs/media/title_merge.png').convert('RGB')
sz = (560, 420)
a = a.resize(sz, Image.NEAREST); b = b.resize(sz, Image.NEAREST)
y0 = 56
im.paste(a, (48, y0)); im.paste(b, (W - 48 - sz[0], y0))
def text(s, y, sc, col):
    w = len(s) * 8 * sc
    x = (W - w) // 2
    px = im.load()
    for ch in s:
        rows = g.BANDFONT.get(ch)
        if rows:
            for j, r in enumerate(rows):
                for i, c in enumerate(r):
                    if c == '#':
                        for yy in range(sc):
                            for xx in range(sc):
                                px[x + i * sc + xx, y + j * sc + yy] = col
        x += 8 * sc
text('FALLING AND MERGING PUZZLE FOR MSX TURBO R', 512, 3, (200, 220, 255))
text('SILVER JEWELS  +  HIDDEN THEME: MERGE MODE', 560, 3, (255, 230, 90))
im.save('docs/media/social_preview.png', optimize=True)
print(im.size)
