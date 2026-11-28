/* SPDX-License-Identifier: MIT */
/* anim.h — ページの飾りの動き（UI_ANIM バンク）: 右から左へ流れる文字と、画像（2 枚の絵なら交互に出す） */
#ifndef UI_ANIM_H
#define UI_ANIM_H
#include "../types.h"
#define MQ_PAGE   0         /* ページの中の 1 本 */
#define MQ_STATUS 1         /* ステータスバー（当時の JavaScript の飾り） */
typedef struct { u16 text; s16 pos; u16 w; u8 dy, fg, bg, on; } Marquee;
void anim_start(u8 k);      /* g_mq[k] の text / dy / fg / bg を入れてから。文字の帯を裏に描いて流し始める */
void anim_stop(void);
u8   anim_tick(void);       /* 毎フレーム。絵を差し替える時なら 1 を返す（呼ぶ側が画像の段を描き直す） */
void anim_image(u8 id, u8 slice);   /* 画像の slice 段目を (g_gx = 桁, g_gy = y) に描く */
#endif
