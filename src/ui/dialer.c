/* SPDX-License-Identifier: MIT */
/* dialer.c — ダイヤルアップ接続。毎晩ここから始まる（仕様 §8）。
 * 「接続」→ ダイヤル音 → ネゴシエーション（PCM）→「接続しました」。SPACE で接続音を飛ばせる。
 * 長い PCM の間は BGM を止める（仕様 §4.3）。g_step: 0 待ち / 1 ダイヤル / 2 応答待ち / 3 接続済み。
 * その夜の演出が「話し中」（@dial busy）なら、最初の 1 回はダイヤルの後に話中音を鳴らして 0 に戻る */
#include "screen.h"
#include "common.h"
#include "../far.h"
#include "../ram.h"
#include "../config.h"
#include "../data/screens.h"
#include "../data/text_ids.h"
#include "../data/bgm_data.h"
#include "../data/pcm_data.h"
#include "../core/scn_vm.h"
#include "../sys/vdp.h"
#include "../sys/text.h"
#include "../sys/input.h"
#include "../sys/psg.h"
#include "../sys/pcm.h"
#include "../sys/bgmdrv.h"

#define BOX_X  64
#define BOX_W  384
#define MSG_ROW 9

static void draw_box(void)
{
    vdp_fill(BOX_X - 8, ROW_Y(2) - 8, BOX_W + 16, ROW_H * 9 + 16, COL_GRAY);
    vdp_fill(BOX_X, ROW_Y(2), BOX_W, ROW_H * 9, COL_WHITE);
    ui_row_at(3, 10, T_DIAL_TO, COL_BLACK, COL_WHITE);
    ui_row_at(4, 10, T_DIAL_NUMBER, COL_BLACK, COL_WHITE);
    ui_row_at(5, 10, T_DIAL_USER, COL_BLACK, COL_WHITE);
    vdp_fill(208, ROW_Y(7), 96, ROW_H, COL_GRAY);
    ui_row_at(7, 27, T_DIAL_BUTTON, COL_BLACK, COL_GRAY);
}

static void draw_msg(void)
{
    static const u16 msg[4] = { 0, T_DIAL_DIALING, T_DIAL_WAIT, T_DIAL_DONE };
    vdp_fill(BOX_X, ROW_Y(MSG_ROW), BOX_W, ROW_H * 2, COL_WHITE);
    if (g_step) ui_row_at(MSG_ROW, 10, msg[g_step], g_step == 3 ? COL_BLUE : COL_BLACK, COL_WHITE);
    else if (g_dial_tried == 1) ui_row_at(MSG_ROW, 10, T_DIAL_BUSY, COL_RED, COL_WHITE);
    if (g_step == 1 || g_step == 2) ui_row_at(10, 10, T_DIAL_SKIP, COL_GRAY, COL_WHITE);
}

FAR(void, dialer_init, (void))
{
    bgm_play(BGM_DIALER);
}

/* 1 段ずつ進める（段が変わるたびに描き直してから次の音へ） */
FAR(void, dialer_update, (void))
{
    u8 p = input_pressed();
    if (g_step == 0) {
        if (p & BTN_OK) { bgm_play(0); g_step = 1; draw_msg(); }
        else if (p & BTN_CANCEL) screen_change(&scr_night);
        return;
    }
    if (g_step == 1 || g_step == 2) {
        g_ui_state = UIS_BUSY;
        if (pcm_play(g_step == 1 ? PCM_DIAL : PCM_HANDSHAKE)) g_step = 2;   /* 飛ばしたら残りも飛ばす */
        else if (g_step == 1 && g_vm.dial == 1 && !g_dial_tried) {
            pcm_play(PCM_BUSY);
            g_dial_tried = 1;
            g_step = 0;
            draw_msg();
            g_dial_tried = 2;
            input_update();
            return;
        }
        g_step++;
        draw_msg();
        input_update();                          /* 飛ばしたキーを次の画面に持ち越さない */
        return;
    }
    if (p & BTN_OK) screen_change(&scr_desk);
}

FAR(void, dialer_draw, (void))
{
    ui_clear(COL_BLUE);
    ui_frame(T_DIAL_TITLE, 0);
    draw_box();
    draw_msg();
    ui_status(T_DIAL_HELP);
}

SCREEN(scr_dialer, dialer_init, dialer_update, dialer_draw, 0)
