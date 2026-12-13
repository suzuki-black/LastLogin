/* SPDX-License-Identifier: MIT */
/* verdict.c — 推理の提出（仕様 §9。最終夜に、チャットの「伝える」から開く）。
 * (1) 最初に戻ってきた「シオン」は誰か (2) 二度目は誰か (3) シオンに何が起きたか (4) 責任は誰にあるか
 * (5) 裏づけのメモを 3 件まで (6) 誰に託すか。←→ で答えを変え、証拠の欄で SPACE を押すとメモ帳から選ぶ。
 * 「この推理を伝える」で core/ending.c が結末を選び、結末の画面へ。答えはカウンタ N_V* に入れる
 * （最終夜は保存しないので、セーブの欄を新しく足さない） */
#include "screen.h"
#include "common.h"
#include "popup.h"
#include "../far.h"
#include "../ram.h"
#include "../config.h"
#include "../data/screens.h"
#include "../data/text_ids.h"
#include "../data/scn_ids.h"
#include "../core/ending.h"
#include "../core/scn_vm.h"
#include "../sys/vdp.h"
#include "../sys/text.h"
#include "../sys/input.h"
#include "../sys/psg.h"
#include "../sys/pointer.h"

#define ROWS 9
#define R_EV 4                  /* 証拠の欄の最初の行 */
#define R_TO 7
#define R_GO 8
#define VAL_COL 24
static const u16 npc_names[NPC_COUNT] = { NPC_NAME_IDS };
static const u8 npc_colors[NPC_COUNT] = { NPC_COLORS };
static const u16 labels[ROWS] = { T_VD_Q1, T_VD_Q2, T_VD_Q3, T_VD_Q4, T_VD_EV1, T_VD_EV2, T_VD_EV3, T_VD_Q6, T_VD_GO };
static const u16 v3[5] = { T_VD_UNSET, T_VD_EVENT, T_VD_ACCIDENT, T_VD_VANISH, T_VD_STAGED };
static const u16 vto[3] = { T_VD_TO_ALL, T_VD_TO_ONLY, T_VD_TO_NOONE };
static const u8 counter[ROWS] = { N_V1, N_V2, N_V3, N_V4, 0, 0, 0, N_VTO, 0 };

void memo_body(MemoRef *m, u8 cx, u8 y, u8 fg, u8 bg);   /* 発言の 1 行目 */
u8 memo_clue(const MemoRef *m);

/* その欄で選べる値か（人物は会ったことのある人。託す相手は消えていない人で、シオンは除く） */
static u8 allowed(u8 row, u8 v)
{
    if (v == 0) return 1;
    if (row == 2) return (u8)(v <= V_STAGED);
    if (row == R_TO) {
        if (v >= V_TO_ALL) return (u8)(v <= V_TO_NOONE);
        return (u8)(v != NPC_SHION && (g_save.met & (1 << (v - 1))) && !g_save.gone_night[v - 1]);
    }
    if (v == V_OUTSIDER) return 1;
    return (u8)(v <= NPC_COUNT && (v == NPC_SHION || (g_save.met & (1 << (v - 1)))));
}

static void step_value(u8 row, s8 d)
{
    u8 *v = &g_save.counters[counter[row]], k, top = row == R_TO ? V_TO_NOONE : row == 2 ? V_STAGED : V_OUTSIDER;
    for (k = 0; k <= top; k++) {
        *v = (u8)(d > 0 ? (*v >= top ? 0 : *v + 1) : (*v ? *v - 1 : top));
        if (allowed(row, *v)) return;
    }
}

static void value(u8 row, u8 y, u8 fg, u8 bg)
{
    u8 v, cx = VAL_COL;
    if (row >= R_EV && row < R_TO) {
        v = g_vev[row - R_EV];
        if (!v) { txt_id(cx, y, T_VD_EV_NONE, COL_GRAY, bg); return; }
        g_txt_maxcol = 63;
        memo_body(&g_save.memo[v - 1], cx, y, fg, bg);
        g_txt_maxcol = 0;
        return;
    }
    if (row == R_GO) return;
    v = g_save.counters[counter[row]];
    if (!v) { txt_id(cx, y, T_VD_UNSET, COL_GRAY, bg); return; }
    if (row == 2) { txt_id(cx, y, v3[v], fg, bg); return; }
    if (row == R_TO && v >= V_TO_ALL) { txt_id(cx, y, vto[v - V_TO_ALL], fg, bg); return; }
    if (v == V_OUTSIDER) { txt_id(cx, y, row == 3 ? T_VD_NOBODY : T_VD_OUTSIDER, fg, bg); return; }
    if (v == NPC_SHION && row != R_TO) { txt_id(cx, y, T_VD_SELF, fg, bg); return; }
    cx = txt_id(cx, y, npc_names[v - 1], bg == COL_NAVY ? COL_WHITE : npc_colors[v - 1], bg);
    if (row == R_TO) txt_id(cx, y, T_VD_TO_POLICE, fg, bg);
}

static void row(u8 r)
{
    u8 y = ROW_Y(2 + r), sel = (u8)(r == g_cursor), bg = sel ? COL_NAVY : COL_WHITE, fg = sel ? COL_WHITE : COL_BLACK;
    vdp_fill(0, y, SCREEN_W, ROW_H, bg);
    if (r == R_GO) {
        txt_id(20, y, T_VD_GO, sel ? COL_YELLOW : COL_BLUE, bg);
        if (sel) ptr_to(200, (u8)(y + 9));
        return;
    }
    txt_id(1, y, labels[r], sel ? COL_YELLOW : COL_BLUE, bg);
    value(r, y, fg, bg);
    if (sel) ptr_to(VAL_COL * 8 + 24, (u8)(y + 9));
}

FAR(void, verdict_init, (void)) { g_cursor = g_vcur; }

FAR(void, verdict_draw, (void))
{
    u8 r;
    ui_clear(COL_WHITE);
    ui_frame(T_APP_NAME, T_VD_TITLE);
    ui_row_at(1, 1, T_VD_LEAD, COL_DGRAY, COL_WHITE);
    for (r = 0; r < ROWS; r++) row(r);
    ui_status(T_VD_HELP);
}

static void submit(void)
{
    u8 i, e;
    g_popup[0] = T_VD_SURE; g_popup[1] = T_YES; g_popup[2] = T_NO;
    if (popup_run(2) != 1) return;
    for (i = 0; i < EV_MAX; i++) {
        u8 m = g_vev[i];
        u8 c = m ? memo_clue(&g_save.memo[m - 1]) : 0xFE;
        g_save.counters[N_VE1 + i] = (u8)(m ? (c == 0xFE ? 0xFF : c + 1) : 0);
    }
    e = ending_eval();
    g_ending = e;
    screen_change(&scr_ending);
}

FAR(void, verdict_update, (void))
{
    u8 p = input_pressed(), old = g_cursor;
    if ((p & BTN_DOWN) && g_cursor + 1 < ROWS) g_cursor++;
    if ((p & BTN_UP) && g_cursor) g_cursor--;
    if (old != g_cursor) { row(old); row(g_cursor); g_vcur = g_cursor; }
    if (p & BTN_CANCEL) { screen_change(&scr_chat); return; }
    /* ★答えの欄（1〜4 と託す相手）。前は counter[g_cursor] が 0 でないかで見ていて、(1) の欄（N_V1 = 0）だけ
     *   値を変えられなかった（ナビゲーションモードの自動操縦の試験で見つかった） */
    if ((p & (BTN_LEFT | BTN_RIGHT)) && (g_cursor < R_EV || g_cursor == R_TO)) {
        step_value(g_cursor, (s8)(p & BTN_RIGHT ? 1 : -1));
        psg_beep(0x100, 2);
        row(g_cursor);
    }
    if (!(p & BTN_OK)) return;
    ui_click();
    if (g_cursor >= R_EV && g_cursor < R_TO) {          /* メモ帳から 1 件選ぶ（同じ欄でもう一度押すと外す） */
        if (g_vev[g_cursor - R_EV]) { g_vev[g_cursor - R_EV] = 0; row(g_cursor); return; }
        g_vpick = (u8)(g_cursor - R_EV + 1);
        screen_change(&scr_memo);
        return;
    }
    if (g_cursor == R_GO) { submit(); return; }
    if (g_cursor < R_EV || g_cursor == R_TO) { step_value(g_cursor, 1); row(g_cursor); }
}

SCREEN(scr_verdict, verdict_init, verdict_update, verdict_draw, 0)
