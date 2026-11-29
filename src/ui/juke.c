/* SPDX-License-Identifier: MIT */
/* juke.c — 音のテスト（仕様 §8 のタイトル「音のテスト（クリア後）」）。結末を 1 つでも見たら、タイトルに出る。
 * 曲を日本語の題で並べ、SPACE で鳴らす。見た結末の数も出す（どの結末かは出さない）。
 * 作中のパソコンの外の画面なので、ポインタは出さない */
#include "screen.h"
#include "common.h"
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
#include "../sys/bgmdrv.h"

#define SONGS   18
#define PER_COL 9
#define LIST_ROW 2
#define ENDINGS 7

/* 曲と題（同じ並び。ゲームに出てくる順） */
static const u8 songs[SONGS] = {
    BGM_TITLE, BGM_DIALER, BGM_CHAT, BGM_CHAT_LATE, BGM_UNEASE, BGM_OMINOUS, BGM_PURSUIT, BGM_VERDICT, BGM_ABSENT,
    BGM_SHION, BGM_HARU, BGM_KEN, BGM_YUKI, BGM_KEIBU, BGM_END_HOPE, BGM_END_BITTER, BGM_END_LIGHT, BGM_END_QUIET,
};
static const u16 names[SONGS] = {
    T_JUKE_TITLE, T_JUKE_DIALER, T_JUKE_CHAT, T_JUKE_CHAT_LATE, T_JUKE_UNEASE, T_JUKE_OMINOUS, T_JUKE_PURSUIT,
    T_JUKE_VERDICT, T_JUKE_ABSENT, T_JUKE_SHION, T_JUKE_HARU, T_JUKE_KEN, T_JUKE_YUKI, T_JUKE_KEIBU,
    T_JUKE_END_HOPE, T_JUKE_END_BITTER, T_JUKE_END_LIGHT, T_JUKE_END_QUIET,
};

static void item(u8 i)
{
    u8 sel = (u8)(i == g_cursor), cx = (u8)(4 + (i / PER_COL) * 30), y = ROW_Y(LIST_ROW + i % PER_COL);
    vdp_fill((u16)(cx - 2) * 8, y, 28 * 8, ROW_H, COL_BLACK);
    if (sel) txt_id((u8)(cx - 2), y, T_TITLE_CURSOR, COL_YELLOW, COL_BLACK);
    txt_id(cx, y, names[i], sel ? COL_YELLOW : COL_WHITE, COL_BLACK);
}

static u8 seen(void)
{
    u8 n = 0, k;
    for (k = 0; k < ENDINGS; k++) if (g_save.endings_seen & (1 << k)) n++;
    return n;
}

FAR(void, juke_init, (void)) { bgm_play(0); }

FAR(void, juke_update, (void))
{
    u8 p = input_pressed(), old = g_cursor;
    if (p & BTN_UP)    g_cursor = (u8)((g_cursor + SONGS - 1) % SONGS);
    if (p & BTN_DOWN)  g_cursor = (u8)((g_cursor + 1) % SONGS);
    if (p & (BTN_LEFT | BTN_RIGHT)) g_cursor = (u8)((g_cursor + PER_COL) % SONGS);
    if (old != g_cursor) { psg_beep(0x100, 2); item(old); item(g_cursor); }
    if (p & BTN_OK) { bgm_play(0); bgm_play(songs[g_cursor]); }
    if (input_digit() == 0) bgm_play(0);
    if (p & BTN_CANCEL) { bgm_play(0); screen_change(&scr_title); }
}

FAR(void, juke_draw, (void))
{
    u8 i, cx;
    ui_clear(COL_BLACK);
    txt_id(2, ROW_Y(0), T_TITLE_JUKE, COL_WHITE, COL_BLACK);
    cx = txt_id(44, ROW_Y(0), T_JUKE_SEEN, COL_GRAY, COL_BLACK);
    cx = txt_num(cx, ROW_Y(0), seen(), COL_YELLOW, COL_BLACK);
    cx = txt_id(cx, ROW_Y(0), T_JUKE_OF, COL_GRAY, COL_BLACK);
    txt_num(cx, ROW_Y(0), ENDINGS, COL_GRAY, COL_BLACK);
    for (i = 0; i < SONGS; i++) item(i);
    txt_id(1, ROW_Y(12), T_JUKE_HELP, COL_GRAY, COL_BLACK);
}

SCREEN(scr_juke, juke_init, juke_update, juke_draw, 0)
