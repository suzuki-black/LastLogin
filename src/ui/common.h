/* SPDX-License-Identifier: MIT */
/* common.h — 画面の共通部品（カーネル）。上端の題字とアドレス欄、下端の状態欄（仕様 §8） */
#ifndef UI_COMMON_H
#define UI_COMMON_H
#include "../types.h"
void ui_clear(u8 color);
void ui_frame(u16 title, u16 addr);    /* 上端 1 行: 架空のブラウザの題字とアドレス欄（addr = 0 なら空欄） */
void ui_status(u16 msg);               /* 下端 1 行 */
void ui_row(u8 row, u16 id, u8 fg, u8 bg);                    /* 本文の行（0..12）を塗って文言を書く */
void ui_row_at(u8 row, u8 cx, u16 id, u8 fg, u8 bg);
void ui_insert_line(u8 y0, u8 y1, u16 id, u8 fg, u8 bg);      /* [y0, y1) を 1 行下へ送り、空いた先頭に文言を書く */
#endif
