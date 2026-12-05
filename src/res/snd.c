/* snd.c — OPLL（MSX-MUSIC）と PSG のドライバ。H.TIMI（60Hz）から snd_tick が呼ばれる（指示書 8.1）
 *
 * BGM: メロディ ch0〜4（ch0 の主旋律は自作の音色）＋ リズム（リズムモード）。効果音: ch5。
 * PSG: A = 主旋律を少しずらして重ねる（デチューン）、C = ドラムのノイズ。B は使わない。
 * データの形は tools/gen_music.py の説明のとおり。
 */
#include "sys.h"

#define PSG_DETUNE 1 /* 0 にすると PSG の重ね（デチューン）を止める（作者: 合わなければ後で取るかも） */
#define PSG_DRUM 1   /* 0 にするとドラムの PSG ノイズを止める */
#define LEAD_VOL 10  /* PSG の重ねの音量（0〜15） */

__sfr __at 0xA0 psg_adr;
__sfr __at 0xA1 psg_dat;
extern const u16 psg_tab[128];
static u8 lead_vol, lead_cnt, drum_vol, drum_dec;

/* 割り込みの中（snd_tick）か、DI のあいだに呼ぶ */
static void psg_write(u8 r, u8 v)
{
    psg_adr = r;
    psg_dat = v;
}

extern const u8 *const bgm_song0[6];
extern const u8 *const sfx_tab[];
extern const u8 fm_custom[8];
extern const u16 fnum_tab[128];

typedef struct {
    const u8 *p;
    const u8 *loop;
    u8 wait;
    u8 gate;
    u8 hi; /* 0x20+ch に書いた値（キーオンの bit4 を含む） */
    u8 live;
} Trk;

static Trk trk[7]; /* 0〜4 メロディ、5 効果音（ch5）、6 リズム */
static u8 bgm_on;

static void key_off(u8 ch)
{
    Trk *t = &trk[ch];
    t->hi &= (u8)~0x10;
    fm_write(0x20 + ch, t->hi);
    if (ch == 0 && lead_vol) {
        lead_vol = 0;
        psg_write(8, 0);
    }
}

void snd_silence(void)
{
    u8 ch;
    __asm__("di"); /* PSG の番地と値の書き込みのあいだに割り込みを入れない */
    for (ch = 0; ch < 6; ch++)
        key_off(ch);
    fm_write(0x0E, 0x20);
    psg_write(8, 0);
    psg_write(10, 0);
    lead_vol = drum_vol = 0;
    __asm__("ei");
}

void snd_init(void)
{
    u8 i;
    for (i = 0; i < 8; i++)
        fm_write(i, fm_custom[i]);
    /* リズム用の音程（標準的な値）と音量 */
    fm_write(0x16, 0x20);
    fm_write(0x17, 0x50);
    fm_write(0x18, 0xC0);
    fm_write(0x26, 0x05);
    fm_write(0x27, 0x05);
    fm_write(0x28, 0x01);
    fm_write(0x36, 0x03);
    fm_write(0x37, 0x54);
    fm_write(0x38, 0x24);
    fm_write(0x0E, 0x20);
    for (i = 0; i < 6; i++) {
        trk[i].hi = 0;
        fm_write(0x30 + i, 0x0F);
        key_off(i);
    }
    __asm__("di");
    psg_write(7, 0x9E); /* トーン A とノイズ C だけ。bit7 = 1（B ポートは出力）、bit6 = 0（A ポートは入力） */
    psg_write(8, 0);
    psg_write(9, 0);
    psg_write(10, 0);
    __asm__("ei");
}

void bgm_play(u8 on)
{
    u8 i;
    __asm__("di");
    bgm_on = 0;
    if (on) {
        for (i = 0; i < 5; i++) {
            trk[i].p = bgm_song0[i];
            trk[i].loop = 0;
            trk[i].wait = 1;
            trk[i].gate = 0;
            trk[i].live = 1;
        }
        trk[6].p = bgm_song0[5];
        trk[6].loop = 0;
        trk[6].wait = 1;
        trk[6].live = 1;
        bgm_on = 1;
    }
    __asm__("ei");
    if (!on)
        snd_silence();
}

void sfx_play(u8 id)
{
    __asm__("di");
    trk[5].p = sfx_tab[id];
    trk[5].loop = 0;
    trk[5].wait = 1;
    trk[5].gate = 0;
    trk[5].live = 1;
    __asm__("ei");
}

/* 1 トラックを 1 ティック進める。ch = OPLL のチャンネル（6 = リズム） */
static void tick(u8 ch)
{
    Trk *t = &trk[ch];
    u8 b;
    if (!t->live)
        return;
    if (--t->wait) {
        if (t->wait == t->gate && ch < 6)
            key_off(ch);
        return;
    }
    for (;;) {
        b = *t->p++;
        if (b < 0x80) {
            u8 d = *t->p++;
            if (ch == 6) {
                fm_write(0x0E, 0x20);
                if (b)
                    fm_write(0x0E, 0x20 | b);
#if PSG_DRUM
                if (b & 0x08) { /* スネア: 太いノイズ */
                    psg_write(6, 6);
                    drum_vol = 12;
                    drum_dec = 2;
                } else if (b & 0x02) { /* シンバル */
                    psg_write(6, 2);
                    drum_vol = 10;
                    drum_dec = 1;
                } else if (b & 0x01) { /* ハイハット: 細く短いノイズ */
                    psg_write(6, 1);
                    drum_vol = 8;
                    drum_dec = 3;
                }
                if (b & 0x0B)
                    psg_write(10, drum_vol);
#endif
            } else {
                u16 f = fnum_tab[b];
                key_off(ch);
                fm_write(0x10 + ch, (u8)f);
                t->hi = (u8)(f >> 8) | 0x10;
                fm_write(0x20 + ch, t->hi);
#if PSG_DETUNE
                if (ch == 0) { /* 主旋律を PSG で少しずらして重ねる */
                    u16 pp = psg_tab[b];
                    psg_write(0, (u8)pp);
                    psg_write(1, (u8)(pp >> 8));
                    lead_vol = LEAD_VOL;
                    lead_cnt = 0;
                    psg_write(8, lead_vol);
                }
#endif
            }
            t->wait = d;
            return;
        }
        switch (b) {
        case 0x80:
            if (ch < 6)
                key_off(ch);
            else
                fm_write(0x0E, 0x20);
            t->wait = *t->p++;
            return;
        case 0x81:
            fm_write(0x30 + ch, *t->p++);
            break;
        case 0x82:
            t->loop = t->p;
            break;
        case 0x83:
            if (t->loop) {
                t->p = t->loop;
                break;
            }
            /* fall through */
        default: /* 0xFF: 終わり */
            t->live = 0;
            if (ch < 6)
                key_off(ch);
            return;
        case 0x84:
            t->gate = *t->p++;
            break;
        }
    }
}

void snd_tick(void)
{
    u8 ch;
    if (lead_vol > 6 && ++lead_cnt >= 6) { /* 重ねの音はゆっくり小さくする */
        lead_cnt = 0;
        psg_write(8, --lead_vol);
    }
    if (drum_vol) {
        drum_vol = drum_vol > drum_dec ? drum_vol - drum_dec : 0;
        psg_write(10, drum_vol);
    }
    if (bgm_on) {
        for (ch = 0; ch < 5; ch++)
            tick(ch);
        tick(6);
    }
    tick(5);
}
