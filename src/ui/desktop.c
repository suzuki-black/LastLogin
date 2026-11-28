/* SPDX-License-Identifier: MIT */
/* desktop.c — 接続中のデスクトップ（仕様 §8）。数字キーで直接選ぶ。シナリオの open でまだ開いていない情報源は薄く出す。
 * 未読のメールがあれば「メール」の横に印を出す */
#include "screen.h"
#include "common.h"
#include "popup.h"
#include "../far.h"
#include "../ram.h"
#include "../config.h"
#include "../data/screens.h"
#include "../data/text_ids.h"
#include "../core/doc.h"
#include "../core/scn_vm.h"
#include "../core/scn_ops.h"
#include "../sys/vdp.h"
#include "../sys/text.h"
#include "../sys/input.h"
#include "../sys/psg.h"

#define ITEMS 8
static const u16 labels[ITEMS] = { T_DESK_1, T_DESK_2, T_DESK_3, T_DESK_4, T_DESK_5, T_DESK_6, T_DESK_7, T_DESK_0 };
static const u8 digits[ITEMS] = { 1, 2, 3, 4, 5, 6, 7, 0 };
/* 開く条件（core/scn_ops.h の OPEN_*。0 = いつでも） */
static const u8 needs[ITEMS] = { 0, OPEN_MAIL, OPEN_BBS, OPEN_WEB, OPEN_MEMO, OPEN_PEOPLE, OPEN_LOG, 0 };
static const Screen * const targets[ITEMS] = { &scr_chat, &scr_mail, &scr_bbs, &scr_web, &scr_memo, &scr_people, &scr_pastlog, 0 };

static u8 ready(u8 i) { return (u8)(!needs[i] || (g_save.opened & (1 << needs[i]))); }

static u8 unread(void)
{
    u8 n = doc_list_tmp(DK_MAIL, 0xFF), k;
    for (k = 0; k < n; k++) if (!(g_save.doc_seen[g_doclist[k] >> 3] & (1 << (g_doclist[k] & 7)))) return 1;
    return 0;
}

static void item(u8 i)
{
    u8 y = ROW_Y(2 + i), sel = (u8)(i == g_cursor);
    u8 bg = sel ? COL_NAVY : COL_CREAM;
    vdp_fill(32, y, 448, ROW_H, bg);
    txt_num(5, y, digits[i], sel ? COL_YELLOW : COL_BLUE, bg);
    txt_id(8, y, labels[i], ready(i) ? (sel ? COL_WHITE : COL_BLACK) : COL_GRAY, bg);
    if (i == 1 && ready(i) && unread()) txt_id(4, y, T_LIST_UNREAD, COL_RED, bg);
}

static void choose(u8 i)
{
    psg_beep(0x80, 4);
    if (!ready(i)) { ui_status(T_DESK_SOON); return; }
    if (targets[i]) screen_change(targets[i]);
    else disconnect_run(1);
}

FAR(void, desk_update, (void))
{
    u8 p = input_pressed(), d = input_digit(), old = g_cursor, i;
    if (p & BTN_UP)   g_cursor = (u8)((g_cursor + ITEMS - 1) % ITEMS);
    if (p & BTN_DOWN) g_cursor = (u8)((g_cursor + 1) % ITEMS);
    if (old != g_cursor) { item(old); item(g_cursor); ui_netstatus(); }
    if (d != NO_DIGIT) {
        for (i = 0; i < ITEMS; i++) if (digits[i] == d) { old = g_cursor; g_cursor = i; item(old); item(i); choose(i); }
        return;
    }
    if (p & BTN_OK) choose(g_cursor);
}

FAR(void, desk_draw, (void))
{
    u8 i;
    ui_clear(COL_CREAM);
    ui_frame(T_APP_NAME, T_DESK_TITLE);
    for (i = 0; i < ITEMS; i++) item(i);
    ui_row_at(11, 4, T_DESK_HELP, COL_GRAY, COL_CREAM);
    ui_netstatus();
}

/* 接続した時点で、いまの時刻までの出来事を進めておく（夜の始めに情報源が開くので。時計は進めない） */
FAR(void, desk_init, (void)) { vm_reload(); }

SCREEN(scr_desk, desk_init, desk_update, desk_draw, 0)
