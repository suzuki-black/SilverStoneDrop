/* main.c — 起動後の流れ（常駐部）
 *
 * 場面ごとにページ2 のセグメントを入れ替える（指示書 4.4。入れ替えは画面の切り替えのときだけ）:
 *   タイトル（SEG_TITLE の 0x8000）→ ゲーム（SEG_GAME の 0x8000）→ 結果・ランキング（SEG_TITLE の 0x8003）→ …
 */
#include "sys.h"

u32 g_score, g_last_score;
u32 g_rank[5];
u8 g_rank_new;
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

static void rank_insert(u32 s)
{
    u8 i, j;
    g_rank_new = 0xFF;
    for (i = 0; i < 5; i++) {
        if (s > g_rank[i]) {
            for (j = 4; j > i; j--)
                g_rank[j] = g_rank[j - 1];
            g_rank[i] = s;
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
