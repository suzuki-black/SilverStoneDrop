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

/* タイトルの絵（ブロックの画面）を描いて pic に取っておく。テーマを替えたら描き直す */
static u8 pic[1536];

/* 進化の並び（1〜n 段階目）を、左端 x から下にそろえて並べ、下に床を引く */
static void stones_row(u8 x, u8 y, u8 n)
{
    u8 i;
    for (i = 1; i <= n; i++) {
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
    /* ロゴは絵の帯（ライン 16〜99、SCREEN 12。tools/gen_pic.py）にある。ここ（SCREEN 3）は石の列だけ */
    stones_row(3, 41, 8); /* 床をライン 168〜171 に。その下（172〜）は著作権表示の帯 */
    {
        u8 *d = pic;
        const u8 *s = backbuf;
        u16 n = 1536;
        while (n--)
            *d++ = *s++;
    }
}

/* 難易度（行 13 の右）と、その難易度のハイスコア（行 0） */
static void diff_band(void)
{
    band_num(17, 0, g_rank[g_easy][0], 6);
    band_text(19, 13, g_easy ? "<  EASY  >" : "< NORMAL >");
}

/* 帯の文字。タイトルでは画面を 3 つの SCREEN 1 の帯に分ける（g_split_sel = 1、sys.s の sp_title）:
   行 0 ハイスコア、行 13（DROP の下）PUSH SPACE KEY と難易度、行 22（いちばん下）著作権表示。0x7F は ©（tools/gen_gfx.py） */
static void title_band(void)
{
    band_clear();
    band_text(8, 0, "HI-SCORE");
    diff_band();
    band_text(6, 22, "\x7f 2026 SUZUKI-BLACK");
    g_split_sel = 1;
}

/* 隠しのコンフィグ画面（タイトルで隠しコマンド。docs/決定記録.md 2026-12-06）。
   項目を上下で選ぶメニュー。項目を足すときは CF_ の番号と cf_label・cf_y に足し、左右・決定の処理を書く。
   最後の項目 EXIT かエスケープでタイトルへ戻る */
enum { CF_THEME, CF_SOUND, CF_EXIT, CF_N };
static const char *const cf_label[CF_N] = {"THEME", "SOUND", "EXIT"};
static const u8 cf_y[CF_N] = {11, 23, 35};

/* サウンドテスト（docs/決定記録.md 2026-12-09）。左右で選び、スペースで鳴らす。
   0 = 曲（頭から鳴らし直す）、1〜17 = 効果音（SFX_ の番号の順）、18〜21 = PCM（pcm_play の番号 0〜3）。
   効果音と PCM は、いまのテーマの音が鳴る */
#define ST_SE NBGM /* 0〜NBGM−1 は曲 */
#define ST_PCM (ST_SE + SFX_WARN + 1)
#define ST_N (ST_PCM + 4)
static const char *const se_name[SFX_WARN + 1] = {
    "DROP", "MERGE 2", "MERGE 3", "MERGE 4", "MERGE 5", "MERGE 6", "MERGE 7", "MERGE 8", "MERGE 9",
    "MERGE 10", "MERGE 11", "HAMMER", "BONUS", "OVER", "PAUSE", "START", "WARN"};
static const char *const pcm_name[NTHEME][4] = {
    {"HAMMER", "BURNER", "ANVIL", "VOICE"},
    {"NOTIFY", "RELEASE", "MERGED", "VOICE"}}; /* MERGE MODE の PCM（指示書 13 章） */
static const char *const bgm_name[NBGM] = BGM_NAMES;
static char st_buf[16];

static const char *st_text(u8 k)
{
    const char *a, *b;
    char *d = st_buf;
    if (k < ST_SE)
        return bgm_name[k];
    if (k < ST_PCM) {
        a = "SE ";
        b = se_name[k - ST_SE];
    } else {
        a = "PCM ";
        b = pcm_name[g_theme][k - ST_PCM];
    }
    while (*a)
        *d++ = *a++;
    while (*b)
        *d++ = *b++;
    *d = 0;
    return st_buf;
}

/* 「< 名前 >」を真ん中に寄せて描く（1 文字 4 ブロック） */
static void value_line(u8 y, const char *s)
{
    u8 n = 0;
    while (s[n])
        n++;
    bb_text(30 - n * 2, y, "<");
    bb_text(34 - n * 2, y, s);
    bb_text(34 + n * 2, y, ">");
}

static void config_main(void)
{
    u16 t;
    u8 e, cur = 0, redraw = 1, snd = 0;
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
        if (cur == CF_SOUND) {
            if (e & (IN_LEFT | IN_RIGHT)) {
                snd = (e & IN_LEFT) ? (snd ? snd - 1 : ST_N - 1) : (snd + 1 == ST_N ? 0 : snd + 1);
                redraw = 1;
            }
            if (e & IN_A) {
                if (snd < ST_SE)
                    bgm_play(snd);
                else if (snd < ST_PCM)
                    sfx_play(snd - ST_SE);
                else
                    pcm_play(snd - ST_PCM); /* 鳴り終わるまで戻らない（その間も曲は進む） */
                in_prev = 0xFF;
            }
        }
        if ((e & IN_ESC) || (cur == CF_EXIT && (e & IN_A)))
            break;
        if (redraw) {
            u8 i;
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
            value_line(cf_y[CF_THEME] + 6, theme_name);
            g_pen = cur == CF_SOUND ? 14 : 3;
            value_line(cf_y[CF_SOUND] + 6, st_text(snd));
            stones_row(27, 45, 6); /* テーマの見本（右下。EXIT と重ならない 1〜6 段階目） */
            redraw = 0;
            t = 0;
        }
        present(t < 2 ? 2 : 1);
    }
}

#define RANK_WAIT 1200 /* この間（20 秒）何も押さなければランキングを出す */
static void rank_view(void);

static void title_main(void)
{
    static const u8 secret_cmd[10] = {IN_UP, IN_UP, IN_DOWN, IN_DOWN, IN_LEFT, IN_RIGHT, IN_LEFT, IN_RIGHT, K_B, K_A};
    u16 t;
    u16 idle = 0;
    u8 kn = 0, prev = 0xFF, voiced = 0;
    title_pic();
    title_band();
    in_prev = 0xFF;
    for (t = 0;; t++) {
        u8 in, key;
        wait_frame();
        if (t == 3 && !voiced) { /* 画面が出そろってから声、続けて BGM（PCM のあいだは BGM も止まるので先に鳴らす） */
            pcm_play(PCM_VOICE);
            bgm_play(BGM_TITLE);
            voiced = 1;
        }
        bb_copy(pic);
        if ((t & 31) == 0) /* DROP の下の帯（行 13）で点滅 */
            band_text(3, 13, (t & 32) ? "PUSH SPACE KEY" : "              ");
        present(t < 2 ? 2 : 1);
        /* 隠しコマンド（上上下下左右左右 B A。B と A はキーボードの B キー・A キー。作者の他の作品と同じ） */
        in = (input_read() & (IN_UP | IN_DOWN | IN_LEFT | IN_RIGHT | IN_A)) | key_ab();
        key = in & ~prev & (IN_UP | IN_DOWN | IN_LEFT | IN_RIGHT | K_A | K_B);
        prev = in;
        if (in)
            idle = 0;
        else if (++idle == RANK_WAIT) {
            g_split_sel = 0;
            rank_view(); /* タイトルの曲はそのまま流しておく */
            title_pic();
            title_band();
            idle = 0;
            kn = 0;
            prev = in_prev = 0xFF; /* 戻るために押したキーで始めない */
            t = 0xFFFF; /* 次は t = 0（画面を全部送り直す） */
            continue;
        }
        if (key & (IN_LEFT | IN_RIGHT)) { /* 難易度。2 つなので、どちらのキーでも入れ替える（隠しコマンドは左右を 2 回ずつ押すので元に戻る） */
            g_easy ^= 1;
            diff_band();
            sfx_play(SFX_PAUSE);
        }
        if (key) {
            if (key == secret_cmd[kn])
                kn++;
            else
                kn = key == secret_cmd[0];
            if (kn == sizeof(secret_cmd)) {
                kn = 0;
                g_split_sel = 0;
                config_main();
                bgm_play(BGM_TITLE); /* 音のテストで別の曲にしていても戻す */
                title_pic();
                title_band();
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
    bgm_play(BGM_OFF);
    g_split_sel = 0;
    band_clear();
}

/* 6 桁の点を描く */
static void score_text(u8 x, u8 y, u32 v)
{
    static char num[7];
    u8 k;
    for (k = 6; k; k--) {
        num[k - 1] = (char)('0' + v % 10);
        v /= 10;
    }
    bb_text(x, y, num);
}

/* 名前入れ（docs/決定記録.md 2026-12-25）: 表の自分の行に、3 文字までの英字を入れる。左右で文字を替え、スペースで決める。
   文字の並びは 空き・A〜Z の輪で、空きを決めるとそこで終わる（1 文字目なら名前なし）。ESC・B ボタンで 1 文字戻る。
   はじめに出す文字は前に入れた名前（g_name）で、同じ名前ならスペースを押すだけで済む */
#define NAME_X 27
#define NAME_IDLE 3600 /* この間（1 分）何も押さなければ、決めたところまでで終わる */
static u8 nm_pos, nm_hold; /* いま入れている文字（3 = 入れていない）、左右を押し続けているフレーム数 */
static char nm_c;          /* いま選んでいる文字（0 = 空き） */
static u16 nm_idle;

static void name_help(void)
{
    band_text(1, 1, nm_c ? "< >:LETTER SPACE:OK  ESC:BACK" : "< >:LETTER SPACE:END ESC:BACK");
}

static void name_start(void)
{
    u8 i, k;
    char(*nm)[3] = g_rank_name[g_easy];
    for (i = 4; i > g_rank_new; i--) /* 点は rank_insert（main.c）がずらしてある。名前も同じだけ下げる */
        for (k = 0; k < 3; k++)
            nm[i][k] = nm[i - 1][k];
    for (k = 0; k < 3; k++)
        nm[g_rank_new][k] = 0;
    nm_pos = 0;
    nm_c = g_name[0] ? g_name[0] : 'A';
    name_help();
}

static void name_end(void)
{
    u8 k;
    char *nm = g_rank_name[g_easy][g_rank_new];
    if (nm[0]) /* 名前なしで終えたときは、前の名前を残す */
        for (k = 0; k < 3; k++)
            g_name[k] = nm[k];
    nm_pos = 3;
    sfx_play(SFX_START);
    band_text(1, 1, "                              ");
}

/* 1 回分（前の回から n フレーム）。入れ終わったら 1 */
static u8 name_step(u8 n)
{
    u8 in = input_read(), e = in & ~in_prev;
    char *nm = g_rank_name[g_easy][g_rank_new];
    in_prev = in;
    if (in)
        nm_idle = 0;
    else if ((nm_idle += n) >= NAME_IDLE) {
        name_end();
        return 1;
    }
    if (in & (IN_LEFT | IN_RIGHT)) {
        nm_hold += n;
        if (e & (IN_LEFT | IN_RIGHT))
            nm_hold = 0;
        if (!nm_hold || nm_hold >= 24) { /* 押し続けると、0.4 秒あとから 6 フレームごと */
            if (nm_hold)
                nm_hold = 18;
            if (in & IN_LEFT)
                nm_c = nm_c == 'A' ? 0 : (nm_c ? nm_c - 1 : 'Z');
            else
                nm_c = nm_c == 'Z' ? 0 : (nm_c ? nm_c + 1 : 'A');
            sfx_play(SFX_PAUSE);
            name_help();
        }
    }
    if ((e & (IN_ESC | IN_B)) && nm_pos) {
        nm_pos--;
        nm_c = nm[nm_pos];
        nm[nm_pos] = 0;
        sfx_play(SFX_DROP);
        name_help();
    } else if (e & IN_A) {
        nm[nm_pos] = nm_c;
        if (!nm_c || ++nm_pos == 3) {
            name_end();
            return 1;
        }
        nm_c = g_name[nm_pos] ? g_name[nm_pos] : (g_name[0] ? 0 : 'A'); /* 前の名前が短ければ、続きは空き */
        sfx_play(SFX_DROP);
        name_help();
    }
    return 0;
}

/* i 位の名前。名前なしは --- */
static void name_text(u8 i, u8 y, u16 t)
{
    char b[4];
    u8 k;
    const char *nm = g_rank_name[g_easy][i];
    for (k = 0; k < 3; k++)
        b[k] = nm[k] ? nm[k] : ' ';
    b[3] = 0;
    if (i == g_rank_new && nm_pos < 3) {
        b[nm_pos] = (nm_c && !(t & 16)) ? nm_c : ' ';
        for (k = nm_pos; k < 3; k++) { /* まだ決めていない所に下線。いま入れている所は明るく */
            g_pen = k == nm_pos ? 15 : 3;
            bb_rect(NAME_X + k * 4, y + 5, 3, 1);
        }
        g_pen = 14;
    } else if (!nm[0]) {
        b[0] = b[1] = b[2] = '-';
    }
    bb_text(NAME_X, y, b);
}

/* 表の 5 行。me の行（自分）は黄色にし、入れ終わったら点滅させる。0xFF なら自分の行なし */
static void rank_rows(u8 y, u8 dy, u8 me, u16 t)
{
    static const char *const ord[5] = {"1", "2", "3", "4", "5"};
    u8 i;
    g_pen = 2;
    bb_text(28, y - 8 + (dy == 6), "RANKING"); /* 詰めた表（dy = 6）では 7 行上、ふつうは 8 行上 */
    for (i = 0; i < 5; i++, y += dy) {
        if (i == me && nm_pos == 3 && (t & 32))
            continue;
        g_pen = i == me ? 14 : (i == 0 ? 11 : 3);
        bb_text(21, y, ord[i]);
        name_text(i, y, t);
        score_text(40, y, g_rank[g_easy][i]);
    }
}

/* タイトルで何も押さずに待つと出るランキング（docs/決定記録.md 2026-12-25）。選んでいる難易度の表を約 10 秒出す。何か押せばすぐ戻る */
static void rank_view(void)
{
    u16 t = 0;
    u8 n, full = 2, prev = 0xFF, in;
    band_clear();
    band_text(1, 0, "HIGH SCORES");
    band_text(22, 0, g_easy ? "EASY" : "NORMAL");
    nm_pos = 3;
    bb_fill(0);
    rank_rows(14, 7, 0xFF, 0);
    stone_at(12, 0, 22);
    while (t < 600) {
        n = wait_frame();
        t += n > 4 ? 4 : n;
        present(full ? 2 : 1);
        if (full)
            full--;
        in = input_read();
        if (in & ~prev)
            break;
        prev = in;
    }
    band_clear();
}

static void result_main(void)
{
    u16 t = 0; /* 垂直帰線の数で数える（描く速さによらない） */
    u8 n, full = 2;
    band_clear();
    band_text(1, 0, "YOUR SCORE");
    band_num(12, 0, g_last_score, 6);
    band_text(22, 0, g_easy ? "EASY" : "NORMAL");
    bgm_play(BGM_RANK);
    in_prev = 0xFF;
    nm_pos = 3;
    if (g_rank_new == 0xFF) { /* 5 位に入らなかった: 5 位まであと何点か（帯の 2 行目） */
        band_text(1, 1, "TO 5TH");
        band_num(12, 1, g_rank[g_easy][4] + 1 - g_last_score, 6);
        band_text(19, 1, "MORE");
    } else {
        name_start();
    }
    while (t < 2000) { /* 33 秒でタイトルへ */
        u8 out = g_rank_new == 0xFF, y0 = out ? 11 : 14, dy = out ? 6 : 7;
        n = wait_frame();
        if (n > 4)
            n = 4;
        t += n;
        bb_fill(0);
        rank_rows(y0, dy, g_rank_new, t);
        if (out) {
            /* 自分の点を表の下に、左にはいちばん大きく育てた石（作者の指定 2026-12-18） */
            u8 b = g_best ? g_best : 1, d = stone_diam[b - 1];
            g_pen = 14;
            bb_text(NAME_X, 42, "YOU");
            score_text(40, 42, g_last_score);
            stone_at(b, 10 - (d >> 1), 41 - d);
            g_pen = 3;
            bb_text(2, 43, "BEST");
        } else {
            stone_at(12, 0, 22);
        }
        present(full ? 2 : 1);
        if (full)
            full--;
        if (nm_pos < 3) {
            if (t < 30) { /* ゲームオーバーから押し続けたスペースで決めてしまわない */
                in_prev = 0xFF;
                continue;
            }
            if (name_step(n)) {
                t = 0;
                continue;
            }
            if (t >= 512) /* 入れているあいだは、時間切れでタイトルへ戻らない */
                t -= 448;
            continue;
        }
        if (t > 30 && pressed())
            break;
    }
    bgm_play(BGM_OFF);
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
