/* SPDX-License-Identifier: MIT */
/* desktop.c — 接続中のデスクトップ（仕様 §8, DECISIONS #37, #39）。当時の OS の雰囲気: 壁紙の上にアイコンが並び、
 * 選んでダブルクリック（SPACE を 2 回すばやく）で開く。ブラウザ・メールソフト・メモ帳・人物メモ・接続（切断）・ごみ箱。
 * 実在の OS のロゴや「スタート」ボタンは写さない（憲法 7）。下端の灰色の帯に接続時間と時計。
 * シナリオの open でまだ開いていないアプリは名前を薄く出す。未読のメールがあればメールソフトに印。
 * 自動試験のため、数字キー（1 ブラウザ 2 メール 3 メモ帳 4 人物メモ 0 切断）でも開ける（画面には出さない） */
#include "screen.h"
#include "common.h"
#include "popup.h"
#include "anim.h"
#include "nav.h"
#include "../far.h"
#include "../ram.h"
#include "../config.h"
#include "../data/screens.h"
#include "../data/text_ids.h"
#include "../data/pcm_data.h"
#include "../data/art_ids.h"
#include "../core/doc.h"
#include "../core/scn_vm.h"
#include "../core/scn_ops.h"
#include "../sys/vdp.h"
#include "../sys/text.h"
#include "../sys/input.h"
#include "../sys/psg.h"
#include "../sys/pcm.h"
#include "../sys/pointer.h"

#define ICONS 6
#define DOUBLE_FRAMES 30        /* この間に 2 回押したらダブルクリック */
#define SLOT_W 96
#define SLOT_H 56
#define TRASH 5
#define DIAL 4
static const u16 labels[ICONS] = { T_DESK_1, T_DESK_2, T_DESK_3, T_DESK_4, T_DESK_0, T_DESK_TRASH };
static const u8 arts[ICONS] = { ART_ICON_BROWSER, ART_ICON_MAIL, ART_ICON_NOTE, ART_ICON_PEOPLE, ART_ICON_DIAL, ART_ICON_TRASH };
static const u8 needs[ICONS] = { 0, OPEN_MAIL, OPEN_MEMO, OPEN_PEOPLE, 0, 0 };
static const u8 digits[ICONS] = { 1, 2, 3, 4, 0, 0xFE };
static const Screen * const targets[ICONS] = { &scr_browser, &scr_mail, &scr_memo, &scr_people, 0, 0 };

static u8 ready(u8 i) { return (u8)(!needs[i] || (g_save.opened & (1 << needs[i]))); }

static u8 unread(void)
{
    u8 n = doc_list_tmp(DK_MAIL, 0xFF), k;
    for (k = 0; k < n; k++) if (!(g_save.doc_seen[g_doclist[k] >> 3] & (1 << (g_doclist[k] & 7)))) return 1;
    return 0;
}

/* アイコンの置き場: 左から 2 列、上から 3 段 */
static u16 slot_x(u8 i) { return (u16)(16 + (i / 3) * SLOT_W); }
static u8 slot_y(u8 i) { return (u8)(8 + (i % 3) * SLOT_H); }

static void wallpaper(void)
{
    u16 x;
    u8 y, r = 0;
    vdp_fill(0, 0, SCREEN_W, ROW_Y(12), COL_TEAL);
    for (y = 6; y < ROW_Y(12) - 4; y += 12, r++)
        for (x = (u16)(r & 1 ? 14 : 2); x < SCREEN_W; x += 24) vdp_fill(x, y, 2, 1, COL_CYAN);
}

/* アイコンの絵: 裏（ページ 1 の左上）に描いてから、色 0（黒）を飛ばして壁紙の上へ写す */
static void icon(u8 i)
{
    g_ring_ok = 0;
    g_gpage = 1;
    g_gx = 0;
    g_gy = 0;
    anim_image(arts[i], 0);
    g_gx = 0;
    g_gy = 16;
    anim_image(arts[i], 1);
    g_gpage = 0;
    vdp_lmmm_timp(0, VDP_PAGE1, (u16)(slot_x(i) + (SLOT_W - 32) / 2), slot_y(i), 32, 32);
}

static void label(u8 i)
{
    u8 sel = (u8)(i == g_cursor), y = (u8)(slot_y(i) + 34), w = txt_id_width(labels[i]);
    u16 x = slot_x(i);
    u8 cx = (u8)((x + (SLOT_W - w * 8) / 2) / 8);
    vdp_fill(x, y, SLOT_W, ROW_H, COL_TEAL);
    if (sel) { vdp_fill((u16)cx * 8 - 2, y, (u16)w * 8 + 4, ROW_H, COL_NAVY); ptr_to(x + SLOT_W / 2 + 4, (u8)(slot_y(i) + 14)); }
    txt_id(cx, y, labels[i], ready(i) ? COL_WHITE : COL_GRAY, sel ? COL_NAVY : COL_TEAL);
    if (i == 1 && ready(i) && unread()) txt_id((u8)(cx + w), y, T_LIST_UNREAD, COL_RED, sel ? COL_NAVY : COL_TEAL);
}

/* 下端の灰色の帯: 左に操作、右に接続時間・何夜目か・時計 */
static void taskbar(void)
{
    u8 y = ROW_Y(12);
    u16 up = (u16)(g_save.clock - NIGHT_START_MIN);
    u8 cx;
    vdp_fill(0, y - 2, SCREEN_W, SCREEN_H - y + 2, COL_GRAY);
    vdp_fill(0, y - 2, SCREEN_W, 1, COL_WHITE);
    txt_id(1, y, T_DESK_KEYS, COL_BLACK, COL_GRAY);
    cx = txt_id(36, y, T_STATUS_CONN, COL_BLACK, COL_GRAY);
    cx = txt_num((u8)(cx + 1), y, up / 60, COL_BLACK, COL_GRAY);
    cx = txt_draw(cx, y, ":", COL_BLACK, COL_GRAY);
    cx = txt_num(cx, y, up % 60 / 10, COL_BLACK, COL_GRAY);
    txt_num(cx, y, up % 10, COL_BLACK, COL_GRAY);
    ui_night(49, y, COL_BLACK, COL_GRAY);
    vdp_fill(456, y - 1, 52, ROW_H + 1, COL_WHITE);
    ui_clock(58, y, g_save.clock, COL_BLACK, COL_WHITE);
}

static void open(u8 i)
{
    ui_dclick();
    if (!ready(i)) { psg_beep(0x300, 3); return; }
    if (i == TRASH) { popup_msg(T_DESK_TRASH_EMPTY); return; }
    if (targets[i]) { pcm_play(PCM_HDD); screen_change(targets[i]); }     /* ソフトを読み込む音 */
    else disconnect_run(1);
}

/* 接続した時点で、いまの時刻までの出来事を進めておく（夜の始めに情報源が開くので。時計は進めない） */
FAR(void, desk_init, (void))
{
    vm_reload();
    g_desk_last = 0xFF;
}

FAR(void, desk_update, (void))
{
    u8 p = input_pressed(), d = input_digit(), old = g_cursor, i;
    if (g_desk_frames < 255) g_desk_frames++;
    i = nav_follow(g_cursor);
    if (i != g_cursor) { g_cursor = i; label(old); label(i); g_desk_last = 0xFF; old = i; }
    if ((p & BTN_DOWN) && g_cursor % 3 < 2 && g_cursor + 1 < ICONS) g_cursor++;
    if ((p & BTN_UP) && g_cursor % 3) g_cursor--;
    if ((p & BTN_RIGHT) && g_cursor + 3 < ICONS) g_cursor += 3;
    if ((p & BTN_LEFT) && g_cursor >= 3) g_cursor -= 3;
    if (old != g_cursor) { label(old); label(g_cursor); g_desk_last = 0xFF; }
    if (d != NO_DIGIT) {
        for (i = 0; i < ICONS; i++) if (digits[i] == d) { g_cursor = i; label(old); label(i); open(i); }
        return;
    }
    if (!(p & BTN_OK)) return;
    if (g_desk_last == g_cursor && g_desk_frames <= DOUBLE_FRAMES) { g_desk_last = 0xFF; open(g_cursor); return; }
    g_desk_last = g_cursor;                      /* 1 回目: 選んだだけ */
    g_desk_frames = 0;
    ui_click();
}

FAR(void, desk_draw, (void))
{
    u8 i;
    wallpaper();
    for (i = 0; i < ICONS; i++) { icon(i); label(i); }
    taskbar();
}

SCREEN(scr_desk, desk_init, desk_update, desk_draw, 0)
