/* SPDX-License-Identifier: MIT */
/* diag.h — 診断画面（UI_DEBUG バンク）の共通部品。英数字だけの開発者向けの画面なので、
 * 文言を ui.txt に置かず C に書く（DECISIONS #4） */
#ifndef UI_DIAG_H
#define UI_DIAG_H
#include "../types.h"
void diag_head(const char *title);
void diag_foot(const char *help);
void diag_text(u8 cx, u8 row, const char *s, u8 fg);
void diag_num(u8 cx, u8 row, u32 v, u8 fg);
void diag_hex(u8 cx, u8 row, u16 v, u8 digits, u8 fg);
#define DIAG_BG 1
#endif
