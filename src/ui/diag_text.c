/* SPDX-License-Identifier: MIT */
/* diag_text.c — 文字の診断: 全角 32 字 × 13 行を描き、1 画面ぶんの描画と「1 行の差し込み」
 * （YMMM で 12 行を 16 ドット下へ送り、空いた先頭に 1 行描く）にかかるフレーム数を出す（仕様 Phase 0）。
 * 差し込みは 0.2 秒（12 フレーム）以内が受け入れ条件。g_measure[0] = 全画面, [1] = 差し込み */
#include "screen.h"
#include "diag.h"
#include "common.h"
#include "../far.h"
#include "../ram.h"
#include "../config.h"
#include "../data/screens.h"
#include "../data/text_ids.h"
#include "../sys/vdp.h"
#include "../sys/text.h"
#include "../sys/input.h"
#include "../sys/bios.h"

#define SAMPLES 5
static const u16 lines[SAMPLES] = { T_TEXTTEST_0, T_TEXTTEST_1, T_TEXTTEST_2, T_TEXTTEST_3, T_TEXTTEST_4 };
static const u8 colors[SAMPLES] = { COL_WHITE, COL_CYAN, COL_YELLOW, COL_PINK, COL_GREEN };

static void line(u8 row, u8 k)
{
    vdp_fill(0, ROW_Y(row), SCREEN_W, ROW_H, COL_BLACK);
    txt_id(0, ROW_Y(row), lines[k % SAMPLES], colors[k % SAMPLES], COL_BLACK);
}

FAR(void, dtext_init, (void)) { g_measure[0] = g_measure[1] = 0; }

/* 1 行の差し込み: 下へ送ってから先頭を描く。描き終えるまでを数える */
FAR(void, dtext_update, (void))
{
    u8 p = input_pressed();
    if (p & BTN_OK) {
        u16 t = SYS_JIFFY;
        ui_insert_line(ROW_Y(0), ROW_Y(13), lines[g_step % SAMPLES], colors[g_step % SAMPLES], COL_BLACK);
        g_step++;
        vdp_wait_cmd();
        g_measure[1] = (u16)(SYS_JIFFY - t);
        txt_num(56, 0, g_measure[1], COL_YELLOW, COL_BLACK);
        txt_draw(59, 0, "fr", COL_YELLOW, COL_BLACK);
        g_ui_state = UIS_WAITKEY;
    }
    if (p & BTN_CANCEL) screen_change(&scr_diag);
}

FAR(void, dtext_draw, (void))
{
    u16 t;
    u8 r;
    vdp_fill(0, 0, SCREEN_W, SCREEN_H, COL_BLACK);
    t = SYS_JIFFY;
    for (r = 0; r < TEXT_ROWS; r++) line(r, r);
    vdp_wait_cmd();
    g_measure[0] = (u16)(SYS_JIFFY - t);
    txt_num(48, ROW_Y(12), g_measure[0], COL_YELLOW, COL_BLACK);
    txt_draw(51, ROW_Y(12), "fr/13rows", COL_YELLOW, COL_BLACK);
    g_step = TEXT_ROWS;
}

SCREEN(scr_dtext, dtext_init, dtext_update, dtext_draw, 0)
