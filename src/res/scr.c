/* scr.c — 画面の準備と、裏画面・上の帯・スプライトへの描画の小物（常駐部） */
#include "sys.h"

__sfr __at 0x9A port_pal;

u8 g_sat[4 * 8 + 1];

static const u8 ct1[32] = {
    /* 0x00〜0x1F は使わない文字で、地の色だけ（帯から SCREEN 3 へ切り替えるラインに、名前の表の行 2 の文字 0 と、
       SCREEN 3 の名前の表の文字 0〜31 が見える。sys.s の split_fh）。0x20〜0x3F: 記号・数字は黄色 */
    0x00, 0x00, 0x00, 0x00, 0xE0, 0xE0, 0xE0, 0xE0,
    /* 0x40〜0x5F: 英大文字は青白 */
    0xB0, 0xB0, 0xB0, 0xB0,
    0xE0, 0xE0, 0xE0, 0xE0, 0xE0, 0xE0, 0xE0, 0xE0,
    0xE0, 0xE0, 0xE0, 0xE0, 0xE0, 0xE0, 0xE0, 0xE0, 0xE0, 0xE0, 0xE0, 0xE0,
};

/* パレットをいまのテーマの値にする（テーマを切り替えたあとにも呼ぶ） */
void pal_load(void)
{
    u8 r;
    vdp_reg(16, 0);
    __asm__("di");
    for (r = 0; r < 32; r++)
        port_pal = palette[r];
    __asm__("ei");
}

void scr_init(void)
{
    static u8 row[32];
    u8 r, c;

    vdp_reg(1, 0x22); /* 表示を止める（垂直帰線割込みは残す） */
    vdp_reg(0, 0x00);
    vdp_reg(8, 0x08);
    vdp_reg(9, *(u8 *)0xFFE8 & 0x02); /* 192 ライン。NTSC/PAL は BIOS の値のまま */
    vdp_reg(2, 5);
    vdp_reg(3, 0x60);
    vdp_reg(10, 0);
    vdp_reg(4, 4);
    vdp_reg(5, 0x36);
    vdp_reg(11, 0);
    vdp_reg(6, 7);
    vdp_reg(7, 0x00);
    vdp_reg(14, 0);
    vdp_reg(23, 0);
    vdp_reg(25, 0);

    pal_load();

    g_len = 0x4000;
    vram_fill(0, 0);

    g_len = 2048; /* 文字は BIOS のフォント（CGTABL） */
    vram_write(VR_FONT, (const u8 *)*(u16 *)0x0004);
    { /* 帯の文字のうち、英字・数字・いくつかの記号を太い形に差し替える（tools/gen_gfx.py の BANDFONT） */
        const u8 *p = band_font;
        g_len = 8;
        while (*p) {
            vram_write(VR_FONT + *p * 8, p + 1);
            p += 9;
        }
    }

    g_len = 32; /* SCREEN 3 のパターンネーム: 行 r = (r >> 2) * 32 + 列 */
    for (r = 0; r < 24; r++) {
        for (c = 0; c < 32; c++)
            row[c] = (u8)((r >> 2) * 32 + c);
        vram_write(VR_PNT3 + r * 32, row);
    }
    g_len = 768;
    vram_fill(VR_PNT1, ' ');
    g_len = 32; /* 帯の次の行（行 2）は文字 0（切り替えのラインに見える。上の ct1） */
    vram_fill(VR_PNT1 + 64, 0);
    /* タイトルの絵の帯へ切り替える途中に見える名前の表（VR_BLANK = 0xFC00。sys.s の split_fh）。全部空白 */
    vdp_reg(14, 3);
    g_len = 1024; /* R#23 を動かしているあいだも空白が見えるよう、表の 32 行ぶん全部 */
    vram_fill(0x3C00, ' ');
    vdp_reg(14, 0);
    g_len = 32;
    vram_write(VR_CT1, ct1);

    spr_clear();
    spr_flush();
}

void bb_rect(u8 x, u8 y, u8 w, u8 h)
{
    u8 i, j;
    for (j = 0; j < h; j++)
        for (i = 0; i < w; i++)
            bb_plot(POS(x + i, y + j), g_pen);
}

void bb_text(u8 x, u8 y, const char *s)
{
    u8 i, j, bits;
    const u8 *f;
    while (*s) {
        u8 ch = (u8)*s++;
        if (ch >= 'a' && ch <= 'z')
            ch -= 32;
        if (ch < 0x20 || ch >= 0x60)
            ch = ' ';
        f = bfont + (ch - 0x20) * 5;
        for (j = 0; j < 5; j++) {
            bits = f[j];
            for (i = 0; i < 3; i++)
                if (bits & (4 >> i))
                    bb_plot(POS(x + i, y + j), g_pen);
        }
        x += 4;
    }
}

void bb_icon(u8 x, u8 y, u8 stage)
{
    u8 body = stone_icon[stage * 2], fr = stone_icon[stage * 2 + 1];
    g_pen = fr;
    bb_rect(x, y, 3, 3);
    bb_plot(POS(x + 1, y + 1), body);
    if (stage < 2) { /* 枠の無い小さな石は角を落とす */
        bb_plot(POS(x, y), 0);
        bb_plot(POS(x + 2, y), 0);
        bb_plot(POS(x, y + 2), 0);
        bb_plot(POS(x + 2, y + 2), 0);
    }
}

void band_text(u8 x, u8 y, const char *s)
{
    u8 n = 0;
    while (s[n])
        n++;
    g_len = n;
    vram_write(VR_PNT1 + y * 32 + x, s);
}

void band_num(u8 x, u8 y, u32 v, u8 digits)
{
    static char buf[7];
    u8 i = digits;
    buf[i] = 0;
    while (i) {
        buf[--i] = (char)('0' + v % 10);
        v /= 10;
    }
    band_text(x, y, buf);
}

void spr_clear(void)
{
    u8 i;
    for (i = 0; i < 8; i++)
        g_sat[i * 4] = 0xD1; /* 画面の外 */
    g_sat[32] = 0xD0;            /* 終わりの印 */
}

void spr_flush(void)
{
    g_len = sizeof(g_sat);
    vram_write(VR_SAT, g_sat);
}

void spr_pattern(u8 no, const u8 *p32)
{
    g_len = 32;
    vram_write(VR_SPG + no * 32, p32);
}
