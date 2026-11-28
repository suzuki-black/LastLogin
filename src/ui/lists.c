/* SPDX-License-Identifier: MIT */
/* lists.c — 情報源の一覧: メールの受信箱、掲示板、ブックマーク、過去ログの夜。選ぶと行を読む画面（view.c）へ。
 * 一覧の中身は g_view.list に入れ、カーソルは g_cursor */
#include <string.h>
#include "screen.h"
#include "common.h"
#include "view.h"
#include "../far.h"
#include "../ram.h"
#include "../config.h"
#include "../data/screens.h"
#include "../data/text_ids.h"
#include "../data/scn_ids.h"
#include "../core/doc.h"
#include "../core/scn_ops.h"
#include "../sys/vdp.h"
#include "../sys/text.h"
#include "../sys/input.h"
#include "../sys/psg.h"

#define ROWS 11
static const u16 npc_names[NPC_COUNT] = { NPC_NAME_IDS };
static const u8 npc_colors[NPC_COUNT] = { NPC_COLORS };

static u8 seen(u8 d) { return (u8)((g_save.doc_seen[d >> 3] >> (d & 7)) & 1); }

/* 共通: 行を描く関数を受けて、11 行の一覧を描く・動かす */
typedef void (*RowFn)(u8 i, u8 y, u8 bg);

static void row(RowFn fn, u8 i)
{
    u8 y = ROW_Y(1 + i), sel = (u8)(i == g_cursor), bg = sel ? COL_NAVY : COL_CREAM;
    vdp_fill(0, y, SCREEN_W, ROW_H, bg);
    if (i < g_view.n) fn(i, y, bg);
}

static void draw_list(u16 title, RowFn fn)
{
    u8 i;
    ui_clear(COL_CREAM);
    ui_frame(T_APP_NAME, title);
    if (!g_view.n) ui_row_at(2, 4, T_LIST_EMPTY, COL_GRAY, COL_CREAM);
    for (i = 0; i < g_view.n && i < ROWS; i++) row(fn, i);
    ui_status(T_LIST_HELP);
}

/* 動かして、選んだら 1 を返す */
static u8 update_list(RowFn fn)
{
    u8 p = input_pressed(), old = g_cursor;
    if ((p & BTN_DOWN) && g_cursor + 1 < g_view.n && g_cursor + 1 < ROWS) g_cursor++;
    if ((p & BTN_UP) && g_cursor) g_cursor--;
    if (old != g_cursor) { row(fn, old); row(fn, g_cursor); }
    if (p & BTN_CANCEL) { screen_change(&scr_desk); return 0; }
    if ((p & BTN_OK) && g_view.n) { psg_beep(0x80, 3); return 1; }
    return 0;
}

static u8 who_name(u8 who, u8 cx, u8 y, u8 bg)
{
    return who ? txt_id(cx, y, npc_names[who - 1], npc_colors[who - 1], bg) : cx;
}

/* ---- メール ---- */
static void mail_row(u8 i, u8 y, u8 bg)
{
    u8 d = g_view.list[i], fg = bg == COL_NAVY ? COL_WHITE : COL_BLACK;
    if (!seen(d)) txt_id(1, y, T_LIST_UNREAD, COL_RED, bg);
    txt_id(3, y, doc_word(d, DH_META), bg == COL_NAVY ? COL_GRAY : COL_DGRAY, bg);
    g_txt_maxcol = 35;                               /* 人物でない差出人（運営など）は長いので切る */
    if (doc_byte(d, DH_WHO)) who_name(doc_byte(d, DH_WHO), 24, y, bg);
    else txt_id(24, y, doc_word(d, DH_META2), fg, bg);
    g_txt_maxcol = 0;
    txt_id(36, y, doc_word(d, DH_TITLE), fg, bg);
}

FAR(void, mail_init, (void))
{
    g_view.n = doc_list_tmp(DK_MAIL, 0xFF);
    if (g_view.n > ROWS) g_view.n = ROWS;
    memcpy(g_view.list, g_doclist, g_view.n);
    g_view.src = VS_DOC;
}
FAR(void, mail_draw, (void)) { draw_list(T_MAIL_TITLE, mail_row); }
FAR(void, mail_update, (void))
{
    if (!update_list(mail_row)) return;
    g_view.doc = g_view.list[g_cursor];
    g_view.src = VS_DOC;
    g_view.hdr = 0;
    g_view.back = VB_MAIL;
    view_open();
}
SCREEN(scr_mail, mail_init, mail_update, mail_draw, 0)

/* ---- 掲示板: 部屋の掲示板と、ブックマークにある人のゲストブック ---- */
static u8 g_boards[NPC_MAX + 1];

static void bbs_row(u8 i, u8 y, u8 bg)
{
    u8 b = g_boards[i], fg = bg == COL_NAVY ? COL_WHITE : COL_BLACK, cx, n, k, fresh = 0;
    n = doc_list_tmp(DK_POST, b);
    for (k = 0; k < n; k++) if (!seen(g_doclist[k])) fresh = 1;
    if (fresh) txt_id(1, y, T_LIST_UNREAD, COL_RED, bg);
    if (!b) cx = txt_id(3, y, T_BBS_ROOM, fg, bg);
    else cx = txt_id(who_name(b, 3, y, bg), y, T_BBS_GUEST, fg, bg);
    cx = txt_num((u8)(cx + 2), y, n, COL_GRAY, bg);
    txt_id(cx, y, T_BBS_POSTS, COL_GRAY, bg);
}

FAR(void, bbs_init, (void))
{
    u8 k;
    g_view.n = 0;
    g_boards[g_view.n++] = 0;
    for (k = 1; k <= NPC_COUNT; k++)                 /* ゲストブックは、書き込みがあるものだけ（ムギは部屋の掲示板を持つ） */
        if ((g_save.sites & (1 << (k - 1))) && doc_list_tmp(DK_POST, k)) g_boards[g_view.n++] = k;
}
FAR(void, bbs_draw, (void)) { draw_list(T_BBS_TITLE, bbs_row); }
FAR(void, bbs_update, (void))
{
    u8 b;
    if (!update_list(bbs_row)) return;
    b = g_boards[g_cursor];
    g_view.src = VS_BOARD;
    g_view.n = doc_list_tmp(DK_POST, b);
    memcpy(g_view.list, g_doclist, g_view.n);
    g_view.back = VB_BBS;
    view_open();
}
SCREEN(scr_bbs, bbs_init, bbs_update, bbs_draw, 0)

/* ---- ブックマーク ---- */
static void web_row(u8 i, u8 y, u8 bg)
{
    u8 d = doc_page(g_boards[i], 0), fg = bg == COL_NAVY ? COL_WHITE : COL_BLACK;
    if (d == DOC_NONE) return;
    txt_id(3, y, doc_word(d, DH_TITLE), fg, bg);
    txt_id(30, y, doc_word(d, DH_META), COL_GRAY, bg);
}

FAR(void, web_init, (void))
{
    u8 k;
    g_view.n = 0;
    for (k = 1; k <= NPC_COUNT; k++)
        if ((g_save.sites & (1 << (k - 1))) && doc_page(k, 0) != DOC_NONE) g_boards[g_view.n++] = k;
}
FAR(void, web_draw, (void)) { draw_list(T_WEB_TITLE, web_row); }
FAR(void, web_update, (void))
{
    if (!update_list(web_row)) return;
    g_view.doc = doc_page(g_boards[g_cursor], 0);
    g_view.src = VS_DOC;
    g_view.back = VB_WEB;
    view_open();
}
SCREEN(scr_web, web_init, web_update, web_draw, 0)

/* ---- 過去ログ: 夜の一覧 ---- */
static void log_row(u8 i, u8 y, u8 bg)
{
    static const u16 wd[7] = { T_WD_0, T_WD_1, T_WD_2, T_WD_3, T_WD_4, T_WD_5, T_WD_6 };
    const u8 *h = scn_night((u8)(i + 1));
    u8 yr = h[5], mo = h[6], dy = h[7], w = h[8], fg = bg == COL_NAVY ? COL_WHITE : COL_BLACK, cx;
    cx = txt_id(3, y, T_NIGHT_DAI, fg, bg);
    cx = txt_num(cx, y, (u32)(i + 1), fg, bg);
    cx = txt_id(cx, y, T_NIGHT_YA, fg, bg);
    cx = txt_num((u8)(cx + 2), y, 1900u + yr, COL_GRAY, bg);
    cx = txt_id(cx, y, T_NIGHT_YEAR, COL_GRAY, bg);
    cx = txt_num(cx, y, mo, COL_GRAY, bg);
    cx = txt_id(cx, y, T_NIGHT_MON, COL_GRAY, bg);
    cx = txt_num(cx, y, dy, COL_GRAY, bg);
    cx = txt_id(cx, y, T_NIGHT_DAY, COL_GRAY, bg);
    txt_id(cx, y, wd[w], COL_GRAY, bg);
}

FAR(void, pastlog_init, (void))
{
    g_view.n = g_save.night > ROWS ? ROWS : g_save.night;
    g_cursor = (u8)(g_view.n - 1);
}
FAR(void, pastlog_draw, (void)) { draw_list(T_LOG_TITLE, log_row); }
FAR(void, pastlog_update, (void))
{
    if (!update_list(log_row)) return;
    g_view.src = VS_LOG;
    g_view.doc = (u8)(g_cursor + 1);
    g_view.back = VB_LOG;
    view_open();
}
SCREEN(scr_pastlog, pastlog_init, pastlog_update, pastlog_draw, 0)
