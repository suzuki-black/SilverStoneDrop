/* sys.h — 常駐部（ページ1）の関数と共有の定数。ゲーム・タイトルのモジュールからも使う */
#ifndef SYS_H
#define SYS_H

typedef unsigned char u8;
typedef signed char s8;
typedef unsigned int u16;
typedef signed int s16;
typedef unsigned long u32;

/* src/res/mem.inc と同じ値 */
#define SEG_GAME 1
#define SEG_RES 2
#define SEG_TITLE 3
#define SEG_PCM 4
#define SEG_PCM2 5
#define SEG_THEME0 6 /* テーマの塊（src/res/mem.inc） */
#define SEG_THEME1 7
#define SEG_MUSIC 8 /* 曲（src/res/mem.inc） */
#define V_SEGS (*(volatile u8 *)0xC002)

/* src/res/vdp.inc と同じ値 */
#define VR_PGT3A 0x0000
#define VR_PGT3B 0x0800
#define VR_PNT3 0x1000
#define VR_PNT1 0x1400
#define VR_CT1 0x1800
#define VR_SAT 0x1B00
#define VR_FONT 0x2000
#define VR_SPG 0x3800

/* 入力（input_read）のビット */
#define IN_UP 0x01
#define IN_DOWN 0x02
#define IN_LEFT 0x04
#define IN_RIGHT 0x08
#define IN_A 0x10
#define IN_B 0x20
#define IN_F1 0x40
#define IN_ESC 0x80

/* PCM の番号（tools/gen_pcm.py） */
#define PCM_HAMMER 0
#define PCM_BURNER 1
#define PCM_ANVIL 2
#define PCM_VOICE 3 /* タイトルの声（tools/gen_voice.py） */

/* sys.s */
extern u8 backbuf[1536];
extern volatile u16 g_tick;
extern volatile u8 g_front, g_flip_req, g_snd_on;
/* 画面の分け方（次の垂直帰線から）。0 = 上 16 ラインだけ SCREEN 1、
   1 = タイトル: さらにライン 100〜111 と 172〜191 も SCREEN 1（帯の文字の行 13 と 22 が見える） */
extern volatile u8 g_split_sel;
/* 画面を揺らす演出: g_shake_t フレームのあいだ、下の帯を ±g_shake_a ラインで交互にずらす（sys.s の split_top） */
extern volatile u8 g_shake, g_shake_t, g_shake_a;
extern u8 g_pen;
extern u16 g_len;
extern u16 g_vdp_us;
void sys_install(void);
void vdp_split_on(void);
void vdp_reg(u8 reg, u8 val);
u8 wait_frame(void);
void vram_write(u16 vaddr, const void *src);
void vram_fill(u16 vaddr, u16 val);
void present(u8 mode); /* 0 = プレイフィールドの差分、1 = 全体の差分、2 = 全体を送る */
void bb_copy(const u8 *src);
void bb_fill(u8 v);
void bb_plot(u16 pos, u16 col);
void bb_stone(const u8 *gfx, u16 pos);
u8 input_read(void);
void fm_write(u8 reg, u8 val);
u16 timer_now(void);
u16 mulhi(u16 a, u16 b);
void seg2(u8 seg);
void pcm_play(u8 id);

#define POS(x, y) ((u16)(x) | ((u16)(y) << 8))

/* 生成したデータ（tools/gen_gfx.py res） */
extern const u8 palette[32];       /* ここから下の「テーマ」の印のものは、テーマの塊（src/res/mem.inc・tools/gen_gfx.py） */
extern const u8 theme_spk[64];     /* テーマ: 合体のエフェクトのスプライト 2 コマ */
extern const u8 theme_par[8];      /* テーマ: 得点の表示の色、得点の後ろに付ける文字（0 = なし）、エフェクトの色 2 つ */
extern const u8 theme_over[20];    /* テーマ: ゲームオーバーの文字 2 行（10 バイトずつ、0 で終わり） */
extern const char theme_name[12];  /* テーマ: 名前（コンフィグ画面に出す） */
extern u8 g_theme;                 /* いまのテーマ（0 = 宝石版、1 = MERGE MODE） */
#define NTHEME 2
void theme_set(u8 t);              /* テーマの塊を写す。あとで pal_load() */
void pal_load(void);
extern const u8 bfont[64 * 5];
extern const u8 band_font[]; /* 帯の文字: (文字コード, 8 バイト) の並び、0 で終わり */
extern const u8 stone_icon[24];  /* テーマ */
extern const u8 stone_diam[12];
extern const u16 stone_score[12]; /* その段階の石ができたときの点 2^(n-1)（docs/決定記録.md 2026-12-05） */

/* scr.c — 画面 */
void scr_init(void);
void bb_rect(u8 x, u8 y, u8 w, u8 h);         /* 色は g_pen */
void bb_text(u8 x, u8 y, const char *s);       /* 3×5 のブロック文字、色は g_pen。1 文字 = 横 4 ブロック */
void bb_icon(u8 x, u8 y, u8 stage);            /* 3×3 の小さな印 */
void band_text(u8 x, u8 y, const char *s);     /* 上の帯（SCREEN 1）に文字 */
void band_num(u8 x, u8 y, u32 v, u8 digits);
void spr_clear(void);
void spr_flush(void);                          /* g_sat を VRAM へ */
extern u8 g_sat[4 * 8 + 1];
void spr_pattern(u8 no, const u8 *p32);

/* snd.c — 音 */
void snd_init(void);
void bgm_play(u8 song); /* BGM_xxx（music.h）。BGM_OFF で止める */
u8 bgm_busy(void);      /* 1 = 曲が鳴っている（くり返さない曲が終わったら 0） */
void mus_map(u8 seg);
void mus_unmap(void);
extern u8 g_pg2;
extern u8 g_song;
void sfx_play(u8 id);
extern u8 g_sfx_tr; /* 次の sfx_play だけ、効果音を上げる半音数（連鎖） */
void snd_tick(void);
void snd_silence(void);

/* main.c */
u8 rnd8(void);
void rnd_seed(u16 s);
void boom_run(u16 c, u16 pts); /* 対消滅の見せ場。c = 中心のブロック（POS）。終わると裏画面は空 */
extern u32 g_score, g_last_score; /* 6 桁（999999 で止める） */
extern u8 g_easy;       /* 難易度: 0 = NORMAL、1 = EASY（タイトルで選ぶ。docs/決定記録.md 2026-12-23） */
extern u32 g_rank[2][5]; /* ランキング。難易度ごと（[g_easy]） */
extern char g_rank_name[2][5][3]; /* ランキングの名前。3 文字まで、残りは 0（全部 0 なら名前なし）。src/title/title.c が書く */
extern char g_name[3];  /* 前に入れた名前。次の名前入れの最初に出す */
extern u8 g_rank_new;   /* 今回の得点が入った順位（0〜4）、入らなければ 0xFF */
extern u8 g_best;       /* 今回いちばん大きく育てた石の段階（1〜12） */

/* ページ2 のモジュールの入口（src/game/modhead.s・src/title/modhead.s） */
#define MOD_MAIN ((void (*)(void))0x8000)
#define MOD_SUB ((void (*)(void))0x8003)
#define MOD_BOOM ((void (*)(u16, u16))0x8006) /* 対消滅の見せ場（src/title/boomhead.s） */

#endif
