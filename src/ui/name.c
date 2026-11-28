/* SPDX-License-Identifier: MIT */
/* name.c — ハンドル名の入力（前作の name.c を SCREEN 7 に合わせたもの）。文字の表から選ぶ（半角 8 字まで）。
 * 半角カナは MSX の文字コードと Shift-JIS の 1 バイトカナが同じなので、そのままハンドルにできる。
 * 文章の自由入力はここだけ（仕様 §2） */
#include "screen.h"
#include "common.h"
#include "../far.h"
#include "../ram.h"
#include "../config.h"
#include "../data/screens.h"
#include "../data/text_ids.h"
#include "../sys/input.h"
#include "../sys/psg.h"
#include "../sys/text.h"
#include "../sys/vdp.h"
#include "../sys/pointer.h"

#define COLS    16
#define GRID_ROW 4

/* ｱ〜ﾝ(B1-DD) ｧ〜ｯ(A7-AF) ｰ ﾞ ﾟ ｦ A〜Z 0〜9 - */
static const u8 runs[][2] = {
    { 45, 0xB1 }, { 9, 0xA7 }, { 1, 0xB0 }, { 1, 0xDE }, { 1, 0xDF }, { 1, 0xA6 }, { 26, 'A' }, { 10, '0' }, { 1, '-' },
};
#define CHARS    95
#define RUNS     (sizeof runs / sizeof runs[0])
#define CELLS    (CHARS + 1)  /* 文字 + 「決定」 */
#define CELL_END (CELLS - 1)

static u8 cell_char(u8 i)
{
    u8 r;
    for (r = 0; r < RUNS; r++) {
        if (i < runs[r][0]) return (u8)(runs[r][1] + i);
        i -= runs[r][0];
    }
    return ' ';
}

static void draw_cell(u8 i, u8 on)
{
    u8 cx = (u8)(8 + (i % COLS) * 3), y = ROW_Y(GRID_ROW + i / COLS);
    u8 bg = on ? COL_NAVY : COL_WHITE;
    vdp_fill((u16)cx * 8 - 8, y, 24, ROW_H, bg);
    if (on) ptr_to((u16)cx * 8 + 4, (u8)(y + 9));
    if (i == CELL_END) {
        vdp_fill((u16)cx * 8 - 8, y, 48, ROW_H, bg);
        txt_id((u8)(cx - 1), y, T_NAME_END, on ? COL_YELLOW : COL_BLUE, bg);
    } else {
        char s[2];
        s[0] = (char)cell_char(i);
        s[1] = 0;
        txt_draw(cx, y, s, on ? COL_WHITE : COL_BLACK, bg);
    }
}

static u8 name_len(void)
{
    u8 n = 0;
    while (n < HANDLE_MAX && g_save.handle[n]) n++;
    return n;
}

static void draw_name(void)
{
    vdp_fill(64, ROW_Y(2), 160, ROW_H, COL_WHITE);
    txt_draw(9, ROW_Y(2), g_save.handle, COL_BLACK, COL_WHITE);
}

FAR(void, name_init, (void)) { g_cursor = CELL_END; }

FAR(void, name_draw, (void))
{
    u8 i;
    ui_clear(COL_WHITE);
    ui_frame(T_APP_NAME, 0);
    ui_row_at(1, 1, T_NAME_PROMPT, COL_BLACK, COL_WHITE);
    draw_name();
    for (i = 0; i < CELLS; i++) draw_cell(i, (u8)(i == g_cursor));
    ui_status(T_NAME_HELP);
}

static void move(u8 p)
{
    u8 old = g_cursor;
    if (p & BTN_LEFT)  g_cursor = (u8)((g_cursor + CELLS - 1) % CELLS);
    if (p & BTN_RIGHT) g_cursor = (u8)((g_cursor + 1) % CELLS);
    if (p & BTN_UP)    g_cursor = (u8)(g_cursor >= COLS ? g_cursor - COLS : g_cursor);
    if (p & BTN_DOWN)  g_cursor = (u8)(g_cursor + COLS < CELLS ? g_cursor + COLS : CELL_END);
    if (old != g_cursor) { draw_cell(old, 0); draw_cell(g_cursor, 1); }
}

FAR(void, name_update, (void))
{
    u8 p = input_pressed(), n = name_len();
    move(p);
    if (p & BTN_CANCEL) {
        if (!n) { screen_change(&scr_title); return; }
        g_save.handle[n - 1] = 0;
        psg_beep(0x180, 3);
        draw_name();
    }
    if (!(p & BTN_OK)) return;
    ui_click();
    if (g_cursor == CELL_END) {
        if (n) { g_save.night = 1; screen_change(&scr_night); }
        return;
    }
    if (n < HANDLE_MAX) {
        g_save.handle[n] = (char)cell_char(g_cursor);
        g_save.handle[n + 1] = 0;
        draw_name();
    }
}

SCREEN(scr_name, name_init, name_update, name_draw, 0)
