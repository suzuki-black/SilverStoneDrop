/* main.c — 起動後の流れ（常駐部）
 *
 * 場面ごとにページ2 のセグメントを入れ替える（指示書 4.4。入れ替えは画面の切り替えのときだけ）:
 *   タイトル（SEG_TITLE の 0x8000）→ ゲーム（SEG_GAME の 0x8000）→ 結果・ランキング（SEG_TITLE の 0x8003）→ …
 */
#include "sys.h"

u32 g_score, g_last_score;
u8 g_easy;
u32 g_rank[2][5];
u8 g_rank_new;
char g_rank_name[2][5][3];
char g_name[3];
u8 g_best; /* 今回のゲームでいちばん大きく育てた石の段階（1〜12。結果の画面に出す） */
static u16 rnd_s = 0xACE1;

void rnd_seed(u16 s)
{
    rnd_s = s ? s : 0xACE1;
}

u8 rnd8(void)
{
    u16 x = rnd_s;
    x ^= x << 7;
    x ^= x >> 9;
    x ^= x << 8;
    rnd_s = x;
    return (u8)x;
}

/* 竜どうしの対消滅の見せ場（src/title/boom.c）。ゲームの途中でタイトルの区画に替えて流し、ゲームの区画に戻す */
void boom_run(u16 c, u16 pts)
{
    seg2(SEG_TITLE);
    MOD_BOOM(c, pts);
    seg2(SEG_GAME);
}

static void rank_insert(u32 s)
{
    u8 i, j;
    u32 *r = g_rank[g_easy];
    g_rank_new = 0xFF;
    for (i = 0; i < 5; i++) {
        if (s > r[i]) {
            for (j = 4; j > i; j--)
                r[j] = r[j - 1];
            r[i] = s;
            g_rank_new = i;
            return;
        }
    }
}

void main(void)
{
    sys_install();
    theme_set(0); /* テーマの塊のうちページ3 の B は起動時には空なので、必ず写す */
    scr_init();
    snd_init();
    vdp_split_on();
    g_snd_on = 1;
    {   /* ランキングの初期値: 5 位 1000 点から 1000 点ずつ、1 位 5000 点（作者の指定 2026-12-18）。難易度ごとに同じ値。
           名前は MSX にまつわる 3 文字（同 2026-12-25） */
        static const char nm[] = "MSXVDPPSGDOSROM";
        u8 i;
        for (i = 0; i < 5; i++)
            g_rank[0][i] = g_rank[1][i] = (u32)(5 - i) * 1000;
        for (i = 0; i < 15; i++)
            g_rank_name[0][0][i] = g_rank_name[1][0][i] = nm[i];
    }
    for (;;) {
        seg2(SEG_TITLE);
        MOD_MAIN();
        seg2(SEG_GAME);
        MOD_MAIN();
        rank_insert(g_last_score);
        seg2(SEG_TITLE);
        MOD_SUB();
    }
}
