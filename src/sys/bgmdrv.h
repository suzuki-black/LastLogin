/* SPDX-License-Identifier: MIT */
/* bgmdrv.h — OPLL（MSX-MUSIC）の割り込みドライバ。9 音、または 6 音 + リズム 5 音（曲ごと）。
 * 効果音（ジングル）は末尾 2 音を一時的に借りて鳴らす。曲のデータは tools/mml.py が作る。 */
#ifndef SYS_BGMDRV_H
#define SYS_BGMDRV_H
#include "../types.h"

/* 1 トラックの状態。曲は最大 9 音 + リズム 1 本、効果音は 2 本 */
typedef struct {
    u16 pos, loop;          /* 読んでいる位置と、曲の繰り返し位置（0 = 無い） */
    u16 lp_pos[2];          /* [ ]n の戻り先 */
    u8  lp_cnt[2], lp_sp;
    u8  wait, gate, goff;   /* 残りフレーム / 音の終わりの何フレーム前で切るか / いまの音で切る残りフレーム */
    u8  inst, hi, lo, on, sus;
    s8  detune;
} BgmCh;
#define BGM_TRACKS 10
#define SFX_TRACKS 2

void opll_w(u8 reg, u8 val);
void bgm_isr(void);
void bgm_install(void);      /* 起動時に 1 回: H.TIMI へつなぐ */
void bgm_play(u8 song);      /* 0 = 止める。同じ曲なら何もしない */
void bgm_sfx(u8 song);       /* 効果音を重ねる（鳴っている効果音は打ち切る） */
void bgm_hold(void);         /* ディスク・長い PCM の前: 音を消して止める */
void bgm_release(void);      /* その後: 同じ音を鳴らし直して続きから */
u8   bgm_playing(void);      /* 曲か効果音が進んでいれば 1（1 回きりの曲の終わりを待つ） */
#endif
