/* SPDX-License-Identifier: MIT */
/* nav.h — ナビゲーションモード（nav.c） */
#ifndef UI_NAV_H
#define UI_NAV_H
#include "../types.h"
void nav_screen(void);          /* 毎フレーム（screen.c）: いまの画面で次に押す所を、桃色のポインタで指す */
u8   nav_follow(u8 cur);        /* 選ぶ所の並んだ画面: 選択をナビの指す所へ動かすなら、その番号（動かさなければ cur） */
u16  nav_copy_row(void);        /* 過去ログを開くとき: 写させたい行（無ければ 0xFFFF） */
u16  nav_popup(u16 title);      /* ポップアップ（popup.c）: 指す項目の本文 id（0 = 指さない。0xFFFF = OK） */
#endif
