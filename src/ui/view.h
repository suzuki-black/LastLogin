/* SPDX-License-Identifier: MIT */
/* view.h — 行を読む画面（UI_VIEW バンク）。メール・掲示板・ホームページ・過去ログを同じ画面で読む。
 * 一覧の画面は g_view を埋めて view_open を呼ぶ。行を選んで SPACE で、リンクならたどり、文ならメモ帳へ写す */
#ifndef UI_VIEW_H
#define UI_VIEW_H
#include "../types.h"
#define VS_DOC   0          /* 1 つの文書（メール・ページ） */
#define VS_BOARD 1          /* 掲示板（g_view.list の書き込みを新しい順に） */
#define VS_LOG   2          /* 過去ログ（g_view.doc = 夜） */
#define VB_BROWSER 0        /* 閉じたら戻る画面: ブラウザのホーム */
#define VB_MAIL  1          /* メールソフトの受信箱 */
#define VB_PAGE  2          /* ゲストブックを開く前のページ（g_view.ret） */
#define VB_WEB   3          /* ブックマーク */
#define VB_LOG   4          /* 過去ログの夜 */
#define VIEW_LIST_MAX 40
typedef struct {
    u8  src, doc, hdr, n, back, bg, site, ret;
    u16 top, cur, total;
    u8  list[VIEW_LIST_MAX];
} View;
void view_open(void);       /* g_view.src / doc / list を入れてから。時計を進め、読んだ印を付けて画面へ */
#endif
