/* SPDX-License-Identifier: MIT */
/* people.c — 人物メモ（仕様 §8.2）。部屋で会った人ごとに、プレイヤーの「いまの考え」を選んで書き留める。
 * 性別 / 年齢 / 職業は本当か / 誰かと同一人物か / 信用するか。進行には影響しない（最終夜の提出はこの延長） */
#include "screen.h"
#include "common.h"
#include "../far.h"
#include "../ram.h"
#include "../config.h"
#include "../data/screens.h"
#include "../data/text_ids.h"
#include "../data/scn_ids.h"
#include "../sys/vdp.h"
#include "../sys/text.h"
#include "../sys/input.h"
#include "../sys/psg.h"
#include "../sys/pointer.h"

#define COLS 5
static const u16 npc_names[NPC_COUNT] = { NPC_NAME_IDS };
static const u8 npc_colors[NPC_COUNT] = { NPC_COLORS };
static const u8 col_x[COLS] = { 14, 20, 28, 36, 52 };
static const u16 heads[COLS] = { T_PEOPLE_H_SEX, T_PEOPLE_H_AGE, T_PEOPLE_H_JOB, T_PEOPLE_H_SAME, T_PEOPLE_H_TRUST };
static const u16 v_sex[3] = { T_PV_NONE, T_PV_MALE, T_PV_FEMALE };
static const u16 v_age[4] = { T_PV_NONE, T_PV_10S, T_PV_20S, T_PV_30S };
static const u16 v_job[3] = { T_PV_NONE, T_PV_TRUE, T_PV_LIE };
static const u16 v_trust[3] = { T_PV_NONE, T_PV_YES, T_PV_NO };
static const u8 n_vals[COLS] = { 3, 4, 3, NPC_COUNT + 1, 3 };

static u8 g_rows[NPC_COUNT], g_nrows;

static u8 *field(u8 npc, u8 c)
{
    PersonNote *p = &g_save.people[npc - 1];
    switch (c) {
    case 0: return &p->sex;
    case 1: return &p->age;
    case 2: return &p->job;
    case 3: return &p->same_as;
    default: return &p->trust;
    }
}

/* 同一人物の欄: 0 = －、1 = いない、2.. = 人物（値 - 1） */
static void draw_value(u8 npc, u8 c, u8 y, u8 sel)
{
    u8 v = *field(npc, c), bg = sel ? COL_NAVY : COL_WHITE, fg = sel ? COL_WHITE : COL_BLACK;
    u8 x = col_x[c];
    vdp_fill((u16)x * 8, y, (u16)((c + 1 < COLS ? col_x[c + 1] : 63) - x) * 8, ROW_H, bg);
    if (sel) ptr_to((u16)x * 8 + 16, (u8)(y + 9));
    if (c == 3) {
        if (v >= 2) txt_id(x, y, npc_names[v - 2], npc_colors[v - 2], bg);
        else txt_id(x, y, v ? T_PV_ALONE : T_PV_NONE, fg, bg);
        return;
    }
    txt_id(x, y, c == 0 ? v_sex[v] : c == 1 ? v_age[v] : c == 2 ? v_job[v] : v_trust[v], fg, bg);
}

static void draw_person(u8 i)
{
    u8 npc = g_rows[i], y = ROW_Y(2 + i), c;
    vdp_fill(0, y, SCREEN_W, ROW_H, COL_WHITE);
    txt_id(1, y, npc_names[npc - 1], npc_colors[npc - 1], COL_WHITE);
    for (c = 0; c < COLS; c++) draw_value(npc, c, y, (u8)(i == g_cursor && c == g_step));
}

FAR(void, people_init, (void))
{
    u8 k;
    g_nrows = 0;
    for (k = 1; k <= NPC_COUNT; k++) if (g_save.met & (1 << (k - 1))) g_rows[g_nrows++] = k;
}

FAR(void, people_draw, (void))
{
    u8 c, i;
    ui_clear(COL_WHITE);
    ui_frame(T_APP_NAME, T_PEOPLE_TITLE);
    for (c = 0; c < COLS; c++) txt_id(col_x[c], ROW_Y(1), heads[c], COL_GRAY, COL_WHITE);
    if (!g_nrows) ui_row_at(3, 4, T_LIST_EMPTY, COL_GRAY, COL_WHITE);
    for (i = 0; i < g_nrows; i++) draw_person(i);
    ui_status(T_PEOPLE_HELP);
}

FAR(void, people_update, (void))
{
    u8 p = input_pressed(), oc = g_cursor, os = g_step;
    if (p & BTN_CANCEL) { screen_change(&scr_desk); return; }
    if (!g_nrows) return;
    if ((p & BTN_DOWN) && g_cursor + 1 < g_nrows) g_cursor++;
    if ((p & BTN_UP) && g_cursor) g_cursor--;
    if ((p & BTN_RIGHT) && g_step + 1 < COLS) g_step++;
    if ((p & BTN_LEFT) && g_step) g_step--;
    if (p & BTN_OK) {
        u8 npc = g_rows[g_cursor], *v = field(npc, g_step);
        *v = (u8)((*v + 1) % n_vals[g_step]);
        if (g_step == 3 && *v == npc + 1) *v = (u8)((*v + 1) % n_vals[3]);   /* 自分自身は選べない */
        ui_click();
    }
    if (oc != g_cursor) draw_person(oc);
    if (oc != g_cursor || os != g_step || (p & BTN_OK)) draw_person(g_cursor);
}

SCREEN(scr_people, people_init, people_update, people_draw, 0)
