/* SPDX-License-Identifier: MIT */
/* nightcard.c — 夜の扉。「第 n 夜」と作中の日付（tools/build_scn.py が暦から計算したもの）を出し、ダイヤラへ。
 * まだ書かれていない夜まで来たら、そう出してタイトルへ戻る。
 * 画面の上 NIGHT_SPLIT ラインは窓の外の夜の絵、下は SCREEN 7 の字の欄（行 8〜12）。作りはタイトルと同じ（splitpic.h、DECISIONS #77） */
#include "screen.h"
#include "common.h"
#include "../far.h"
#include "../ram.h"
#include "../config.h"
#include "../data/screens.h"
#include "../data/text_ids.h"
#include "../data/scn_ids.h"
#include "../core/scn_vm.h"
#include "../sys/vdp.h"
#include "../sys/text.h"
#include "../sys/input.h"
#include "../sys/psg.h"
#include "../sys/bgmdrv.h"
#include "../sys/pcm.h"
#include "../data/pcm_data.h"
#include "../data/night_pic.h"
#include "splitpic.h"

static u8 written(void) { return (u8)(g_save.night >= 1 && g_save.night <= NIGHT_COUNT); }

FAR(void, night_init, (void))
{
    bgm_play(0);
    g_dial_tried = 0;
    g_view_off = 0;
    if (written()) vm_start(g_save.night);
}

FAR(void, night_update, (void))
{
    if (!(input_pressed() & BTN_OK)) return;
    psg_beep(0x80, 4);
    if (!written()) { screen_change(&scr_title); return; }
    modesplit_off();                                  /* 塗りは VDP のコマンドなので、画面全体を SCREEN 7 に戻してから */
    vdp_fill(0, 0, SCREEN_W, SCREEN_H, COL_BLACK);    /* パソコンの電源を入れる（起動音。SPACE で飛ばせる） */
    pcm_play(PCM_BOOT);
    input_update();
    screen_change(&scr_dialer);
}

static void draw_date(u8 y)
{
    static const u16 wd[7] = { T_WD_0, T_WD_1, T_WD_2, T_WD_3, T_WD_4, T_WD_5, T_WD_6 };
    u8 cx = 20;
    cx = txt_num(cx, y, 1900u + g_vm.year, COL_GRAY, COL_BLACK);
    cx = txt_id(cx, y, T_NIGHT_YEAR, COL_GRAY, COL_BLACK);
    cx = txt_num(cx, y, g_vm.mon, COL_GRAY, COL_BLACK);
    cx = txt_id(cx, y, T_NIGHT_MON, COL_GRAY, COL_BLACK);
    cx = txt_num(cx, y, g_vm.day, COL_GRAY, COL_BLACK);
    cx = txt_id(cx, y, T_NIGHT_DAY, COL_GRAY, COL_BLACK);
    cx = txt_id(cx, y, wd[g_vm.wday], COL_GRAY, COL_BLACK);
    ui_clock((u8)(cx + 2), y, NIGHT_START_MIN, COL_GRAY, COL_BLACK);
}

FAR(void, night_draw, (void))
{
    u8 cx;
    display(0);
    modesplit_off();
    ui_clear(COL_BLACK);
    draw_pic(PAGE_NIGHTPIC0, NIGHT_PIC_LINES, NIGHT_PIC_PAGE_LINES);
    if (!written()) {
        ui_row_at(9, 16, T_NIGHT_NONE, COL_WHITE, COL_BLACK);
        ui_row_at(10, 16, T_NIGHT_NONE2, COL_GRAY, COL_BLACK);
    }
    else {
        cx = txt_id(28, ROW_Y(9), T_NIGHT_DAI, COL_WHITE, COL_BLACK);
        cx = txt_num(cx, ROW_Y(9), g_save.night, COL_WHITE, COL_BLACK);
        txt_id(cx, ROW_Y(9), T_NIGHT_YA, COL_WHITE, COL_BLACK);
        draw_date(ROW_Y(10));
        ui_row_at(12, 1, T_NIGHT_HELP, COL_DGRAY, COL_BLACK);
    }
    modesplit_on(NIGHT_PIC_LINES);
    display(1);
}

FAR(void, night_exit, (void))
{
    modesplit_off();
}

SCREEN(scr_night, night_init, night_update, night_draw, night_exit)
