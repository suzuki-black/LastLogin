/* SPDX-License-Identifier: MIT */
/* title.c — タイトル。はじめから / つづきから / 音の説明（録音の後に説明を出すか。SCENARIO.md §7.3）。ESC で診断画面。
 * 本体の時計が 23:00〜8:00 なら「テレホタイム」の印を出す（演出だけ。仕様 §3） */
#include "screen.h"
#include "common.h"
#include "savedisk.h"
#include "../core/save.h"
#include "../far.h"
#include "../ram.h"
#include "../config.h"
#include "../data/screens.h"
#include "../data/text_ids.h"
#include "../data/bgm_data.h"
#include "../sys/vdp.h"
#include "../sys/text.h"
#include "../sys/input.h"
#include "../sys/psg.h"
#include "../sys/rtc.h"
#include "../sys/bgmdrv.h"

#define ITEMS     3
#define MENU_ROW  7
#define MENU_COL  26

static u8 can_continue(void)
{
    return (u8)(g_save_status == SD_LOADED && g_save.night > 0);
}

static void draw_items(void)
{
    u16 ids[ITEMS] = { T_TITLE_NEW, T_TITLE_CONT, T_TITLE_CAP_OFF };
    u8 i;
    if (g_save.settings & SET_CAPTION) ids[2] = T_TITLE_CAP_ON;
    for (i = 0; i < ITEMS; i++) {
        u8 sel = (u8)(i == g_cursor);
        u8 fg = (i == 1 && !can_continue()) ? COL_DGRAY : (sel ? COL_YELLOW : COL_WHITE);
        vdp_fill((MENU_COL - 3) * 8, ROW_Y(MENU_ROW + i), 24, ROW_H, COL_BLACK);
        if (sel) ui_row_at((u8)(MENU_ROW + i), MENU_COL - 3, T_TITLE_CURSOR, COL_YELLOW, COL_BLACK);
        ui_row_at((u8)(MENU_ROW + i), MENU_COL, ids[i], fg, COL_BLACK);
    }
}

FAR(void, title_init, (void))
{
    g_cursor = can_continue() ? 1 : 0;
    bgm_play(BGM_TITLE);
}

FAR(void, title_update, (void))
{
    u8 p = input_pressed();
    if (p & (BTN_UP | BTN_DOWN)) {
        g_cursor = (u8)((g_cursor + (p & BTN_DOWN ? 1 : ITEMS - 1)) % ITEMS);
        psg_beep(0x100, 2);
        draw_items();
    }
    if (p & BTN_OK) {
        if (g_cursor == 1 && !can_continue()) { psg_beep(0x300, 3); return; }
        psg_beep(0x80, 4);
        if (g_cursor == 2) { g_save.settings ^= SET_CAPTION; draw_items(); return; }   /* 次に保存したときにディスクへ */
        if (g_cursor == 0) {
            /* 保存の回数と設定は引き継ぐ。回数を 0 に戻すと、ディスクに残っている前のセーブと回数が並び、
             * 読むときに古い方を選んでしまう（ui/savedisk.c の load_best は回数の新しい方を採る） */
            u16 count = g_save.save_count;
            u8 set = g_save.settings;
            save_new(&g_save);
            g_save.save_count = count;
            g_save.settings = set;
            screen_change(&scr_name);
        }
        else screen_change(&scr_night);
    }
    if (p & BTN_CANCEL) screen_change(&scr_diag);
}

FAR(void, title_draw, (void))
{
    DateTime dt;
    ui_clear(COL_BLACK);
    ui_row_at(3, 22, T_TITLE_LOGO, COL_WHITE, COL_BLACK);
    ui_row_at(4, 20, T_TITLE_SUB, COL_GRAY, COL_BLACK);
    draw_items();
    rtc_read(&dt);
    if (dt.hour >= 23 || dt.hour < 8) ui_row_at(10, 24, T_TITLE_TELEHO, COL_CYAN, COL_BLACK);
    ui_row_at(12, 1, T_TITLE_HELP, COL_GRAY, COL_BLACK);
    ui_row_at(12, 43, T_TITLE_COPY, COL_DGRAY, COL_BLACK);
    ui_row_at(0, 54, T_TITLE_VER, COL_DGRAY, COL_BLACK);
}

SCREEN(scr_title, title_init, title_update, title_draw, 0)
