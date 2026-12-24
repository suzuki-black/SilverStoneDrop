/* boom.c — 竜どうしの対消滅の見せ場（docs/決定記録.md 2026-12-25）
 *
 * ゲームの区画に空きが無いので、タイトルの区画に置く。ゲームを止めたまま boom_run()（main.c）から呼ばれ、終わったらゲームが画面を作り直す。
 * ★ページ3 のゲームの変数（物理の配列など）が生きているので、static の変数を持たない（build/boom.rel の _DATA は 0 バイト）。
 *
 *   A 溜め: 止まった画面が暗くなり、2 つの竜の間から光の筋が 1 本ずつ漏れる。音が上がっていく
 *   B 爆発: 白い光が広がって画面を覆う
 *   C 乱舞: 画面いっぱいの渦（MERGE MODE は四角いトンネル）が外へ流れる。大きな文字と点
 *   D 収束: 中心から闇が広がり、ゲームへ戻る
 * 白く光るのは B の 1 回だけで、C の色はなめらかに流す（画面全体を速く点滅させない）
 */
#include "../res/sys.h"
#include "music.h"

#define NCYC 12
#define PATTERN 16 /* ring() の色: 渦の模様 */

/* 流す色の番号。上の帯が使う 0・11・14 と、文字に使う 15 は動かさない */
static const u8 cyc[NCYC] = { 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 12, 13 };
#define RGB(r, g, b) (r) << 4 | (b), (g)
static const u8 hue[NTHEME][NCYC * 2] = {
    { RGB(7, 0, 0), RGB(7, 3, 0), RGB(7, 5, 0), RGB(7, 7, 0), RGB(3, 7, 0), RGB(0, 7, 3),
      RGB(0, 7, 7), RGB(0, 4, 7), RGB(1, 1, 7), RGB(4, 0, 7), RGB(7, 0, 7), RGB(7, 0, 3) },
    { RGB(0, 3, 1), RGB(0, 5, 1), RGB(1, 6, 2), RGB(3, 7, 3), RGB(6, 7, 5), RGB(3, 7, 6),
      RGB(2, 5, 7), RGB(2, 3, 7), RGB(4, 2, 7), RGB(5, 1, 6), RGB(4, 0, 4), RGB(2, 1, 3) },
};
static const s8 cos32[32] = { /* 32 方向の cos × 16 */
    16, 16, 15, 13, 11, 9, 6, 3, 0, -3, -6, -9, -11, -13, -15, -16,
    -16, -16, -15, -13, -11, -9, -6, -3, 0, 3, 6, 9, 11, 13, 15, 16,
};
static const char *const words[NTHEME][2] = { { "TWIN", "DRAGONS!" }, { "ALL", "SHIPPED!" } };

__sfr __at 0x9A port_pal;

static void pal_out(const u8 *p)
{
    u8 i;
    vdp_reg(16, 0);
    __asm__("di");
    for (i = 0; i < 32; i++)
        port_pal = *p++;
    __asm__("ei");
}

/* 元の色を k/8 の明るさにする。光の筋（4・14）と帯の文字（11）はそのまま。k = 1 のときは 15 を爆発の白にする */
static void pal_dim(u8 k)
{
    u8 buf[32], i;
    for (i = 0; i < 32; i++) {
        u8 c = i >> 1, v = palette[i];
        if (c != 4 && c != 11 && c != 14)
            v = (u8)(((v >> 4) * k >> 3) << 4) | (u8)((v & 15) * k >> 3);
        buf[i] = v;
    }
    if (k == 1) {
        buf[30] = 0x77;
        buf[31] = 7;
    }
    pal_out(buf);
}

/* 渦の色を ph だけ外へ流す。15 は白、0 は黒にする */
static void pal_cycle(u8 ph)
{
    u8 buf[32], i, k = (NCYC - ph) * 2;
    const u8 *h = hue[g_theme];
    for (i = 0; i < 32; i++)
        buf[i] = palette[i];
    for (i = 0; i < NCYC; i++) {
        u8 c = cyc[i] * 2;
        if (k >= NCYC * 2)
            k -= NCYC * 2;
        buf[c] = h[k];
        buf[c + 1] = h[k + 1];
        k += 2;
    }
    buf[0] = buf[1] = 0;
    buf[30] = 0x77;
    buf[31] = 7;
    pal_out(buf);
}

static u8 root(u16 v) /* 整数の平方根（127 まで） */
{
    u8 r = 0, b = 0x40;
    while (b) {
        u8 t = r | b;
        if ((u16)t * t <= v)
            r = t;
        b >>= 1;
    }
    return r;
}

/* 中心のまわりの向き（0〜47） */
static u8 angle(s8 dx, s8 dy)
{
    u8 ax = dx < 0 ? -dx : dx, ay = dy < 0 ? -dy : dy, o;
    if (ax >= ay)
        o = ax ? (u8)(ay * 6) / ax : 0;
    else
        o = 12 - (u8)(ax * 6) / ay;
    if (dx < 0)
        o = 24 - o;
    return dy < 0 ? 48 - o : o;
}

/* 半径 r の、太さ 1 ブロックの輪を画面全体に描く。r を 0 から 1 ずつ増やすと隙間なく埋まる。MERGE MODE では四角 */
static void ring(u16 c, u8 r, u8 col)
{
    s16 cx = (u8)c, cy = c >> 8;
    u8 y;
    for (y = 0; y < 48; y++) {
        s16 dy = y - cy, x, xb;
        s16 ho, hi = -1; /* 中心から hi 以内は、内側の輪が塗ってある */
        u8 ady = (u8)(dy < 0 ? -dy : dy);
        if (ady > r)
            continue;
        if (g_theme) {
            ho = r;
            if (ady < r)
                hi = r - 1;
        } else {
            u16 q = (u16)ady * ady;
            ho = root((u16)r * r + r - q);
            if (ady < r)
                hi = root((u16)r * r - r - q);
        }
        x = cx - ho;
        if (x < 0)
            x = 0;
        xb = cx + ho;
        if (xb > 63)
            xb = 63;
        for (; x <= xb; x++) {
            u8 v = col;
            if (hi >= 0 && x >= cx - hi && x <= cx + hi) {
                x = cx + hi;
                continue;
            }
            if (col == PATTERN) {
                v = r >> 1;
                if (!g_theme)
                    v += angle((s8)(x - cx), (s8)dy);
                v = cyc[v % NCYC];
            }
            bb_plot(POS((u8)x, y), v);
        }
    }
}

/* 中心から向き k（0〜31）へ、画面の端まで光の筋を描く。先ほど太い */
static void ray(u16 c, u8 k, u8 col)
{
    s16 x = (s16)(u8)c * 16 + 8, y = (s16)(c >> 8) * 16 + 8;
    s8 vx = cos32[k], vy = cos32[(k + 24) & 31];
    u8 t = 0, i, w;
    while (x >= 0 && x < 64 * 16 && y >= 0 && y < 48 * 16) {
        u8 bx = (u8)(x >> 4), by = (u8)(y >> 4);
        w = 1 + (t >> 4);
        for (i = 0; i < w; i++) { /* 横向きの筋は縦に、縦向きの筋は横に太らせる */
            if ((k + 4) & 8) {
                if (bx + i < 64)
                    bb_plot(POS(bx + i, by), col);
            } else if (by + i < 48) {
                bb_plot(POS(bx, by + i), col);
            }
        }
        x += vx;
        y += vy;
        t++;
    }
}

/* 2 倍の大きさの文字を、黒い縁取りつきで横の真ん中に描く */
static void big_text(u8 y, const char *s, u8 col)
{
    u8 n = 0, x0, pass, k, i, j;
    while (s[n])
        n++;
    x0 = 33 - n * 4;
    for (pass = 0; pass < 2; pass++) {
        g_pen = pass ? col : 0;
        for (k = 0; k < n; k++) {
            const u8 *f = bfont + (u8)(s[k] - 0x20) * 5;
            for (j = 0; j < 5; j++)
                for (i = 0; i < 3; i++)
                    if (f[j] & (4 >> i)) {
                        u8 x = x0 + k * 8 + i * 2, yy = y + j * 2;
                        if (pass)
                            bb_rect(x, yy, 2, 2);
                        else
                            bb_rect(x - 1, yy - 1, 4, 4);
                    }
        }
    }
}

static void quake(u8 a)
{
    g_shake_a = a;
    g_shake_t = a * 4;
}

/* c: 中心（ブロック、x | y << 8）、pts: 入った点 */
void boom_scene(u16 c, u16 pts)
{
    char num[8];
    u8 f, r, k, ph = 0;

    spr_clear();
    spr_flush();

    /* A 溜め */
    for (f = 0; f < 64; f++) {
        wait_frame();
        if (!(f & 7)) {
            k = f >> 3;
            if (k < 6)
                pal_dim(7 - k);
            sfx_play(SFX_MERGE11 - k);
            quake(1 + (k >> 1));
            ring(c, k >> 1, 4);
        }
        if (!(f & 1)) { /* 32 方向を、とびとびの順に */
            k = (u8)(f >> 1) * 13 & 31;
            ray(c, k, (k & 1) ? 14 : 4);
        }
        present(1);
    }

    /* B 爆発 */
    pal_dim(1);
    quake(6);
    pcm_play(PCM_BURNER);
    for (r = 0; r < 80;) {
        wait_frame();
        for (k = 0; k < 5; k++)
            ring(c, r++, 15);
        present(1);
    }

    /* C 乱舞 */
    for (r = 0; r < 80;) {
        wait_frame();
        pal_cycle(ph);
        if (++ph == NCYC)
            ph = 0;
        for (k = 0; k < 4; k++)
            ring(c, r++, PATTERN);
        present(1);
    }
    r = 7;
    num[r] = 0;
    if (theme_par[1])
        num[--r] = (char)theme_par[1];
    do {
        num[--r] = (char)('0' + pts % 10);
        pts /= 10;
    } while (pts && r > 1);
    num[--r] = '+';
    for (f = 0; f < 170; f++) {
        wait_frame();
        if (!(f & 1)) {
            pal_cycle(ph);
            if (++ph == NCYC)
                ph = 0;
        }
        if (f == 4 || f == 24 || f == 48) {
            if (f == 48)
                big_text(36, num + r, 14);
            else
                big_text(f == 4 ? 8 : 21, words[g_theme][f == 24], 15);
            quake(f == 48 ? 6 : 5);
            sfx_play(SFX_BONUS);
        }
        if (f == 49) /* 点の文字が見えたところで、金床の一撃（鳴るあいだ画面は止まる） */
            pcm_play(PCM_ANVIL);
        if (f == 90 || f == 130) {
            quake(3);
            sfx_play(SFX_BONUS);
        }
        if (!(f & 3)) { /* 星が 8 つ、代わる代わるまたたく */
            u8 *p = g_sat + ((f >> 2) & 7) * 4;
            p[0] = 18 + (rnd8() & 127);
            p[1] = rnd8() % 240;
            p[2] = 0;
            p[3] = (f & 4) ? 15 : 14;
            p = g_sat + (((f >> 2) + 3) & 7) * 4; /* 少し前に出した星は小さいコマに */
            p[2] = 4;
            spr_flush();
        }
        present(1);
    }

    /* D 収束 */
    spr_clear();
    spr_flush();
    for (r = 0; r < 78; r += 3) {
        wait_frame();
        pal_cycle(ph);
        if (++ph == NCYC)
            ph = 0;
        for (k = 0; k < 3; k++) {
            if (r + k >= 3)
                ring(c, r + k - 3, 0);
            ring(c, r + k, 14);
        }
        present(1);
    }
    bb_fill(0);
    for (k = 0; k < 2; k++) {
        wait_frame();
        present(1);
    }
    pal_load();
}
