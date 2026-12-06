/* title.c — タイトル画面と結果（ランキング）。ページ2 のオーバーレイ（SEG_TITLE、指示書 4.4） */
#include "../res/sys.h"
#include "music.h"

extern const u8 *const stone_gfx[12 * 8]; /* [段階][いぶし 4][位置の偶奇]（常駐部） */

static u8 in_prev;

/* キーボードの A・B キー（行 2 の bit6・bit7）。隠しコマンドの B A に使う（input_read は読まない） */
__sfr __at 0xA9 port_a9;
__sfr __at 0xAA port_aa;
#define K_A 0x40
#define K_B 0x80
static u8 key_ab(void)
{
    u8 v;
    __asm__("di");
    port_aa = (port_aa & 0xF0) | 2;
    v = (u8)~port_a9;
    __asm__("ei");
    return v & (K_A | K_B);
}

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

/* タイトルの絵（ブロックの画面）を描いて pic に取っておく。テーマを替えたら描き直す */
static u8 pic[1536];

static void stones_row(u8 y)
{
    u8 i, x = 3;
    for (i = 1; i <= 8; i++) { /* 進化の並び（1〜8 段階目）を下にそろえて */
        u8 d = stone_diam[i - 1];
        stone_at(i, x, y - d);
        x += d + 1;
    }
    for (i = 0; i < 64; i++)
        bb_plot(POS(i, y + 1), 1);
}

static void title_pic(void)
{
    g_pen = 0;
    bb_rect(0, 0, 64, 48);
    g_pen = 2;
    bb_text(9, 6, "SILVER STONE");
    big_text(17, 13, "DROP", 2, 3);
    stones_row(45);
    {
        u8 *d = pic;
        const u8 *s = backbuf;
        u16 n = 1536;
        while (n--)
            *d++ = *s++;
    }
}

static void title_band(void)
{
    band_clear();
    band_text(1, 0, "HI-SCORE");
    band_num(10, 0, g_rank[0], 6);
    band_text(18, 0, "MSX turbo R");
}

/* 隠しのコンフィグ画面（タイトルで隠しコマンド。docs/決定記録.md 2026-12-06）。
   項目を上下で選ぶメニュー。項目を足すときは CF_ の番号と cf_label に足し、左右・決定の処理を書く
   （サウンドテストなどを後で足す予定）。最後の項目 EXIT かエスケープでタイトルへ戻る */
enum { CF_THEME, CF_EXIT, CF_N };
static const char *const cf_label[CF_N] = {"THEME", "EXIT"};
static const u8 cf_y[CF_N] = {14, 31};

static void config_main(void)
{
    u16 t;
    u8 e, cur = 0, redraw = 1;
    band_clear();
    band_text(1, 0, "UP/DOWN:SELECT LEFT/RIGHT:SET");
    band_text(1, 1, "SPACE:OK  ESC:BACK");
    in_prev = 0xFF;
    for (t = 0;; t++) {
        u8 in;
        wait_frame();
        in = input_read();
        e = in & ~in_prev;
        in_prev = in;
        if (e & (IN_UP | IN_DOWN)) {
            cur = (e & IN_DOWN) ? (cur + 1 == CF_N ? 0 : cur + 1) : (cur ? cur - 1 : CF_N - 1);
            sfx_play(SFX_PAUSE);
            redraw = 1;
        }
        if (cur == CF_THEME && (e & (IN_LEFT | IN_RIGHT | IN_A))) {
            u8 th = g_theme + ((e & IN_LEFT) ? NTHEME - 1 : 1);
            if (th >= NTHEME)
                th -= NTHEME;
            theme_set(th);
            pal_load();
            sfx_play(SFX_PAUSE);
            redraw = 1;
        }
        if ((e & IN_ESC) || (cur == CF_EXIT && (e & IN_A)))
            break;
        if (redraw) {
            u8 i, n = 0;
            while (n < 12 && theme_name[n])
                n++;
            g_pen = 0;
            bb_rect(0, 0, 64, 48);
            g_pen = 2;
            bb_text(20, 5, "CONFIG");
            for (i = 0; i < CF_N; i++) {
                g_pen = i == cur ? 14 : 3;
                if (i == cur)
                    bb_text(2, cf_y[i], ">");
                bb_text(8, cf_y[i], cf_label[i]);
            }
            g_pen = cur == CF_THEME ? 14 : 3;
            bb_text(30 - n * 2, cf_y[CF_THEME] + 8, "<");
            bb_text(34 - n * 2, cf_y[CF_THEME] + 8, theme_name);
            bb_text(34 + n * 2, cf_y[CF_THEME] + 8, ">");
            stones_row(45);
            redraw = 0;
            t = 0;
        }
        present(t < 2 ? 2 : 1);
    }
}

static void title_main(void)
{
    static const u8 secret_cmd[10] = {IN_UP, IN_UP, IN_DOWN, IN_DOWN, IN_LEFT, IN_RIGHT, IN_LEFT, IN_RIGHT, K_B, K_A};
    u16 t;
    u8 kn = 0, prev = 0xFF, voiced = 0;
    title_pic();
    title_band();
    copyright_on();
    in_prev = 0xFF;
    for (t = 0;; t++) {
        u8 in, key;
        wait_frame();
        if (t == 3 && !voiced) { /* 画面が出そろってから声、続けて BGM（PCM のあいだは BGM も止まるので先に鳴らす） */
            pcm_play(PCM_VOICE);
            bgm_play(1);
            voiced = 1;
        }
        bb_copy(pic);
        if ((t & 31) == 0) /* 帯の 2 行目で点滅（DROP の下は著作権表示に使う） */
            band_text(9, 1, (t & 32) ? "PUSH SPACE KEY" : "              ");
        present(t < 2 ? 2 : 1);
        /* 隠しコマンド（上上下下左右左右 B A。B と A はキーボードの B キー・A キー。作者の他の作品と同じ） */
        in = (input_read() & (IN_UP | IN_DOWN | IN_LEFT | IN_RIGHT | IN_A)) | key_ab();
        key = in & ~prev & (IN_UP | IN_DOWN | IN_LEFT | IN_RIGHT | K_A | K_B);
        prev = in;
        if (key) {
            if (key == secret_cmd[kn])
                kn++;
            else
                kn = key == secret_cmd[0];
            if (kn == sizeof(secret_cmd)) {
                kn = 0;
                copyright_off();
                config_main();
                title_pic();
                title_band();
                copyright_on();
                prev = 0xFF;
                t = 0xFFFF; /* 次は t = 0（画面を全部送り直す） */
                continue;
            }
        }
        if (in & ~in_prev & IN_A)
            break;
        in_prev = in;
    }
    rnd_seed(g_tick ^ timer_now());
    bgm_play(0);
    copyright_off();
    band_clear();
}

static void result_main(void)
{
    static const char *const ord[5] = {"1ST", "2ND", "3RD", "4TH", "5TH"};
    static char num[7];
    u16 t;
    u8 i;
    band_clear();
    band_text(1, 0, "YOUR SCORE");
    band_num(12, 0, g_last_score, 6);
    in_prev = 0xFF;
    for (t = 0; t < 600; t++) {
        wait_frame();
        g_pen = 0;
        bb_rect(0, 0, 64, 48);
        g_pen = 2;
        bb_text(30, 6, "RANKING");
        for (i = 0; i < 5; i++) {
            u32 v = g_rank[i];
            u8 k;
            for (k = 6; k; k--) {
                num[k - 1] = (char)('0' + v % 10);
                v /= 10;
            }
            num[6] = 0;
            if (i == g_rank_new && (t & 16))
                continue;
            g_pen = i == g_rank_new ? 14 : (i == 0 ? 11 : 3);
            bb_text(26, 14 + i * 7, ord[i]);
            bb_text(40, 14 + i * 7, num);
        }
        stone_at(12, 2, 22);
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
