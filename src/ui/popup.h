/* SPDX-License-Identifier: MIT */
/* popup.h — 本文の上に出す選択の箱（UI_DESK バンク）。中身は g_popup に文字列の id で入れてから呼ぶ:
 *   g_popup[0] = 題、g_popup[1..n] = 選択肢。n = 0 なら題だけを出して SPACE を待つ。
 * 戻り値は選んだ番号 1..n、ESC なら 0。数字キーでも選べる（自動試験もこれを使う） */
#ifndef UI_POPUP_H
#define UI_POPUP_H
#include "../types.h"
#define POPUP_MAX 5
u8   popup_run(u8 n);
void popup_msg(u16 id);           /* 1 行のお知らせ（SPACE で閉じる） */
void disconnect_run(u8 ask);      /* 切断 → 保存 → 次の夜へ（ask = 1 なら先に「切断しますか？」） */
#endif
