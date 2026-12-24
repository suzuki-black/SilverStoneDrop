/* game.c — ゲーム本体（ページ2、SEG_GAME）。物理・合体・描画・演出（指示書 6・9・10章）
 *
 * 座標は 8.8 の固定小数点で、単位はブロック（1 ブロック = 256、指示書 6.1）。
 * 物理は位置ベース（Verlet）: 速さは「今の位置 − 前の位置」。重なりは位置を押し戻すだけで、速さは後からついてくる。
 * 当たりの計算だけは 1/8 ブロック単位（距離の 2 乗が 16 ビットに収まる）で行い、平方根と逆数は表を引く。
 */
#include "../res/sys.h"
#include "music.h"

#define NMAX 64
#define NSTAGE 12  /* 段階の数（12 段階目はドラゴン。docs/決定記録.md 2026-12-06） */
#define BOX_L 2     /* 箱の内側の左端（ブロック） */
#define BOX_R 42    /* 箱の内側の右端（この列は壁） */
#define DEAD_Y 10   /* デッドライン: 石の上端がこれより上 */
#define FLOOR_Y 47  /* 床（この行は壁） */
#define GRAV 9      /* 重力（8.8 / フレーム²） */
#define VMAX 320    /* 速さの上限（8.8 / フレーム） */
#define REST_TH 20  /* |vx|+|vy| がこれ未満なら「ほぼ止まっている」候補 */
#define REST_N 15   /* その状態が続いたフレーム数で「ほぼ止まっている」へ（指示書 6.2） */
#define GRP_MASK 31 /* ほぼ止まっている石は 32 ステップに 1 回だけ動かし直す（phys.inc と同じ値。docs/決定記録.md 2026-12-05） */
#define OVER_N 150  /* デッドラインを越えたまま 2.5 秒でゲームオーバー */
#define TARN_F 20   /* 止まっているあいだ、20 フレームごとにいぶしが 1% 進む（60% までおよそ 20 秒。docs/決定記録.md 2026-12-05） */
#define HAMMER 13   /* NEXT・手持ちの金槌（段階と重ならない値。st[] には入れない。docs/決定記録.md 2026-12-05、12-06） */
#define CRUCIBLE 14 /* NEXT・手持ちのるつぼ（docs/決定記録.md 2026-12-06）。HAMMER 以上は道具 */
#define PHILO 15    /* NEXT・手持ちの賢者の石（docs/決定記録.md 2026-12-18） */
#define SIEVE 16    /* NEXT・手持ちのふるい（EASY だけ。docs/決定記録.md 2026-12-23） */
#define FLUTE 17    /* NEXT・手持ちの竜の笛（EASY だけ。同上） */
#define SIEVE_N 12  /* ふるいが来るのは、箱の石がこの数以上のとき */
#define FLUTE_S 9   /* 竜の笛が来るのは、この段階目以上の石が箱にあるとき */
#define SIEVE_S 3   /* ふるいが消すのは、この段階目までの石 */
#define PHILO_N 18  /* 賢者の石が来るのは、箱の石がこの数以上のとき（混んでいるときの逆転の道具） */
#define PILE_Y 22   /* EASY で金槌が来るのは、石がこの高さより上まで積まれているとき（床 47、線 10） */
#define TOOL_GAP 10  /* 道具と道具のあいだに、少なくともこの数の石が来る */
#define TOOL_GAP_E 5 /* 同じく EASY（docs/決定記録.md 2026-12-23） */
#define HM_R (3 * 256) /* 金槌の半分の幅（6 ブロック） */
#define COOL_N 30   /* 落としてから次の石が出るまで */
#define NEXT_X 54   /* NEXT の石の中心 */
#define NEXT_Y 15

#define F_MERGED 1
#define F_GRACE 2  /* 落としたばかりで、まだ何にも触れていない（デッドラインの判定から外す） */

extern const u8 *const stone_gfx[12 * 8]; /* [段階][いぶし 4][位置の偶奇]（常駐部） */
extern const u8 *const tool_gfx[5 * 2]; /* 道具の絵（テーマ）: [HAMMER〜FLUTE の順][位置の偶奇] */
#define TOOL_GFX(kind, x) tool_gfx[((kind) - HAMMER) * 2 + ((x) & 1)]
extern const u8 spr_pats[32]; /* デッドラインの警告。合体のエフェクト 2 コマはテーマの塊（theme_spk） */
void field_clear(void); /* fast.s */

/* 自動プレイ・計測（tools/test.tcl が書き換える・読む） */
u8 g_auto, g_nodie;
u16 g_perf_phys, g_perf_draw, g_frames, g_steps, g_perf_solve, g_perf_post, g_perf_pre, g_perf_ppost;
u8 g_nstones, g_nrest;
u8 g_nomerge; /* 計測用: 1 なら合体させない（石を 64 個まで積む。tools/test.tcl の SSD_NOMERGE） */

/* 物理の配列は固定番地（src/game/phys.inc と同じ。asm から速く引くため 256 境界にそろえてある） */
#define sx ((s16 *)0xD000)   /* 今の位置 */
#define sy ((s16 *)0xD080)
#define qx ((s16 *)0xD100)   /* 前の位置 */
#define qy ((s16 *)0xD180)
#define st ((u8 *)0xD200)    /* 0 = 空き、1〜12 = 段階 */
#define rest ((u8 *)0xD240)  /* 静かなフレームの数 */
#define flg ((u8 *)0xD280)
#define tarn ((u8 *)0xD2C0)  /* いぶしの度合い（0〜100%） */
#define shk ((u8 *)0xD300)   /* 演出の揺れ（残りフレーム） */
#define order ((u8 *)0xD340) /* 左端の順に並べた石の番号 */
#define r8 ((u8 *)0xD400)    /* 段階ごとの半径（1/8 ブロック） */
#define r88 ((s16 *)0xD410)  /* 段階ごとの半径（8.8） */
#define WT(a, b) (((u8 *)0xD500)[(a) * 16 + (b)])
#define tinv ((u16 *)0xD600)
#define mcool ((u8 *)0xD780) /* 合体したばかりで、まだ合体させない残りフレーム */
#define MERGE_COOL 10        /* 合体した石は 10 フレーム（約 0.17 秒）次の合体をしない（docs/決定記録.md 2026-12-05） */
#define sqA ((u8 *)0xD800)
#define sqB ((u8 *)0xDC00)
#define F_TOUCH 8
#define F_PH 4     /* 賢者の石・ふるい・竜の笛が当たったときに箱にあった石（とそれが元の合体でできた石）。後始末の対象 */
#define PH_T 90    /* 後始末のフレーム数（1.5 秒）。この間に線を越えた F_PH の石は消える */
extern u8 nord, grp, g_nmerge, g_mlist[16]; /* phys.s */
void solve(void);
void phys_pre(void);
void phys_post(void);
extern u8 g_ntouch, g_nf;
void draw_stones(void); /* fast.s */

static u8 frame;
static s16 hold_x;
static u8 hold_st, next_st, cool, hold_n;
static u8 danger, over, paused, hitstop, pcm_req, full_cnt, panel_cnt;
static u32 shown_score;
static u8 in_now, in_prev, in_edge, auto_tx, max_st;
static u8 tarn_cnt;              /* いぶしを進めるフレームの数え */
extern u8 g_tarn_go, g_dead;     /* phys.s: いぶしを進めるステップか（game.c が書く）/ デッドラインを越えた石があるか（phys_post が書く） */
static u8 ph_t;                 /* 賢者の石・ふるい・竜の笛の後始末の残りフレーム（0 = していない） */
static u8 since_hm;              /* 前の道具からの石の数 */
u8 g_hm_on, g_hm_hits, g_cr_hits, g_ph_hits, g_sv_hits, g_fl_hits; /* 落ちている道具（tools/test.tcl も読む）、金槌・るつぼ・賢者の石・ふるい・竜の笛を使った回数 */
u8 g_hm_kind;                    /* 落ちている道具の種類（HAMMER〜FLUTE。試験の撮影も読む） */
static s16 hm_x, hm_y, hm_vy;
#define OUT_L 1
#define OUT_R 2
#define OUT_X 43  /* 右の枠の外に出した道具の左端（ブロック）。左は 0 */
#define OUT_H 16  /* 外に描く高さ（道具 6・点線 5・× 5） */
#define WALL_N 20 /* 壁でこのフレーム数押し続けたら枠の外へ */
static u8 hold_out, wall_n; /* 手持ちの道具が枠の外にあるか（OUT_L・OUT_R、0 = 箱の中）、壁で押しているフレーム数 */

/* 演出のスプライト: 0 警告、1-2 得点 A、3-4 得点 B、5-7 キラキラ */
static u8 pop_t[2], pop_x[2], pop_y[2], pop_big[2], pop_next;
static u8 spk_t[3], spk_x[3], spk_y[3], spk_next;

/* ------------------------------------------------------------------ 表 */
/* 毎フレームは動かない処理（表作り・得点の表示・合体・道具の当たり・ゲームの始めと終わり・曲選び）も大きさを優先する（2026-12-23） */
#pragma opt_code_size
static void init_tables(void)
{
    u16 v, k;
    u8 s, t;
    for (v = 0; v < 176; v++)
        tinv[v] = v < 33 ? 65535 : (u16)(2097152UL / v); /* 32 / 距離（16 ビットの小数） */
    k = 0;
    for (v = 0; v < 1024; v++) {
        while ((k + 1) * (k + 1) <= v)
            k++;
        sqA[v] = (u8)(v - k * k > k ? k + 1 : k);
    }
    k = 0;
    for (v = 0; v < 1600; v++) {
        u16 x = v * 16 + 8;
        while ((k + 1) * (k + 1) <= x)
            k++;
        sqB[v] = (u8)(x - k * k > k ? k + 1 : k);
    }
    for (s = 1; s <= NSTAGE; s++) {
        u8 d = stone_diam[s - 1];
        r8[s] = d * 4;
        r88[s] = d * 128;
    }
    for (s = 1; s <= NSTAGE; s++) {
        for (t = 1; t <= NSTAGE; t++) {
            u16 ma = (u16)stone_diam[s - 1] * stone_diam[s - 1];
            u16 mb = (u16)stone_diam[t - 1] * stone_diam[t - 1];
            u32 w = (u32)mb * 256 / (ma + mb); /* 重い相手ほど自分が大きく動く */
            WT(s, t) = (u8)(w > 255 ? 255 : w);
        }
    }
}

static u8 rnd_stone(void)
{
    return (u8)(rnd8() % 5 + 1); /* 1〜5 段階目（指示書 7.1） */
}

#pragma opt_code_speed

/* ------------------------------------------------------------------ 描画 */
/* 箱の中の石を描く。壁（文字の列 0・21）は毎フレーム描き直さないので、揺れても箱の内側に収める */
static void draw_stone(u8 s, s16 x, s16 y, u8 v, s8 dx)
{
    s16 r = r88[s];
    s16 bx = ((x - r + 128) >> 8) + dx;
    s16 by = (y - r + 128) >> 8;
    u8 d = stone_diam[s - 1];
    if (bx < BOX_L)
        bx = BOX_L;
    if (bx > BOX_R - d)
        bx = BOX_R - d;
    if (by < 0)
        by = 0;
    if (by > FLOOR_Y - d)
        by = FLOOR_Y - d;
    bb_stone(stone_gfx[(s - 1) * 8 + v * 2 + (bx & 1)], POS(bx, by));
}

static u8 tool_target(s16 x, s16 y0, s16 *ty);

/* 道具（金槌・るつぼ・賢者の石・ふるい・竜の笛）を描く（中心 x・y、8.8） */
static void draw_tool(u8 kind, s16 x, s16 y)
{
    s16 bx = (x - HM_R + 128) >> 8;
    s16 by = (y - HM_R + 128) >> 8;
    /* 絵は箱の内側に収める（毎フレーム描き直すのは箱の内側だけで、壁や外に描くと跡が残る。2026-12-18）。
       先端は壁ぎわの列まで行けるので、壁ぎわでは先端が絵の真ん中から少しずれる */
    if (bx < BOX_L)
        bx = BOX_L;
    if (bx > BOX_R - 6)
        bx = BOX_R - 6;
    if (by < 0)
        by = 0;
    bb_stone(TOOL_GFX(kind, bx), POS(bx, by));
}

/* いぶしの度合い → 見た目の段階（得点の倍率の段階とそろえる） */
static u8 tarn_level(u8 t)
{
    return t < 30 ? 0 : t < 60 ? 1 : t < 90 ? 2 : 3;
}

static const u8 ring_pos[NSTAGE * 2] = { /* 進化表の印の位置（中心 (53, 34) のまわりに 30 度ずつ、上から右回り） */
    53, 25, 57, 26, 60, 29, 61, 34, 60, 39, 57, 42, 53, 43, 49, 42, 46, 39, 45, 34, 46, 29, 49, 26,
};

/* ------------------------------------------------------------------ 背景の格子（docs/決定記録.md 2026-12-17）
   画面全体に、ベルベットのキルティングのような菱形の格子を敷く。ブロック (x, y) は (x + y) か (x − y) が 8 の倍数のとき
   インク（テーマの theme_par[4]。石の絵には使わない色）。縦横 8 ブロックで繰り返すので、8 行の帯はどれも同じ絵になる。
   - 箱の中: 毎フレーム field_clear（fast.s）が bg_tmpl（文字の列 1〜20 × 8 行）を写す
   - 箱の外・パネル: 描いたあと、地の色（0）のブロックにだけ lattice() で格子を入れる（毎フレームは描き直さない）
   - 上の帯（SCREEN 1）: 格子の文字 0x80〜0x87 を空白の代わりに置く（gband） */
#define BG_CHR 0x80
u8 bg_tmpl[160];

static u8 bg_ink(u8 x, u8 y)
{
    return !((x + y) & 7) || !((x - y) & 7);
}

/* 裏画面のブロック x0〜x1−1、y0〜y1−1 のうち、地の色のところに格子を入れる */
static void lattice(u8 x0, u8 y0, u8 x1, u8 y1)
{
    u8 x, y, ink = theme_par[4];
    for (y = y0; y < y1; y++) {
        u8 *row = backbuf + (u16)(y >> 3) * 256 + (y & 7);
        for (x = x0; x < x1; x++) {
            u8 *p;
            if (!bg_ink(x, y))
                continue;
            p = row + (x >> 1) * 8;
            if (x & 1) {
                if (!(*p & 0x0F))
                    *p |= ink;
            } else if (!(*p & 0xF0)) {
                *p |= ink << 4;
            }
        }
    }
}

/* 箱の中の格子の型（field_clear が写す）と、上の帯の格子の文字・色を作る */
static void bg_init(void)
{
    u8 pat[8 * 8]; /* 変数の場所（0xD000〜0xE3FF）を食わないよう、スタックに置く */
    u8 c, r, x, ink = theme_par[4];
    for (c = 0; c < 20; c++)
        for (r = 0; r < 8; r++) {
            x = c * 2 + 2;
            bg_tmpl[c * 8 + r] = (bg_ink(x, r) ? ink << 4 : 0) | (bg_ink(x + 1, r) ? ink : 0);
        }
    /* 文字 (列 c、行 cy) はブロック (2c〜2c+1, 2cy〜2cy+1)。横は 4 文字で繰り返す。上の帯は文字の行 0〜1 */
    for (c = 0; c < 8; c++)
        for (r = 0; r < 8; r++) {
            u8 bx = (c & 3) * 2, by = (c >> 2) * 2 + (r >> 2);
            pat[c * 8 + r] = (bg_ink(bx, by) ? 0xF0 : 0) | (bg_ink(bx + 1, by) ? 0x0F : 0);
        }
    g_len = sizeof(pat);
    vram_write(VR_FONT + BG_CHR * 8, pat);
    pat[0] = ink << 4; /* 色の表: 文字 0x80〜0x87 は前景がインク、背景が 0 */
    g_len = 1;
    vram_write(VR_CT1 + (BG_CHR >> 3), pat);
}

/* 上の帯に文字を書く。空白のところは格子の文字にする */
static void gband(u8 x, u8 y, const char *s)
{
    char buf[33];
    u8 n = 0;
    while (s[n]) {
        buf[n] = s[n] == ' ' ? (char)(BG_CHR + y * 4 + ((x + n) & 3)) : s[n];
        n++;
    }
    buf[n] = 0;
    band_text(x, y, buf);
}

/* パネル（NEXT と進化表）。変わったときだけ描き直し、次の 2 フレームは全体の差分を送る */
static void panel_draw(void)
{
    u8 i;
    g_pen = 0;
    bb_rect(45, 6, 18, 41);
    g_pen = 14;
    bb_text(47, 7, "NEXT");
    if (next_st >= HAMMER) {
        bb_stone(TOOL_GFX(next_st, NEXT_X - 3), POS(NEXT_X - 3, NEXT_Y - 3));
    } else if (next_st) {
        u8 h = stone_diam[next_st - 1] >> 1; /* 半径。d / 2 と書くと SDCC が warning 110 を出す */
        u8 bx = NEXT_X - h, by = NEXT_Y - h;
        bb_stone(stone_gfx[(next_st - 1) * 8 + (bx & 1)], POS(bx, by));
    }
    for (i = 0; i < NSTAGE; i++) {
        if (i < max_st)
            bb_icon(ring_pos[i * 2] - 1, ring_pos[i * 2 + 1] - 1, i);
        else
            bb_plot(POS(ring_pos[i * 2], ring_pos[i * 2 + 1]), 3); /* まだ作っていない段階は点だけ */
    }
    lattice(45, 6, 63, 47);
    if (full_cnt < 2)
        panel_cnt = 2;
}

/* 画面全体を作り直す（ゲームの始め）: 壁・パネルの枠 */
static void field_init(void)
{
    bb_fill(0);
    g_pen = 1;
    bb_rect(BOX_L - 1, DEAD_Y - 1, 1, FLOOR_Y - DEAD_Y + 2);
    bb_rect(BOX_R, DEAD_Y - 1, 1, FLOOR_Y - DEAD_Y + 2);
    g_pen = 3;
    bb_rect(44, 5, 20, 1);
    bb_rect(44, 47, 20, 1);
    bb_rect(44, 5, 1, 43);
    bb_rect(63, 5, 1, 43);
    lattice(0, 0, BOX_L, 48);
    lattice(BOX_R, 0, 64, 48);
    full_cnt = 2;
    panel_draw();
    field_clear();
}

/* 格子が光る（演出 ①、2026-12-20）: 合体でできた石のまわりだけ、格子をエフェクトの色で光らせる。
   石の半径 + 広がり（glow_e ブロック）の円の中の格子のブロックを塗る。石はあとから描くので、石の縁に光の輪が残る。
   前半は theme_par[2]（明るい色）、後半は theme_par[3]。広がりは 1 ブロックから glow_e まで伸びる */
/* 演出（①〜④）は一度に数十ブロックしか塗らないので、大きさを優先してコンパイルする（ゲームの区画の空きのため） */
#pragma opt_code_size
#define GLOW_T 14
static u8 glow_t, glow_x, glow_y, glow_r, glow_e, pop_bx, pop_by; /* pop_bx/by: 最後に得点を出した所（ブロック） */
#define RING_T 12
static u8 ring_t;
static void shard_set(u8 e);

/* 光と光の輪（③）を出す。中心は、直前に fx_popup に渡した位置。e: 光の広がり（ブロック）。
   輪の広がりは e × 2 + 2（5 段階目で 6、11 段階目で 18、竜で 22） */
static void glow_set(u8 ns, u8 e)
{
    if (glow_t && e < glow_e)
        return;
    glow_t = GLOW_T;
    ring_t = RING_T;
    glow_x = pop_bx;
    glow_y = pop_by;
    glow_r = (u8)(r88[ns] >> 8);
    glow_e = e;
    shard_set(e);
}

static u8 isqrt16(u16 v);

/* 画面を揺らす（演出 ②、2026-12-20）: 大きい合体で、下の帯（箱とパネル）だけを縦に揺らす。
   揺れは割り込み（sys.s の split_top）が進める。幅 a ラインから、4 フレームごとに小さくして止める */
static void shake_set(u8 a)
{
    if (g_shake_t && a < g_shake_a)
        return;
    g_shake_a = a;
    g_shake_t = a * 4;
}

static void glow_draw(void)
{
    u8 x, y, y0, y1, col, d, dy, hw, xa, xb, k;
    u16 rr;
    if (!glow_t)
        return;
    glow_t--;
    d = glow_r + 1 + (u8)((glow_e * (u8)(GLOW_T - glow_t)) / GLOW_T);
    rr = (u16)d * d;
    col = theme_par[glow_t >= GLOW_T / 2 ? 2 : 3];
    y0 = glow_y > d ? glow_y - d : 0;
    y1 = glow_y + d < FLOOR_Y - 1 ? glow_y + d : FLOOR_Y - 1;
    for (y = y0; y <= y1; y++) {
        u8 *row;
        if (y == DEAD_Y - 1)
            continue;
        dy = y > glow_y ? y - glow_y : glow_y - y;
        hw = isqrt16(rr - (u16)dy * dy); /* この行で円の中に入る横の半幅 */
        xa = glow_x > BOX_L + hw ? glow_x - hw : BOX_L;
        xb = glow_x + hw < BOX_R - 1 ? glow_x + hw : BOX_R - 1;
        row = backbuf + (u16)(y >> 3) * 256 + (y & 7);
        /* 格子のブロックは 1 行に 8 列ごと 2 つ（x ≡ −y と x ≡ y、mod 8）。そこだけを塗る（lattice() と同じ置き方） */
        for (k = 0; k < 2; k++)
            for (x = xa + ((u8)((k ? y : -y) - xa) & 7); x <= xb; x += 8) {
                u8 *p = row + (x >> 1) * 8;
                *p = (x & 1) ? (*p & 0xF0) | col : (*p & 0x0F) | (col << 4);
            }
    }
}

/* 天井の光（docs/決定記録.md 2026-12-24）: 止まった石がデッドラインに近づくほど、ラインから下へ赤い光がにじむ。
   heat は HEAT_T フレームごとに 1 ずつ近づき、光の長さはそれに 0〜2 行を足してゆっくり伸び縮みする（点滅はさせない）。
   先へ行くほど弱く: 赤と暗い赤の網目 → 暗い赤の面 → 暗い赤の網目 → まばら。石はあとから描くので隠れない */
#define HEAT_Y 18 /* 石の上端がこの行より上に来たら光り始める。1 行近づくごとに 1 行伸び、ラインに届くと 8 行 */
#define HEAT_T 8
static u8 heat, heat_t;
static void heat_draw(void)
{
    u8 i, n, d = theme_par[5];
    if (!paused && !(++heat_t & (HEAT_T - 1))) {
        s16 top = HEAT_Y * 256;
        for (i = 0; i < NMAX; i++)
            if (st[i] && !(flg[i] & F_GRACE) && sy[i] - r88[st[i]] < top)
                top = sy[i] - r88[st[i]];
        if (top < DEAD_Y * 256)
            top = DEAD_Y * 256;
        i = (u8)((HEAT_Y * 256 + 255 - top) >> 8);
        if (heat < i)
            heat++;
        else if (heat > i)
            heat--;
    }
    if (!heat)
        return;
    n = (heat_t >> 4) & 3; /* 0・1・2・1 と 16 フレームずつ */
    n = heat + (n == 3 ? 1 : n);
    for (i = 0; i <= n; i++) { /* i = 0 はデッドラインの行 */
        u8 y = DEAD_Y - 1 + i, k = n - i, c, keep = 0, v = d * 0x11, *p;
        p = backbuf + (u16)(y >> 3) * 256 + (y & 7) + (BOX_L >> 1) * 8;
        if (!i) { /* 点線のすき間を黄色くして、熱した線に見せる */
            keep = 0xF0;
            v = 14;
        } else if (k >= 5) {
            v = (y & 1) ? 0xF0 | d : (d << 4) | 15;
        } else if (k < 3) {
            keep = (y & 1) ? 0xF0 : 0x0F;
            v &= ~keep;
        }
        for (c = 0; c < (BOX_R - BOX_L) / 2; c++, p += 8)
            if (k || !(c & 1))
                *p = (*p & keep) | v;
    }
}

/* 光の輪（演出 ③、2026-12-20）: できた石の縁から、太さ 1 ブロックの輪が外へ広がって消える。中心と大きさは ① の光と同じ。
   石を描いたあとに描くので、まわりの石の上にも重なる。RING_T フレームで広がり切る。
   ring_row: 1 行の、中心から左右へ hi+1〜ho 離れたブロックを col で塗る（hi = 255 なら横一続き）。箱の内側に切り詰める */
static void ring_row(u8 y, u8 ho, u8 hi, u8 col)
{
    u8 x, xa, xb;
    xa = glow_x > BOX_L + ho ? glow_x - ho : BOX_L;
    xb = glow_x + ho < BOX_R - 1 ? glow_x + ho : BOX_R - 1;
    for (x = xa; x <= xb; x++) {
        if (hi != 255 && (u8)(x + hi - glow_x) <= (u8)(hi * 2)) { /* 輪の内側（中心から hi 以内）は飛ばす */
            x = glow_x + hi;
            continue;
        }
        bb_plot(POS(x, y), col);
    }
}

static void ring_draw(void)
{
    u8 y, y0, y1, col, ro, ri, dy, ho, hi;
    if (!ring_t)
        return;
    ring_t--;
    ro = glow_r + 1 + (u8)(((glow_e * 2 + 2) * (u8)(RING_T - ring_t)) / RING_T);
    ri = ro - 1;
    col = theme_par[ring_t >= RING_T / 2 ? 2 : 3];
    y0 = glow_y > ro ? glow_y - ro : 0;
    y1 = glow_y + ro < FLOOR_Y - 1 ? glow_y + ro : FLOOR_Y - 1;
    for (y = y0; y <= y1; y++) {
        if (y == DEAD_Y - 1)
            continue;
        dy = y > glow_y ? y - glow_y : glow_y - y;
        ho = isqrt16((u16)ro * ro + ro - (u16)dy * dy); /* + ro: 丸めて輪の切れ目を無くす */
        hi = 255; /* 輪の上と下の端は横一続き */
        if (dy < ri) {
            hi = isqrt16((u16)ri * ri + ri - (u16)dy * dy);
            if (hi >= ho)
                hi = ho - 1;
        }
        ring_row(y, ho, hi, col);
    }
}

/* かけらが放射状に飛ぶ（演出 ④、2026-12-20）: できた石の縁から、かけらが全方向へ飛び散る。
   かけらは 2×2 ブロック。位置は 1/4 ブロック（箱は横 64 ブロックなので 8 ビットに入る）、速さは 1/4 ブロック毎フレーム。
   4 フレームごとに速さを半分にし、少し下へ落とす。SHARD_T フレームで消える（終わりの 6 フレームは点滅）。
   数は大きい合体ほど多い（8・12・16 個） */
#define NSHARD 16
#define SHARD_T 18
static const s8 cos8[16] = { 8, 7, 6, 3, 0, -3, -6, -7, -8, -7, -6, -3, 0, 3, 6, 7 }; /* 16 方向の cos × 8 */
static u8 sh_x[NSHARD], sh_y[NSHARD], sh_t;
static s8 sh_vx[NSHARD], sh_vy[NSHARD];

static void shard_set(u8 e)
{
    u8 k, j, n = e < 5 ? 8 : (e < 8 ? 12 : 16), sp = 4 + (e >> 1), r = glow_r >> 1;
    for (k = 0; k < NSHARD; k++) {
        sh_y[k] = 255; /* 使わない */
        if (k >= n)
            continue;
        j = (u8)((k * 16 / n + (rnd8() & 1)) & 15); /* 向き。少しばらつかせる */
        sh_x[k] = glow_x * 4 + 2 + cos8[j] * r;
        sh_y[k] = glow_y * 4 + 2 + cos8[(j + 12) & 15] * r;
        sh_vx[k] = (s8)((cos8[j] * sp) >> 3);
        sh_vy[k] = (s8)((cos8[(j + 12) & 15] * sp) >> 3);
    }
    sh_t = SHARD_T;
}

static void shard_draw(void)
{
    u8 k, col, x, y;
    if (!sh_t)
        return;
    sh_t--;
    col = theme_par[sh_t >= SHARD_T / 2 ? 2 : 3];
    for (k = 0; k < NSHARD; k++) {
        if (sh_y[k] == 255)
            continue;
        if (!paused) {
            sh_x[k] += sh_vx[k];
            sh_y[k] += sh_vy[k];
            if (!(sh_t & 3)) {
                sh_vx[k] /= 2;
                sh_vy[k] = sh_vy[k] / 2 + 1;
            }
        }
        x = sh_x[k] >> 2;
        y = sh_y[k] >> 2;
        if (x < BOX_L || x > BOX_R - 2 || y > FLOOR_Y - 2) { /* 箱から出たら消す（上へ出ると 8 ビットが回って大きくなる） */
            sh_y[k] = 255;
            continue;
        }
        if (sh_t < 6 && (sh_t & 1))
            continue;
        bb_plot(POS(x, y), col);
        bb_plot(POS(x + 1, y), col);
        bb_plot(POS(x, y + 1), col);
        bb_plot(POS(x + 1, y + 1), col);
    }
}

#pragma opt_code_speed

/* 枠の外の道具: 下へ短い点線を伸ばし、先に大きめの × を付ける（ここで落とすと捨てる。作者の頼み 2026-12-24） */
#pragma opt_code_size
static void draw_out(void)
{
    u8 x = hold_out == OUT_L ? 0 : OUT_X, i;
    bb_stone(TOOL_GFX(hold_st, x), POS(x, 0));
    for (i = 6; i < 11; i += 2)
        bb_plot(POS(x + 2, i), 14);
    for (i = 0; i < 5; i++) {
        bb_plot(POS(x + i, 11 + i), 15);
        bb_plot(POS(x + i, 15 - i), 15);
    }
}
#pragma opt_code_speed

static void draw(void)
{
    u8 i;
    field_clear();
    heat_draw();
    glow_draw();
    if (hold_st && hold_st < HAMMER) { /* 落とす位置の目安（点線） */
        u8 x = (u8)(hold_x >> 8);
        for (i = DEAD_Y + 1; i < FLOOR_Y; i += 3)
            bb_plot(POS(x, i), 3);
    }
    draw_stones(); /* fast.s。置き方は draw_stone() と同じ */
    ring_draw();
    shard_draw();
    if (hold_st >= HAMMER && !hold_out) { /* 道具: 当たる石まで点線を石の上に描き、当たる所に × */
        u8 x = (u8)(hold_x >> 8), y;
        s16 ty;
        tool_target(hold_x, DEAD_Y * 256, &ty);
        y = (u8)(ty >> 3);
        for (i = DEAD_Y + 1; i + 1 < y; i += 2)
            bb_plot(POS(x, i), 14);
        if (y < FLOOR_Y) { /* × は箱の内側だけに打つ（壁に打つと跡が残る） */
            u8 l = x > BOX_L, r = x + 1 < BOX_R, d = y + 1 < FLOOR_Y;
            if (l)
                bb_plot(POS(x - 1, y - 1), 15);
            if (r)
                bb_plot(POS(x + 1, y - 1), 15);
            bb_plot(POS(x, y), 15);
            if (l && d)
                bb_plot(POS(x - 1, y + 1), 15);
            if (r && d)
                bb_plot(POS(x + 1, y + 1), 15);
        }
    }
    if (hold_out)
        draw_out();
    else if (hold_st >= HAMMER)
        draw_tool(hold_st, hold_x, DEAD_Y * 256 - HM_R);
    else if (hold_st)
        draw_stone(hold_st, hold_x, DEAD_Y * 256 - r88[hold_st], 0, 0);
    if (g_hm_on)
        draw_tool(g_hm_kind, hm_x, hm_y);
}

/* ------------------------------------------------------------------ スプライト */
#pragma opt_code_size
static void pop_render(u8 slot, u16 val)
{
    static u8 pat[64];
    static char s[5];
    u8 n = 0, k, j, i, bits;
    char tmp[5];
    u8 t = 0;
    for (k = 0; k < 64; k++)
        pat[k] = 0;
    do {
        tmp[t++] = (char)('0' + val % 10);
        val /= 10;
    } while (val && t < 4);
    /* 4 文字に収める: 「+」と、テーマの後ろの文字（MERGE MODE は L = lines。docs/決定記録.md 2026-12-06）を
       付けられるだけ付ける。+16L、256L、4096 のようになる */
    {
        u8 suf = theme_par[1] && t < 4;
        if (t + suf < 4)
            s[n++] = '+';
        while (t)
            s[n++] = tmp[--t];
        if (suf)
            s[n++] = (char)theme_par[1];
    }
    for (k = 0; k < n && k < 4; k++) {
        const u8 *g = bfont + (s[k] - 0x20) * 5;
        for (j = 0; j < 5; j++) {
            bits = g[j];
            for (i = 0; i < 3; i++) {
                if (bits & (4 >> i)) {
                    u8 px = k * 8 + i * 2, py = 3 + j * 2, a, b;
                    for (a = 0; a < 2; a++) {
                        u8 x = px + a;
                        u8 idx = (x >> 4) * 32 + ((x >> 3) & 1) * 16;
                        for (b = 0; b < 2; b++)
                            pat[idx + py + b] |= 0x80 >> (x & 7);
                    }
                }
            }
        }
    }
    spr_pattern(3 + slot * 2, pat);
    spr_pattern(4 + slot * 2, pat + 32);
}

static void fx_popup(s16 x, s16 y, u16 val, u8 big)
{
    u8 k = pop_next;
    s16 px = (x >> 6) - 14, py = (y >> 6) - 8;
    pop_next ^= 1;
    pop_bx = (u8)(x >> 8);
    pop_by = (u8)(y >> 8);
    if (px < 0)
        px = 0;
    if (px > 150)
        px = 150;
    if (py < 18)
        py = 18;
    pop_render(k, val);
    pop_t[k] = 36;
    pop_x[k] = (u8)px;
    pop_y[k] = (u8)py;
    pop_big[k] = big;
}

static void fx_sparkle(s16 x, s16 y, u8 n, u8 r)
{
    while (n--) {
        u8 k = spk_next;
        s16 px = (x >> 6) - 8 + (s16)(rnd8() % (r * 2 + 1)) - r;
        s16 py = (y >> 6) - 8 + (s16)(rnd8() % (r * 2 + 1)) - r;
        spk_next = (u8)(spk_next + 1) % 3;
        if (px < 0)
            px = 0;
        if (py < 16)
            py = 16;
        spk_x[k] = (u8)px;
        spk_y[k] = (u8)py;
        spk_t[k] = 8 + n * 3;
    }
}

#pragma opt_code_speed

static void spr_set(u8 k, u8 x, u8 y, u8 pat, u8 col)
{
    u8 *p = g_sat + k * 4;
    p[0] = y - 1;
    p[1] = x;
    p[2] = pat * 4;
    p[3] = col;
}

static void spr_update(void)
{
    u8 k;
    spr_clear();
    if (danger && (frame & 8))
        spr_set(0, 150, 20, 2, 15);
    for (k = 0; k < 2; k++) {
        if (pop_t[k]) {
            u8 c = theme_par[0]; /* テーマ: 得点の表示の色 */
            if (pop_big[k])
                c = (frame & 4) ? 15 : ((frame & 2) ? 4 : c);
            if (pop_t[k] > 8 || (frame & 2)) {
                spr_set(1 + k * 2, pop_x[k], pop_y[k], 3 + k * 2, c);
                spr_set(2 + k * 2, pop_x[k] + 16, pop_y[k], 4 + k * 2, c);
            }
            if (!paused) {
                pop_t[k]--;
                if ((pop_t[k] & 1) && pop_y[k] > 18)
                    pop_y[k]--;
            }
        }
    }
    for (k = 0; k < 3; k++) {
        if (spk_t[k]) {
            if (spk_t[k] <= 10)
                spr_set(5 + k, spk_x[k], spk_y[k], spk_t[k] > 4 ? 0 : 1, theme_par[(spk_t[k] & 2) ? 2 : 3]);
            if (!paused)
                spk_t[k]--;
        }
    }
    spr_flush();
}

/* ------------------------------------------------------------------ 物理 */
static u8 touching(u8 i, u8 j, u8 margin)
{
    s16 dx = (sx[j] - sx[i]) >> 5, dy = (sy[j] - sy[i]) >> 5;
    u16 rs = r8[st[i]] + r8[st[j]] + margin;
    if (dx < 0)
        dx = -dx;
    if (dy < 0)
        dy = -dy;
    if (dx >= rs || dy >= rs)
        return 0;
    return (u16)((u8)dx * (u8)dx) + (u16)((u8)dy * (u8)dy) < (u16)rs * rs;
}

/* 衝撃を伝える（指示書 6.3）: 起こした石から、触れている止まった石へ。伝えるたびに強さを半分に */
static void wake_chain(u8 i, u8 s)
{
    u8 j;
    rest[i] = 0;
    if (s < 2)
        return;
    for (j = 0; j < NMAX; j++)
        if (st[j] && j != i && rest[j] >= REST_N && touching(i, j, 8))
            wake_chain(j, s >> 1);
}

/* 近くの石を起こして、見た目だけ揺らす（指示書 6.3・6.4） */
static void wake_area(s16 x, s16 y, s16 rad, u8 shake)
{
    u8 j;
    for (j = 0; j < NMAX; j++) {
        if (!st[j])
            continue;
        {
            s16 lim = rad + r88[st[j]];
            s16 dx = sx[j] - x, dy = sy[j] - y;
            if (dx < 0)
                dx = -dx;
            if (dy < 0)
                dy = -dy;
            if (dx < lim && dy < lim) {
                if (rest[j] >= REST_N)
                    wake_chain(j, 4);
                rest[j] = 0;
                if (shake && shk[j] < shake)
                    shk[j] = shake;
            }
        }
    }
}

static void landed(u8 i)
{
    flg[i] &= ~(F_GRACE | F_TOUCH);
    wake_area(sx[i], sy[i], r88[st[i]] + 256, 1);
}

#pragma opt_code_size
static void add_score(u16 v)
{
    g_score += v;
    if (g_score > 999999)
        g_score = 999999; /* 帯は 6 桁 */
}

/* 連鎖（演出 ⑤、2026-12-21）: 合体でできた石（ch_last）が、CH_GAP フレームのうちにまた合体したら連鎖とする（ch_n 連鎖目）。
   点は変えない（連続合体の倍率は採らないと決めている。docs/決定記録.md 2026-12-05）。かわりに:
   - 2 連鎖目から、合体の音を 1 連鎖ごとに全音高くし、光・輪・かけらを強くする（fx_merge）。数は出さない。
   - 3 連鎖目で NEXT を金槌に、4 連鎖目で賢者の石にする（作者の選んだ案、2026-12-21）。上の帯に「CHAIN BONUS!」 */
#define CH_GAP 60
#define CH_SHOW 90
static u8 ch_last, ch_n, ch_t, ch_show; /* ch_t が 0 なら ch_last は見ない */

/* 金槌が来てよいか。EASY では、石が PILE_Y より上まで積まれているときだけ（空いた箱に来ても捨てるしかない。作者の指摘 2026-12-24） */
static u8 piled(void)
{
    u8 j;
    if (!g_easy)
        return 1;
    for (j = 0; j < NMAX; j++)
        if (st[j] && !(flg[j] & F_GRACE) && sy[j] - r88[st[j]] < PILE_Y * 256)
            return 1;
    return 0;
}

static void chain_merge(u8 i, u8 j)
{
    if (ch_t && (i == ch_last || j == ch_last)) {
        u8 tool = ch_n == 2 ? HAMMER : PHILO; /* これから 3 連鎖目なら金槌、4 連鎖目からは賢者の石 */
        if (ch_n < 255)
            ch_n++;
        if (ch_n >= 3 && next_st != PHILO && (tool == PHILO || (next_st < HAMMER && piled()))) {
            next_st = tool;
            since_hm = 0;
            panel_draw();
            gband(10, 1, "CHAIN BONUS!");
            ch_show = CH_SHOW;
        }
    } else
        ch_n = 1;
    ch_last = i;
    ch_t = CH_GAP;
}

static u16 boom; /* 0 でなければ、竜が 2 つ以上いっしょに消えた（入った点）。game_main が見せ場を流す。
                    賢者の石で竜 1 つだけが消えたときは流さない（作者の指定 2026-12-25） */

/* 合体の演出（指示書 6.5・9章）: ヒットストップ → 音 → 得点とキラキラ */
static void fx_merge(u8 ns, s16 x, s16 y, u16 pts, u8 bonus)
{
    if (ns > g_best)
        g_best = ns;
    if (ns > max_st) {
        max_st = ns;
        panel_draw();
    }
    if (bonus) {
        hitstop = 10;
        pcm_req = PCM_ANVIL;
        sfx_play(SFX_BONUS);
        fx_popup(x, y, pts, 1);
        glow_set(NSTAGE, 10);
        shake_set(6);
        fx_sparkle(x, y, 3, 30);
        return;
    }
    fx_popup(x, y, pts, ns >= 9);
    if (ch_n >= 2)
        g_sfx_tr = (u8)((ch_n > 6 ? 5 : ch_n - 1) * 4); /* 合体の音は 1 段階ごとに全音下がるので、2 全音ずつ上げて
                                                            差し引き全音ずつ高くする（音源の上限で 6 連鎖まで） */
    if (ch_n >= 2) /* 連鎖: 小さい石でも光らせ、1 連鎖ごとに 1 ブロック広くする */
        glow_set(ns, (u8)((ns > 4 ? ns - 3 : 2) + ch_n - 2));
    else if (ns >= 5)
        glow_set(ns, ns - 3); /* 大きい石ほど広く: 5 段階目で 2 ブロック、11 段階目で 8 ブロック */
    if (ns >= 8)
        shake_set(ns - 6); /* 揺れ幅（ライン）: 8 段階目で 2、11 段階目で 5 */
    if (ch_n >= 3)
        shake_set(ch_n - 1); /* 3 連鎖目から小さく揺らす */
    if (ns <= 4) {
        hitstop = 1;
        sfx_play(SFX_MERGE2 + ns - 2);
        fx_sparkle(x, y, 2, (u8)(ns * 3));
    } else if (ns <= 6) {
        hitstop = 2;
        sfx_play(ch_n >= 2 ? SFX_MERGE2 + ns - 2 : SFX_HAMMER); /* 連鎖のときは音の高さで続きが分かる音にする */
        fx_sparkle(x, y, 3, (u8)(ns * 3));
    } else {
        hitstop = ns >= 9 ? 6 : 3;
        pcm_req = ns == NSTAGE ? PCM_BURNER : PCM_HAMMER;
        if (ch_n >= 2)
            sfx_play(SFX_MERGE2 + ns - 2); /* PCM のあとに鳴る */
        fx_sparkle(x, y, 3, (u8)(ns * 2));
    }
}

/* いぶしの倍率（docs/決定記録.md 2026-12-05）: ×1、×1.5、×2（いぶし銀）、×0.5（真っ黒） */
static u16 tarn_pts(u16 pts, u8 t)
{
    switch (tarn_level(t)) {
    case 1:
        return pts + (pts >> 1);
    case 2:
        return pts * 2;
    case 3:
        return pts > 1 ? pts >> 1 : 1;
    }
    return pts;
}

static void merge(u8 i, u8 j)
{
    u8 s = st[i], ph = (flg[i] | flg[j]) & F_PH; /* どちらかが後始末の対象なら、できた石も対象 */
    u16 pts;
    u8 t = (u8)((tarn[i] + tarn[j]) >> 1); /* 新しい石のいぶしは 2 つの平均 */
    s16 mx = (sx[i] + sx[j]) >> 1, my = (sy[i] + sy[j]) >> 1;
    st[j] = 0;
    chain_merge(i, j);
    if (s == NSTAGE) { /* ドラゴンどうし: 両方消えてボーナス（指示書 6.5）。点は次の段階があったときの 2 倍の 4096 */
        st[i] = 0;
        pts = tarn_pts(stone_score[NSTAGE - 1] * 2, t);
        add_score(pts);
        fx_merge(NSTAGE, mx, my, pts, 1);
        boom = pts;
        wake_area(mx, my, 12 * 256, 2);
        return;
    }
    s++;
    st[i] = s;
    sx[i] = qx[i] = mx;
    sy[i] = qy[i] = my;
    flg[i] = F_MERGED | ph;
    mcool[i] = MERGE_COOL; /* 連鎖を一段ずつ見せる */
    rest[i] = 0;
    tarn[i] = t;
    shk[i] = 0;
    pts = tarn_pts(stone_score[s - 1], t);
    add_score(pts);
    fx_merge(s, mx, my, pts, 0);
    wake_area(mx, my, r88[s] + 4 * 256, s >= 5 ? 2 : 0);
}

/* asm の solve() が積んだ合体の候補を処理する */
static void merges(void)
{
    u8 k;
    for (k = 0; k < g_nmerge; k++) {
        u8 i = g_mlist[k * 2], j = g_mlist[k * 2 + 1];
        if (st[i] && st[i] == st[j])
            merge(i, j);
    }
    g_nmerge = 0;
}

#pragma opt_code_speed

/* 1 フレームの物理（指示書 6章）。積分・当たり・壁・静止の判定は phys.s、合体と着地の後始末は C */
static void physics(u8 nf)
{
    u8 k;
    u16 t0 = timer_now(), t1;
    grp = (u8)g_steps & GRP_MASK; /* frame は 30fps のとき 2 ずつ進むので、ステップの数で回す */
    g_nf = nf;
    phys_pre(); /* 30fps のとき: 積分を 2 フレーム分して、当たりは 1 回（指示書 9章「物理は 2 回分まとめて進める」） */
    g_nmerge = 0;
    t1 = timer_now();
    g_perf_pre = t1 - t0;
    solve();
    merges();
    t0 = timer_now();
    g_perf_solve = t0 - t1;
    phys_post();
    if (g_ntouch) {
        for (k = 0; k < nord; k++) {
            u8 i = order[k];
            if (st[i] && (flg[i] & F_TOUCH))
                landed(i);
        }
    }
    g_perf_ppost = timer_now() - t0;
}

#pragma opt_code_size
/* 賢者の石・ふるい・竜の笛の後始末: 目印の付いた石が線を越えていたら消す。大きくした石も同じ（点はもう入っている） */
static void ph_sweep(u8 nf)
{
    u8 j;
    for (j = 0; j < NMAX; j++) {
        u8 s = st[j];
        if (s && (flg[j] & (F_PH | F_GRACE)) == F_PH && sy[j] - r88[s] < DEAD_Y * 256) {
            st[j] = 0;
            fx_sparkle(sx[j], sy[j], 2, 12);
            wake_area(sx[j], sy[j], r88[s] + 2 * 256, 0);
        }
    }
    if (ph_t > nf) {
        ph_t -= nf;
        return;
    }
    ph_t = 0;
    for (j = 0; j < NMAX; j++)
        flg[j] &= ~F_PH;
}

#pragma opt_code_speed
/* デッドライン（止まっている石も対象。指示書 10章）といぶし */
static void check(u8 nf)
{
    if (ph_t) { /* 後始末のあいだは、線を越えている時間を数えない */
        ph_sweep(nf);
        danger = 0;
        return;
    }
    if (g_dead) { /* phys_post が数えた */
        if (danger < 255)
            danger++;
        if (danger == 1)
            sfx_play(SFX_WARN);
        if (danger >= OVER_N && !g_nodie)
            over = 1;
    } else {
        danger = 0;
    }
}

/* ------------------------------------------------------------------ 道具 */
#pragma opt_code_size
static u8 has_big(void) /* FLUTE_S 段階目以上の石が箱にあるか */
{
    u8 j;
    for (j = 0; j < NMAX; j++)
        if (st[j] >= FLUTE_S)
            return 1;
    return 0;
}

/* 次に来るもの。石が 10 個以上あり、前の道具から TOOL_GAP 個以上たっていたら、1/8 で金槌、1/32 でるつぼ。
   石が PHILO_N 個以上なら、さらに金槌と同じ 1/8 で賢者の石（作者の指定 2026-12-19。はじめは 1/64）。
   EASY ではさらに、石が SIEVE_N 個以上なら 1/8 でふるい、FLUTE_S 段階目以上の石があれば 1/8 で竜の笛（2026-12-23）。
   道具は間隔の枠を分け合うので、種類を足しただけでは賢者の石が減ってかえって難しくなる。EASY は間隔も短い（TOOL_GAP_E）。
   EASY で天井の光が出ているあいだは、間隔さえあいていれば必ず道具が来る（引き直す。るつぼには条件が無いので必ず抜ける。2026-12-25）。
   NORMAL の出方は EASY を足す前とまったく同じ */
static u8 pick_next(void)
{
    if (g_nstones >= 10 && since_hm >= (g_easy ? TOOL_GAP_E : TOOL_GAP)) {
        u8 r, k = 0;
        do {
            r = rnd8();
            switch (r & 7) {
            case 0:
                if (piled())
                    k = HAMMER;
                break;
            case 1:
                if ((r & 31) == 1)
                    k = CRUCIBLE;
                break;
            case 2:
                if (g_easy && has_big())
                    k = FLUTE;
                break;
            case 4:
                if (g_nstones >= PHILO_N)
                    k = PHILO;
                break;
            case 6:
                if (g_easy && g_nstones >= SIEVE_N)
                    k = SIEVE;
                break;
            }
        } while (!k && g_easy && heat);
        if (k) {
            since_hm = 0;
            return k;
        }
    }
    if (since_hm < 255)
        since_hm++;
    return rnd_stone();
}

/* 金槌が石に当たった: 1 段階下げる（1 段階目は砕けて消える） */
static void hammer_hit(u8 i)
{
    u8 s = st[i];
    s16 x = sx[i], y = sy[i];
    g_hm_on = 0;
    g_hm_hits++;
    if (s == 1) {
        st[i] = 0;
    } else {
        st[i] = s - 1;
        rest[i] = 0;
        flg[i] &= F_GRACE;
    }
    hitstop = 3;
    pcm_req = PCM_HAMMER;
    sfx_play(SFX_HAMMER);
    fx_sparkle(x, y, 3, 8);
    wake_area(x, y, r88[s] + 2 * 256, 1);
}

/* 後始末を始める: いま箱にある石に目印を付け、1.5 秒のあいだ線を越えたら消す。
   賢者の石（作者の指定 2026-12-19）と、ふるい・竜の笛（同 2026-12-24） */
static void ph_start(void)
{
    u8 j;
    for (j = 0; j < NMAX; j++)
        if (st[j])
            flg[j] |= F_PH;
    ph_t = PH_T;
    danger = 0;
}

/* 石 j を箱から取り除き、支えを失った石を起こす。返すのはその石の点（いぶしの倍率つき） */
static u16 take(u8 j)
{
    u8 s = st[j];
    st[j] = 0;
    wake_area(sx[j], sy[j], r88[s] + 2 * 256, 0);
    return tarn_pts(stone_score[s - 1], tarn[j]);
}

/* 箱の中の lo〜hi 段階目の石を全部消す。点は消えた石 1 つずつの点に、それぞれのいぶしの倍率を掛けた和。
   るつぼ（docs/決定記録.md 2026-12-06）は触れた石 i と同じ段階、ふるい（EASY だけ。2026-12-23）は 1〜SIEVE_S 段階目 */
static void melt_hit(u8 i, u8 lo, u8 hi)
{
    u8 j, s;
    u16 pts = 0;
    s16 x = sx[i], y = sy[i];
    g_hm_on = 0;
    for (j = 0; j < NMAX; j++) {
        s = st[j];
        if (s && s >= lo && s <= hi)
            pts += take(j);
    }
    add_score(pts);
    hitstop = 8;
    pcm_req = PCM_BURNER;
    sfx_play(SFX_BONUS);
    if (pts)
        fx_popup(x, y, pts, 1);
    fx_sparkle(x, y, 3, 20);
}

/* 石 i を ns 段階目に育てる（賢者の石・竜の笛）。できた石はいぶしの無い新品。pts はこの道具で入る点の合計 */
static void grow(u8 i, u8 ns, u16 pts)
{
    s16 x = sx[i], y = sy[i];
    st[i] = ns;
    flg[i] = F_MERGED | F_PH; /* 育った石も後始末の対象（線を越えたら消える） */
    mcool[i] = MERGE_COOL;
    ch_last = i; /* 育った石がすぐ合体したら連鎖に数える */
    ch_n = 1;
    ch_t = CH_GAP;
    rest[i] = 0;
    tarn[i] = 0;
    shk[i] = 0;
    add_score(pts);
    if (ns > g_best)
        g_best = ns;
    if (ns > max_st) {
        max_st = ns;
        panel_draw();
    }
    hitstop = 12;
    pcm_req = PCM_ANVIL;
    sfx_play(SFX_BONUS);
    fx_popup(x, y, pts, 1);
    glow_set(ns, ns > 4 ? ns - 3 : 2); /* 賢者の石は小さい石でも光らせ、輪も出す（育った石がどれか分かるように） */
    if (ns >= 8)
        shake_set(ns - 6);
    fx_sparkle(x, y, 3, 30);
    wake_area(x, y, r88[ns] + 4 * 256, 2);
}

/* 竜の笛（EASY だけ。docs/決定記録.md 2026-12-23）: どれかの石に触れたら、箱の中の竜以外でいちばん大きい石
   （同じ大きさなら下の石）を 1 段階上げる。竜しか無ければ何も起きない */
static void flute_hit(void)
{
    u8 j, k = 0, s = 0;
    g_hm_on = 0;
    g_fl_hits++;
    ph_start();
    for (j = 0; j < NMAX; j++) {
        u8 t = st[j];
        if (t && t < NSTAGE && (t > s || (t == s && sy[j] > sy[k]))) {
            s = t;
            k = j;
        }
    }
    if (s)
        grow(k, s + 1, stone_score[s]);
}

/* 賢者の石が石に触れた: その石と同じ段階の石を箱の中から全部集め、上の段階の石 1 個にまとめる
   （docs/決定記録.md 2026-12-18）。集めた石が 4 個以上なら 2 段階上。まとめた石はいぶしの無い新品。
   ドラゴンに触れたら、ドラゴンを全部ボーナスとして消す（ドラゴンどうしの合体と同じ点）。
   点は集めた石 1 つずつの点（いぶしの倍率つき）と、できた石の点の和 */
static void philo_hit(u8 i)
{
    u8 s = st[i], j, n = 0, ns;
    u16 pts = 0;
    s16 x, y;
    g_hm_on = 0;
    g_ph_hits++;
    ph_start();
    /* 大きくするのは、集める石のうちいちばん下の石（線からはみ出しにくい） */
    for (j = 0; j < NMAX; j++)
        if (st[j] == s && sy[j] > sy[i])
            i = j;
    x = sx[i];
    y = sy[i];
    for (j = 0; j < NMAX; j++) {
        if (st[j] == s && j != i) {
            pts += take(j);
            n++;
        }
    }
    pts += tarn_pts(stone_score[s - 1], tarn[i]);
    if (s == NSTAGE) {
        st[i] = 0;
        pts += stone_score[NSTAGE - 1] * 2 * (n + 1);
        add_score(pts);
        fx_merge(NSTAGE, x, y, pts, 1);
        if (n)
            boom = pts;
        wake_area(x, y, 12 * 256, 2);
        return;
    }
    ns = s + (n >= 3 ? 2 : 1);
    if (ns > NSTAGE)
        ns = NSTAGE;
    grow(i, ns, pts + stone_score[ns - 1]);
}

#pragma opt_code_speed

/* v 以下でいちばん大きい整数の平方根（v は 6400 まで） */
static u8 isqrt16(u16 v)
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

/* 道具の先端（1 点）が、縦の線 x（8.8）を y0（8.8）から下へ進んだとき最初に当たる石。
   当たる高さ（1/8 ブロック）を *ty に入れる。無ければ 0xFF（docs/決定記録.md 2026-12-18: 先端だけで当てる） */
static u8 tool_target(s16 x, s16 y0, s16 *ty)
{
    u8 i, best = 0xFF;
    s16 by = FLOOR_Y * 8, y8 = y0 >> 5;
    for (i = 0; i < NMAX; i++) {
        s16 dx, top, bot;
        u8 r, h;
        if (!st[i])
            continue;
        r = r8[st[i]];
        dx = (sx[i] - x) >> 5;
        if (dx < 0)
            dx = -dx;
        if (dx >= r)
            continue;
        h = isqrt16((u16)r * r - (u16)dx * (u16)dx);
        top = (sy[i] >> 5) - h;
        bot = (sy[i] >> 5) + h;
        if (bot <= y8) /* 先端より上だけにある石 */
            continue;
        if (top < y8)
            top = y8; /* 先端がもう石の中にある */
        if (top < by) {
            by = top;
            best = i;
        }
    }
    *ty = by;
    return best;
}

#pragma opt_code_size
/* 落ちている道具を nf フレーム分進め、先端が石に届いたら、金槌は叩き、るつぼは溶かし、賢者の石はまとめ、ふるいは小石を落とし、竜の笛は育てる。
   当たりは頭の下の真ん中の 1 点だけ（隣の大きい石のふちに当たらないように。作者の指摘 2026-12-18） */
static void hammer_step(u8 nf)
{
    s16 ty, y0;
    u8 i;
    if (!g_hm_on)
        return;
    y0 = hm_y + HM_R; /* 進む前の先端 */
    while (nf--) {
        hm_vy += GRAV;
        if (hm_vy > VMAX)
            hm_vy = VMAX;
        hm_y += hm_vy;
    }
    i = tool_target(hm_x, y0, &ty);
    if (i != 0xFF && ((hm_y + HM_R) >> 5) >= ty) { /* 途中の石を飛び越さないよう、進んだ区間でまとめて調べる */
        hm_y = (ty << 5) - HM_R;
        switch (g_hm_kind) {
        case CRUCIBLE:
            g_cr_hits++;
            melt_hit(i, st[i], st[i]);
            break;
        case PHILO:
            philo_hit(i);
            break;
        case SIEVE:
            g_sv_hits++;
            ph_start();
            melt_hit(i, 1, SIEVE_S);
            break;
        case FLUTE:
            flute_hit();
            break;
        default:
            hammer_hit(i);
        }
        return;
    }
    if (hm_y + HM_R >= FLOOR_Y * 256) /* 床まで落ちた: 何もせず消える */
        g_hm_on = 0;
}

/* ------------------------------------------------------------------ 操作 */
#pragma opt_code_size
static u8 clamp_hold(void) /* 壁で止めたら 1 */
{
    s16 r = hold_st >= HAMMER ? 128 : r88[hold_st]; /* 道具は先端（1 点）が壁ぎわの列まで行ける（作者の頼み 2026-12-18） */
    s16 l = BOX_L * 256 + r;
    r = BOX_R * 256 - r;
    if (hold_x < l) {
        hold_x = l;
        return 1;
    }
    if (hold_x > r) {
        hold_x = r;
        return 1;
    }
    return 0;
}

/* 道具を箱の枠の外へ出す・中へ戻す（作者の指定 2026-12-24）。枠の外で落とすと、落ちずに消える = 使わずに捨てる。
   外は毎フレーム描き直さないので、出入りのたびに draw_out() が重ねる所（上の OUT_H 行）を元に戻し、全体の差分を送る */
static void set_out(u8 o)
{
    hold_out = o;
    wall_n = 0;
    g_pen = 0;
    bb_rect(0, 0, BOX_L, OUT_H);
    bb_rect(OUT_X, 0, 6, 6);
    bb_rect(OUT_X, 6, 1, OUT_H - 6);
    g_pen = 1;
    bb_rect(BOX_L - 1, DEAD_Y - 1, 1, OUT_H - DEAD_Y + 1); /* 左の壁 */
    g_pen = 3;
    bb_rect(44, 5, 5, 1); /* パネルの枠の上と左の辺 */
    bb_rect(44, 5, 1, OUT_H - 5);
    lattice(0, 0, BOX_L, OUT_H);
    lattice(OUT_X, 0, OUT_X + 6, 6);
    lattice(OUT_X, 6, OUT_X + 1, OUT_H);
    panel_draw(); /* × が NEXT の文字にかかるので、中も描き直す */
}

static void released(void) /* 手を離した: 次が出るまで待つ */
{
    hold_st = 0;
    cool = COOL_N;
    sfx_play(SFX_DROP);
}

static void drop(void)
{
    u8 i;
    if (hold_out) { /* 枠の外: 落ちずに消える */
        fx_sparkle(hold_x, 3 * 256, 2, 8);
        set_out(0);
        released();
        return;
    }
    if (hold_st >= HAMMER) {
        g_hm_on = 1;
        g_hm_kind = hold_st;
        hm_x = hold_x;
        hm_y = DEAD_Y * 256 - HM_R;
        hm_vy = 0;
        released();
        return;
    }
    for (i = 0; i < NMAX; i++)
        if (!st[i])
            break;
    if (i == NMAX)
        return; /* 64 個で満杯（指示書 6.6） */
    if (hold_st > g_best)
        g_best = hold_st;
    st[i] = hold_st;
    sx[i] = qx[i] = hold_x;
    sy[i] = qy[i] = DEAD_Y * 256 - r88[hold_st];
    flg[i] = F_GRACE;
    mcool[i] = 0;
    rest[i] = 0;
    tarn[i] = 0;
    shk[i] = 0;
    { /* 合体や金槌で消えた石の番号は、次の solve() まで order に残っている。その番号を使い直したときに
         もう一度足すと、同じ石が 2 回並び、自分自身と合体し続けて一段ずつ大きくなる */
        u8 k;
        for (k = 0; k < nord; k++)
            if (order[k] == i)
                break;
        if (k == nord)
            order[nord++] = i;
    }
    released();
}

static void control(void)
{
    u8 in = in_now;
    if (g_auto) {
        in = 0;
        if (hold_st) {
            u8 hx = (u8)(hold_x >> 8);
            if (hx + 1 < auto_tx)
                in = IN_RIGHT;
            else if (hx > auto_tx + 1)
                in = IN_LEFT;
            else if (!(rnd8() & 7))
                in_edge |= IN_A;
        }
    }
    if (cool && !--cool) {
        hold_st = next_st;
        next_st = pick_next();
        auto_tx = (u8)(BOX_L + 2 + rnd8() % (BOX_R - BOX_L - 4));
        clamp_hold();
        panel_draw();
        gband(22, 1, hold_st >= HAMMER ? "SKIP" : "    ");
    }
    if (!hold_st)
        return;
    if (hold_out) {
        if (in & (hold_out == OUT_L ? IN_RIGHT : IN_LEFT))
            set_out(0);
    } else if (in & (IN_LEFT | IN_RIGHT)) {
        s16 sp = hold_n > 10 ? 256 : 128;
        if (hold_n < 255)
            hold_n++;
        if (in & IN_LEFT)
            hold_x -= sp;
        else
            hold_x += sp;
        /* 道具は壁でいったん止まり、押し直すか押し続けると枠の外へ出る（壁ぎわの石を狙って行き過ぎないように） */
        if (!clamp_hold())
            wall_n = 0;
        else if (hold_st >= HAMMER && ((in_edge & (IN_LEFT | IN_RIGHT)) || ++wall_n > WALL_N))
            set_out(in & IN_LEFT ? OUT_L : OUT_R);
    } else {
        hold_n = wall_n = 0;
    }
    if (in_edge & IN_A)
        drop();
}

#pragma opt_code_speed
/* nf フレーム分（1 か 2）進める */
static void step(u8 nf)
{
    u16 t0 = timer_now();
    frame++;
    g_steps++;
    control();
    in_edge = 0;
    if (nf == 2) {
        frame++;
        control();
    }
    tarn_cnt += nf;
    g_tarn_go = 0;
    if (tarn_cnt >= TARN_F) { /* いぶしは phys_post が進める */
        tarn_cnt -= TARN_F;
        g_tarn_go = 1;
    }
    physics(nf);
    hammer_step(nf);
    {
        u16 t1 = timer_now();
        check(nf);
        g_perf_post = timer_now() - t1;
    }
    g_perf_phys = timer_now() - t0;
}

#pragma opt_code_size
static void band_score(void)
{
    band_num(7, 0, g_score, 6);
    shown_score = g_score;
}

static void band_init(void)
{
    gband(0, 0, " SCORE 000000        HI 000000  ");
    gband(0, 1, "                                ");
    if (g_easy)
        gband(1, 1, "EASY");
    band_num(24, 0, g_rank[g_easy][0], 6);
}

static void game_init(void)
{
    u8 i;
    init_tables();
    for (i = 0; i < NMAX; i++)
        st[i] = 0;
    nord = 0;
    frame = 0;
    danger = over = paused = hitstop = ph_t = glow_t = ring_t = sh_t = g_shake_t = ch_t = ch_show = 0;
    boom = 0;
    pcm_req = 0xFF;
    g_score = 0;
    max_st = 5;
    g_best = 0;
    hold_st = rnd_stone();
    next_st = rnd_stone();
    hold_x = (BOX_L + BOX_R) * 128;
    cool = 0;
    hold_n = hold_out = wall_n = heat = 0;
    pop_t[0] = pop_t[1] = 0;
    spk_t[0] = spk_t[1] = spk_t[2] = 0;
    auto_tx = 20;
    g_hm_on = g_hm_hits = g_cr_hits = g_ph_hits = g_sv_hits = g_fl_hits = 0;
    since_hm = 0;
    tarn_cnt = g_tarn_go = 0;
    g_frames = g_steps = 0;
    for (i = 0; i < 3; i++)
        spr_pattern(i, i < 2 ? theme_spk + i * 32 : spr_pats);
    panel_cnt = 0;
    bg_init();
    field_init();
    band_init();
    band_score();
    in_prev = 0xFF;
}

static u8 slen(const u8 *p)
{
    u8 n = 0;
    while (p[n])
        n++;
    return n;
}

static void game_over_show(void)
{
    u8 i, t;
    bgm_play(BGM_OVER); /* くり返さない短い曲 */
    for (i = 0; i < NMAX; i++) /* 全部の石が黒ずむ */
        if (st[i])
            tarn[i] = 100;
    g_hm_on = 0;
    hold_st = 0;
    danger = 0;
    for (t = 0; t < 200; t++) {
        wait_frame();
        draw();
        g_pen = 0;
        if (theme_over[10]) { /* テーマ: ゲームオーバーの文字が 2 行（MERGE MODE の TOO MANY / OPEN PRS） */
            bb_rect(3, 20, 39, 15); /* 箱の内側（2〜41）いっぱい。9 文字は 35 ブロック */
            g_pen = 15;
            bb_text(5 + (9 - slen(theme_over)) * 2, 22, (const char *)theme_over);
            bb_text(5 + (9 - slen(theme_over + 10)) * 2, 28, (const char *)theme_over + 10);
        } else {
            bb_rect(3, 23, 39, 9);
            g_pen = 15;
            bb_text(5 + (9 - slen(theme_over)) * 2, 25, (const char *)theme_over);
        }
        present(0);
        spr_update();
        if (t == 40)
            pcm_play(PCM_ANVIL);
        in_now = input_read();
        if (t > 70 && (in_now & IN_A) && !(in_prev & IN_A))
            break;
        in_prev = in_now;
    }
}

/* 曲名の i 行目（空白の前か後ろ）を、箱の真ん中に描く */
static void song_line(u8 y, const char *s, u8 i)
{
    char buf[11];
    u8 n = 0;
    if (i) {
        while (*s && *s != ' ')
            s++;
        if (*s)
            s++;
    }
    while (s[n] && s[n] != ' ' && n < 10) {
        buf[n] = s[n];
        n++;
    }
    buf[n] = 0;
    bb_text(5 + (9 - n) * 2, y, buf);
}

/* 曲を選ぶ（左右で替えるとその曲が鳴る。スペースで決めて始める。docs/決定記録.md 2026-12-18） */
static void song_select(void)
{
    static const char *const names[NBGM] = BGM_NAMES;
    char num[8]; /* モジュールの初期値つきの変数は使えないので、その場で作る */
    u8 s = g_song, e;
    if (s >= NBGM_GAME)
        s = 0;
    bgm_play(BGM_GAME + s);
    in_prev = 0xFF;
    for (;;) {
        wait_frame();
        in_now = input_read();
        e = in_now & ~in_prev;
        in_prev = in_now;
        if (e & (IN_LEFT | IN_RIGHT)) {
            s = (e & IN_LEFT) ? (s ? s - 1 : NBGM_GAME - 1) : (s + 1 == NBGM_GAME ? 0 : s + 1);
            bgm_play(BGM_GAME + s);
        }
        if (e & IN_A)
            break;
        draw();
        g_pen = 0;
        bb_rect(3, 12, 39, 32);
        g_pen = 3;
        bb_text(13, 14, "MUSIC");
        num[0] = '<';
        num[1] = num[5] = ' ';
        num[2] = '1' + s;
        num[3] = '/';
        num[4] = '0' + NBGM_GAME;
        num[6] = '>';
        num[7] = 0;
        g_pen = 14;
        bb_text(9, 21, num);
        g_pen = 4;
        song_line(30, names[BGM_GAME + s], 0);
        song_line(36, names[BGM_GAME + s], 1);
        present(full_cnt ? 2 : (panel_cnt ? 1 : 0));
        if (full_cnt)
            full_cnt--;
        else if (panel_cnt)
            panel_cnt--;
        spr_update();
    }
    g_song = s;
    in_prev = in_now;
    full_cnt = 2; /* 箱を消す */
}

void game_main(void)
{
    u8 n;
    game_init();
    song_select();
    sfx_play(SFX_START);
    wait_frame();
    for (;;) {
        n = wait_frame();
        if (n > 2)
            n = 2; /* 1 フレームに収まらないときは 30fps（物理は 2 回分まとめて進める。指示書 9章） */
        in_now = input_read();
        in_edge |= in_now & ~in_prev;
        in_prev = in_now;
        if (in_edge & IN_F1) { /* 一時停止（本体のポーズキーには頼らない） */
            in_edge &= ~IN_F1;
            paused ^= 1;
            if (paused) {
                g_snd_on = 0;
                snd_silence();
                band_text(14, 0, "PAUSE");
            } else {
                gband(14, 0, "     ");
                g_snd_on = 1;
            }
            sfx_play(SFX_PAUSE);
        }
        if (!paused) {
            if (ch_t)
                ch_t--;
            if (ch_show && !--ch_show)
                gband(10, 1, "            ");
        }
        if (paused) {
            if (in_edge & IN_ESC) {
                paused = 0;
                g_snd_on = 1;
                gband(14, 0, "     ");
                over = 1;
            }
            in_edge = 0;
        } else {
            while (n) {
                if (hitstop) {
                    hitstop--;
                    n--;
                    continue;
                }
                step(n); /* 遅れているときは残りをまとめて 1 回で進める */
                n = 0;
            }
        }
        if (boom) { /* 対消滅の見せ場（src/title/boom.c）。裏画面には、消える前の竜がまだ描いてある */
            band_score();
            boom_run(POS(pop_bx, pop_by), boom);
            boom = hitstop = 0;
            pcm_req = 0xFF; /* 音と揺れは見せ場の中で済んでいる */
            field_init();
            in_prev = 0xFF; /* 見ているあいだに押したキーで石を落とさない */
            sfx_play(SFX_BONUS);
            wait_frame();
        }
        {
            u16 t0 = timer_now();
            draw();
            g_perf_draw = timer_now() - t0;
        }
        present(full_cnt ? 2 : (panel_cnt ? 1 : 0));
        if (full_cnt)
            full_cnt--;
        else if (panel_cnt)
            panel_cnt--;
        spr_update();
        if (shown_score != g_score)
            band_score();
        g_frames++;
        if (pcm_req != 0xFF) {
            pcm_play(pcm_req);
            pcm_req = 0xFF;
            wait_frame(); /* 止まっていた間の時間は数えない */
        }
        if (over)
            break;
    }
    g_shake_t = 0;
    game_over_show();
    spr_clear();
    spr_flush();
    g_last_score = g_score;
}

void mod_main(void)
{
    game_main();
}

void mod_sub(void)
{
    game_main();
}
