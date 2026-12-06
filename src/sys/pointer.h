/* SPDX-License-Identifier: MIT */
/* pointer.h — マウスのポインタとクリック音の演出（DECISIONS #50）。操作はキーとジョイスティックのまま。
 * 画面は選んでいる項目の位置を ptr_to で教え、決定のときに ui_click / ui_dclick を鳴らす */
#ifndef SYS_POINTER_H
#define SYS_POINTER_H
#include "../types.h"
void ptr_init(void);            /* スプライトの絵と色を書く（起動時に 1 回） */
void ptr_to(u16 x, u8 y);       /* ポインタの行き先（画面のドット） */
void ptr_tick(void);            /* 毎フレーム: 行き先へ少し近づく */
void ptr_hide(u8 hide);         /* 1 = 隠す（夜の扉・ダイヤラなど） */
void nav_to(u16 x, u8 y);       /* ナビのポインタ（桃色）の行き先（ui/nav.c） */
void nav_off(void);
void ui_click(void);            /* マウスのクリック音（PCM） */
void ui_dclick(void);           /* ダブルクリックの音 */
#endif
