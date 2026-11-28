/* SPDX-License-Identifier: MIT */
/* chat.h — チャット画面（UI_CHAT バンク）の中の分担。chat.c が操作、chat_draw.c が描画 */
#ifndef UI_CHAT_H
#define UI_CHAT_H
#include "../types.h"
#define LOG_ROW0   4           /* ログは 4〜11 行目（8 行）。新しいものが上 */
#define LOG_ROWS   8
#define FIELD_COL  6           /* 発言欄 6〜23 桁 */
#define FIELD_COLS 18
#define BTN_SAY    0
#define BTN_RELOAD 1
#define BTN_LEAVE  2
#define BTN_AUTO   3
#define BTN_ASK    4           /* 頼む（数字キー 5。並びは 発言・頼む・リロード・退室・自動） */
#define BTN_COUNT  5
#define CHAT_BG    COL_WHITE

void chat_draw_all(void);
void chat_draw_log(void);
void chat_draw_buttons(void);
void chat_draw_members(void);
void chat_draw_field(void);
void chat_blank_log(void);               /* ページを読み直すときに、ログの欄をいったん消す */
void chat_scroll(u8 older);              /* ログを 1 行だけ古い方 / 新しい方へ */
void chat_type(u16 id);                  /* 発言欄に 1 字ずつ打つ（打鍵の音） */
#endif
