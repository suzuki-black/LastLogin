/* SPDX-License-Identifier: MIT */
/* common.c — 画面の共通部品。文字は 8 ドットの桁に乗せ、帯も 16 ドットの行に揃える（前作 DECISIONS #76） */
#include "common.h"
#include "../config.h"
#include "../sys/vdp.h"
#include "../sys/text.h"
#include "../ram.h"
#include "../data/text_ids.h"

void ui_clear(u8 color)
{
    vdp_fill(0, 0, SCREEN_W, SCREEN_H, color);
}

void ui_frame(u16 title, u16 addr)
{
    vdp_fill(0, 0, SCREEN_W, ROW_Y(1), COL_NAVY);
    txt_id(1, ROW_Y(0), title, COL_WHITE, COL_NAVY);
    if (addr) {
        vdp_fill(176, ROW_Y(0), SCREEN_W - 184, ROW_H, COL_WHITE);
        txt_id(23, ROW_Y(0), addr, COL_BLACK, COL_WHITE);
    }
}

void ui_status(u16 msg)
{
    vdp_fill(0, ROW_Y(12), SCREEN_W, SCREEN_H - ROW_Y(12), COL_DGRAY);
    txt_id(1, ROW_Y(12), msg, COL_WHITE, COL_DGRAY);
}

void ui_row_at(u8 row, u8 cx, u16 id, u8 fg, u8 bg)
{
    txt_id(cx, ROW_Y(row), id, fg, bg);
}

void ui_row(u8 row, u16 id, u8 fg, u8 bg)
{
    vdp_fill(0, ROW_Y(row), SCREEN_W, ROW_H, bg);
    txt_id(1, ROW_Y(row), id, fg, bg);
}

/* 新しい発言を上に差し込む（仕様 §8.1）。VDP がページ 0 を縦に送っている間に、CPU は同じ行を
 * 裏（ページ 1 の同じ y）に描いておき、送り終わったら 1 行ぶんを表へ写す。送りと描画が並ぶので速い */
void ui_insert_line(u8 y0, u8 y1, u16 id, u8 fg, u8 bg)
{
    vdp_fill(0, VDP_PAGE1 + y0, SCREEN_W, ROW_H, bg);
    vdp_scroll_down(y0, y1, ROW_H);
    g_gpage = 1;
    txt_id(1, y0, id, fg, bg);
    g_gpage = 0;
    vdp_copy(VDP_PAGE1 + y0, y0, ROW_H);
}
