/* SPDX-License-Identifier: MIT */
/* common.c — 画面の共通部品。文字は 8 ドットの桁に乗せ、帯も 16 ドットの行に揃える（前作 DECISIONS #76） */
#include "common.h"
#include "../config.h"
#include "../sys/vdp.h"
#include "../sys/text.h"
#include "../ram.h"
#include "../core/scn_vm.h"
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
u8 ui_shift_begin(u8 y0, u8 y1, u8 down, u8 bg)
{
    u8 y = down ? y0 : (u8)(y1 - ROW_H);
    vdp_fill(0, VDP_PAGE1 + y, SCREEN_W, ROW_H, bg);
    g_ring_ok = 0;
    if (down) vdp_scroll_down(y0, y1, ROW_H);
    else vdp_scroll_up(y0, y1, ROW_H);
    g_gpage = 1;
    return y;
}

void ui_shift_end(u8 y)
{
    g_gpage = 0;
    vdp_copy(VDP_PAGE1 + y, y, ROW_H);
}

void ui_insert_line(u8 y0, u8 y1, u16 id, u8 fg, u8 bg)
{
    u8 y = ui_shift_begin(y0, y1, 1, bg);
    txt_id(1, y, id, fg, bg);
    ui_shift_end(y);
}

void ui_clock(u8 cx, u8 y, u16 min, u8 fg, u8 bg)
{
    char buf[6];
    u8 h = (u8)((min / 60) % 24), m = (u8)(min % 60);
    buf[0] = (char)('0' + h / 10); buf[1] = (char)('0' + h % 10); buf[2] = ':';
    buf[3] = (char)('0' + m / 10); buf[4] = (char)('0' + m % 10); buf[5] = 0;
    txt_draw(cx, y, buf, fg, bg);
}

/* 「第 11 夜」（英語版は Night 11）。下端の行に出して、いま何夜目かを分かるようにする（DECISIONS #69） */
void ui_night(u8 cx, u8 y, u8 fg, u8 bg)
{
    cx = txt_id(cx, y, T_NIGHT_DAI, fg, bg);
    cx = txt_num(cx, y, g_save.night, fg, bg);
    txt_id(cx, y, T_NIGHT_YA, fg, bg);
}

/* 接続 0:12 ｜ 23:12 ｜ 28800bps ｜ 自動 ｜ 延長中 ｜ 第 11 夜 */
void ui_netstatus(void)
{
    u8 y = ROW_Y(12), cx;
    u16 up = (u16)(g_save.clock - NIGHT_START_MIN);
    vdp_fill(0, y, SCREEN_W, SCREEN_H - y, COL_DGRAY);
    cx = txt_id(1, y, T_STATUS_CONN, COL_GRAY, COL_DGRAY);
    cx = txt_num((u8)(cx + 1), y, up / 60, COL_WHITE, COL_DGRAY);
    cx = txt_draw(cx, y, ":", COL_WHITE, COL_DGRAY);
    cx = txt_num(cx, y, up % 60 / 10, COL_WHITE, COL_DGRAY);
    cx = txt_num(cx, y, up % 10, COL_WHITE, COL_DGRAY);
    ui_clock((u8)(cx + 3), y, g_save.clock, COL_YELLOW, COL_DGRAY);
    txt_id(26, y, T_STATUS_BPS, COL_GRAY, COL_DGRAY);
    if (g_chat_auto) txt_id(38, y, T_STATUS_AUTO, COL_CYAN, COL_DGRAY);
    if (g_save.extended) txt_id(44, y, T_STATUS_EXT, COL_ORANGE, COL_DGRAY);
    ui_night(55, y, COL_WHITE, COL_DGRAY);
}

/* 作中の日付と時刻。24 時を過ぎていたら次の日（月末なら次の月） */
u8 ui_date(u8 cx, u8 y, u16 when, u8 fg, u8 bg)
{
    static const u8 mdays[12] = { 31, 28, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31 };
    /* 曜日は別の文言（英語版は空白にして、受信箱の日付の欄に収める。夜の扉の曜日は WD_*） */
    static const u16 wd[7] = { T_DWD_0, T_DWD_1, T_DWD_2, T_DWD_3, T_DWD_4, T_DWD_5, T_DWD_6 };
    const u8 *h = scn_night((u8)(when >> 11));
    u16 min = when & 2047, yr = (u16)(1900 + h[5]);
    u8 mo = h[6], dy = h[7], w = h[8];
    if (min >= 24 * 60) {
        min -= 24 * 60;
        w = (u8)((w + 1) % 7);
        if (++dy > mdays[mo - 1]) { dy = 1; if (++mo > 12) { mo = 1; yr++; } }
    }
    cx = txt_num(cx, y, yr, fg, bg);
    cx = txt_draw(cx, y, "/", fg, bg);
    cx = txt_num_pad(cx, y, mo, 2, fg, bg);
    cx = txt_draw(cx, y, "/", fg, bg);
    cx = txt_num_pad(cx, y, dy, 2, fg, bg);
    cx = txt_id(cx, y, wd[w], fg, bg);
    ui_clock(cx, y, min, fg, bg);
    return (u8)(cx + 5);
}
