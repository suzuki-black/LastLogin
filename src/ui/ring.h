/* SPDX-License-Identifier: MIT */
/* ring.h — 行の並ぶ範囲を、縦スクロールで滑らかに 1 行送る（ring.c） */
#ifndef RING_H
#define RING_H
#include "../types.h"

u8 ring_begin(u8 down, u8 bg);     /* 範囲は g_ringq_y0・g_ringq_rows。返すのは新しい行を描く輪の行 y（g_gpage = 1 で描く） */
void ring_end(u8 down);
u8 ring_free_y(void);              /* 輪が使っていないページ 1 の 16 行（輪が無ければ 0） */
#endif
