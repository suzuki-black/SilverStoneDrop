#!/usr/bin/env python3
"""ASCII8 メガロムを組み立てる（指示書 3章）。

  mkrom.py out.rom boot.ihx res.ihx game.ihx title.ihx pcm.bin

  bank 0      boot.ihx（0x4000〜0x5FFF）
  bank 2-3    res.ihx（0x4000〜0x7FFF）  → 常駐部
  bank 4-5    game.ihx（0x8000〜0xBFFF） → ゲーム
  bank 6-7    title.ihx（0x8000〜0xBFFF）→ タイトル・結果
  bank 8-11   pcm.bin（32KB = 2 セグメント）
  残りは 0xFF。全体 256KB（32 バンク）。番地の並びは src/res/mem.inc と合わせる。
"""
import sys

ROM_SIZE = 256 * 1024


def load_ihx(path, lo, hi, name):
    mem = {}
    for line in open(path):
        line = line.strip()
        if not line.startswith(':'):
            continue
        n = int(line[1:3], 16)
        addr = int(line[3:7], 16)
        typ = int(line[7:9], 16)
        if typ != 0:
            continue
        for i in range(n):
            mem[addr + i] = int(line[9 + i * 2:11 + i * 2], 16)
    if not mem:
        raise SystemExit('%s: 空' % name)
    a0, a1 = min(mem), max(mem)
    if a0 < lo or a1 >= hi:
        raise SystemExit('%s: 範囲外 %04X-%04X（%04X-%04X に収める）' % (name, a0, a1, lo, hi - 1))
    img = bytearray(b'\xFF' * (hi - lo))
    for a, v in mem.items():
        img[a - lo] = v
    print('mkrom: %-6s %04X-%04X  %5d / %5d バイト（残り %d）' % (name, a0, a1, a1 - lo + 1, hi - lo, hi - 1 - a1))
    return bytes(img)


def main(out, boot, res, game, title, pcm):
    rom = bytearray(b'\xFF' * ROM_SIZE)

    def put(bank, data):
        rom[bank * 0x2000:bank * 0x2000 + len(data)] = data

    put(0, load_ihx(boot, 0x4000, 0x6000, 'boot'))
    put(2, load_ihx(res, 0x4000, 0x8000, 'res'))
    put(4, load_ihx(game, 0x8000, 0xC000, 'game'))
    put(6, load_ihx(title, 0x8000, 0xC000, 'title'))
    p = open(pcm, 'rb').read()
    assert len(p) == 0x8000
    put(8, p)
    open(out, 'wb').write(rom)
    print('mkrom: %s（%dKB）' % (out, len(rom) // 1024))


if __name__ == '__main__':
    main(*sys.argv[1:])
