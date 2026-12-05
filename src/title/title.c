/* title.c — タイトル画面と結果（ランキング）。ページ2 のオーバーレイ（SEG_TITLE、指示書 4.4） */
#include "../res/sys.h"
#include "music.h"

extern const u8 *const stone_gfx[11 * 8]; /* [段階][いぶし 4][位置の偶奇]（常駐部） */

static u8 in_prev;

static void stone_at(u8 s, u8 x, u8 y)
{
    bb_stone(stone_gfx[(s - 1) * 8 + (x & 1)], POS(x, y));
}

/* 2 倍の大きさのブロック文字 */
static void big_text(u8 x, u8 y, const char *s, u8 c1, u8 c2)
{
    u8 i, j, bits;
    while (*s) {
        const u8 *f = bfont + ((u8)*s++ - 0x20) * 5;
        for (j = 0; j < 5; j++) {
            bits = f[j];
            for (i = 0; i < 3; i++) {
                if (bits & (4 >> i)) {
                    g_pen = c2; /* 影 */
                    bb_rect(x + i * 2 + 1, y + j * 2 + 1, 2, 2);
                    g_pen = c1;
                    bb_rect(x + i * 2, y + j * 2, 2, 2);
                }
            }
        }
        x += 8;
    }
}

static void band_clear(void)
{
    band_text(0, 0, "                                ");
    band_text(0, 1, "                                ");
}

static u8 pressed(void)
{
    u8 in = input_read();
    u8 e = in & ~in_prev;
    in_prev = in;
    return e & IN_A;
}

/* 著作権表示: DROP と石の絵の間に、2 倍に拡大したスプライト 3 枚（96×32 ドット）で出す。
 *   ブロックの文字（1 文字 4 ブロック幅）では 1 行に収まらないので、半分の細かさのスプライトで描く */
#define CP_X 80   /* 左端（ドット） */
#define CP_Y 104  /* 上端（ドット）。DROP の影の下（96）と石の絵の上（140）の間 */
#define CP_COL 2  /* SILVER STONE と同じ銀 */
static u8 cpat[96];
static const u8 cp_mark[7] = {0x7C, 0x82, 0xBA, 0xA2, 0xBA, 0x82, 0x7C}; /* ©（7×7） */

static void cp_plot(u8 x, u8 y)
{
    cpat[(x >> 4) * 32 + ((x >> 3) & 1) * 16 + y] |= 0x80 >> (x & 7);
}

static void cp_text(u8 x, u8 y, const char *s)
{
    u8 i, j, bits;
    while (*s) {
        const u8 *f = bfont + ((u8)*s++ - 0x20) * 5;
        for (j = 0; j < 5; j++) {
            bits = f[j];
            for (i = 0; i < 3; i++)
                if (bits & (4 >> i))
                    cp_plot(x + i, y + j);
        }
        x += 4;
    }
}

static void copyright_on(void)
{
    u8 i, j;
    for (i = 0; i < 96; i++)
        cpat[i] = 0;
    for (j = 0; j < 7; j++)
        for (i = 0; i < 7; i++)
            if (cp_mark[j] & (0x80 >> i))
                cp_plot(11 + i, j);
    cp_text(21, 1, "2026");
    cp_text(0, 9, "SUZUKI-BLACK");
    spr_clear();
    for (i = 0; i < 3; i++) {
        u8 *p = g_sat + i * 4;
        spr_pattern(i, cpat + i * 32);
        p[0] = CP_Y - 1;
        p[1] = CP_X + i * 32;
        p[2] = i * 4;
        p[3] = CP_COL;
    }
    spr_flush();
    g_r1x = 1; /* 次の割り込みから拡大 */
}

static void copyright_off(void)
{
    g_r1x = 0;
    spr_clear();
    spr_flush();
}

static void title_main(void)
{
    static u8 pic[1536];
    u16 t;
    u8 i, x;
    g_pen = 0;
    bb_rect(0, 0, 64, 48);
    g_pen = 2;
    bb_text(9, 6, "SILVER STONE");
    big_text(17, 13, "DROP", 2, 3);
    /* 進化の並び（1〜8 段階目）を下にそろえて */
    x = 3;
    for (i = 1; i <= 8; i++) {
        u8 d = stone_diam[i - 1];
        stone_at(i, x, 45 - d);
        x += d + 1;
    }
    for (i = 0; i < 64; i++)
        bb_plot(POS(i, 46), 1);
    {
        u8 *d = pic;
        const u8 *s = backbuf;
        u16 n = 1536;
        while (n--)
            *d++ = *s++;
    }
    band_clear();
    band_text(1, 0, "HI-SCORE");
    band_num(10, 0, g_rank[0], 5);
    band_text(18, 0, "MSX turbo R");
    copyright_on();
    in_prev = 0xFF;
    for (t = 0;; t++) {
        wait_frame();
        if (t == 3) { /* 画面が出そろってから声、続けて BGM（PCM のあいだは BGM も止まるので先に鳴らす） */
            pcm_play(PCM_VOICE);
            bgm_play(1);
        }
        bb_copy(pic);
        if ((t & 31) == 0) /* 帯の 2 行目で点滅（DROP の下は著作権表示に使う） */
            band_text(9, 1, (t & 32) ? "PUSH SPACE KEY" : "              ");
        present(t < 2 ? 2 : 1);
        if (pressed())
            break;
    }
    rnd_seed(g_tick ^ timer_now());
    bgm_play(0);
    copyright_off();
    band_clear();
}

static void result_main(void)
{
    static const char *const ord[5] = {"1ST", "2ND", "3RD", "4TH", "5TH"};
    static char num[6];
    u16 t;
    u8 i;
    band_clear();
    band_text(1, 0, "YOUR SCORE");
    band_num(12, 0, g_last_score, 5);
    in_prev = 0xFF;
    for (t = 0; t < 600; t++) {
        wait_frame();
        g_pen = 0;
        bb_rect(0, 0, 64, 48);
        g_pen = 2;
        bb_text(30, 6, "RANKING");
        for (i = 0; i < 5; i++) {
            u16 v = g_rank[i];
            u8 k;
            for (k = 5; k; k--) {
                num[k - 1] = (char)('0' + v % 10);
                v /= 10;
            }
            num[5] = 0;
            if (i == g_rank_new && (t & 16))
                continue;
            g_pen = i == g_rank_new ? 14 : (i == 0 ? 11 : 3);
            bb_text(26, 14 + i * 7, ord[i]);
            bb_text(40, 14 + i * 7, num);
        }
        stone_at(11, 2, 22);
        present(t < 2 ? 2 : 1);
        if (t > 30 && pressed())
            break;
    }
    band_clear();
}

void mod_main(void)
{
    title_main();
}

void mod_sub(void)
{
    result_main();
}
