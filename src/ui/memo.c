/* SPDX-License-Identifier: MIT */
/* memo.c — メモ帳（仕様 §8.2）。写した行を、出典（どこで・誰が・いつ）つきで 1 件 2 行で並べる。
 * 中身は持たず、チャットの行は過去ログの再生から、文書の行は文書から、そのつど取り出す。
 * SPACE で「突きつける」か「消す」。突きつけは 2 件を組にして、相手と場所（チャット＝みんなの前 / メール＝その人にだけ）を
 * 選ぶ。組の手がかり（その行に付いた clue）で core/request.c の表を引く */
#include "screen.h"
#include "common.h"
#include "popup.h"
#include "../far.h"
#include "../ram.h"
#include "../config.h"
#include "../data/screens.h"
#include "../data/text_ids.h"
#include "../data/scn_ids.h"
#include "../core/doc.h"
#include "../core/request.h"
#include "../core/scn_vm.h"
#include "../core/scn_ops.h"
#include "../sys/vdp.h"
#include "../sys/text.h"
#include "../sys/input.h"
#include "../sys/psg.h"
#include "../sys/pointer.h"

#define PER 5                   /* 1 画面に 5 件（2 行ずつ） */
static const u16 npc_names[NPC_COUNT] = { NPC_NAME_IDS };
static const u8 npc_colors[NPC_COUNT] = { NPC_COLORS };

static u8 who(u8 cx, u8 y, u8 spk, u8 bg)
{
    if (spk == SPK_PLAYER) return txt_draw(cx, y, g_save.handle, COL_NAVY, bg);
    if (spk >= 1 && spk <= NPC_COUNT) return txt_id(cx, y, npc_names[spk - 1], npc_colors[spk - 1], bg);
    return cx;
}

/* 出典の行: 第 n 夜 23:32 チャット ハル / メール 日時 差出人 / 掲示板 名前 日時 / ページ 題 */
static void source(const MemoRef *m, u8 y, u8 bg)
{
    u8 cx;
    if (m->stream == 1) {
        cx = txt_id(1, y, T_NIGHT_DAI, COL_GRAY, bg);
        cx = txt_num(cx, y, m->night, COL_GRAY, bg);
        cx = txt_id(cx, y, T_NIGHT_YA, COL_GRAY, bg);
        if (log_get(m->night, m->line)) {
            ui_clock((u8)(cx + 1), y, g_logrow.time, COL_GRAY, bg);
            cx = txt_id((u8)(cx + 7), y, T_MEMO_SRC_CHAT, COL_GRAY, bg);
            who((u8)(cx + 1), y, g_logrow.spk, bg);
        }
        return;
    }
    switch (doc_byte(m->night, DH_KIND)) {
    case DK_MAIL:
        cx = txt_id(1, y, T_MEMO_SRC_MAIL, COL_GRAY, bg);
        if (doc_word(m->night, DH_META)) cx = txt_id((u8)(cx + 1), y, doc_word(m->night, DH_META), COL_GRAY, bg);
        else cx = ui_date((u8)(cx + 1), y, doc_when(m->night), COL_GRAY, bg);   /* 依頼の報告は届いた日時 */
        g_txt_maxcol = 63;
        txt_id((u8)(cx + 1), y, doc_word(m->night, DH_META2), COL_GRAY, bg);
        g_txt_maxcol = 0;
        break;
    case DK_POST:
        cx = txt_id(1, y, T_MEMO_SRC_POST, COL_GRAY, bg);
        cx = txt_id((u8)(cx + 1), y, doc_word(m->night, DH_TITLE), COL_GRAY, bg);
        txt_id((u8)(cx + 1), y, doc_word(m->night, DH_META), COL_GRAY, bg);
        break;
    default:
        cx = txt_id(1, y, T_MEMO_SRC_PAGE, COL_GRAY, bg);
        txt_id((u8)(cx + 1), y, doc_word(m->night, DH_TITLE), COL_GRAY, bg);
    }
}

void memo_body(const MemoRef *m, u8 x, u8 y, u8 fg, u8 bg)
{
    if (m->stream == 1) {
        LogRow r;
        u8 cx;
        if (!log_get(m->night, m->line)) return;
        r = g_logrow;
        if (r.kind == LR_SYS) { txt_id(x, y, r.text, fg, bg); return; }
        cx = who(x, y, r.spk, bg);
        if (r.kind == LR_ENTER || r.kind == LR_LEAVE) { txt_id(cx, y, r.kind == LR_ENTER ? T_CHAT_ENTER : T_CHAT_LEAVE, fg, bg); return; }
        cx = txt_id(cx, y, r.kind == LR_WHISPER ? T_CHAT_WHISPER : T_CHAT_ARROW, COL_GRAY, bg);
        txt_id(cx, y, r.text, fg, bg);
        return;
    }
    {
        DocRow d;
        doc_row(m->night, m->line, &d);
        txt_id(x, y, d.text, fg, bg);
    }
}

/* 使っている欄を詰めて数える（消すと欄に穴があくので、表示は詰める） */
static u8 nth(u8 k)
{
    u8 i;
    for (i = 0; i < MEMO_MAX; i++) if (g_save.memo[i].stream && !k--) return i;
    return 0xFF;
}

static u8 count(void) { u8 n = 0, i; for (i = 0; i < MEMO_MAX; i++) if (g_save.memo[i].stream) n++; return n; }

static void entry(u8 k)
{
    u8 i = nth((u8)(g_view.top + k)), y = ROW_Y(1 + k * 2), sel = (u8)(g_view.top + k == g_view.cur);
    u8 bg = sel ? COL_NAVY : COL_WHITE;
    vdp_fill(0, y, SCREEN_W, ROW_H * 2, bg);
    if (i == 0xFF) return;
    if (sel) ptr_to(120, (u8)(y + ROW_H + 9));
    source(&g_save.memo[i], y, bg);
    memo_body(&g_save.memo[i], 3, (u8)(y + ROW_H), sel ? COL_WHITE : COL_BLACK, bg);
}

static void draw_entries(void) { u8 k; for (k = 0; k < PER; k++) entry(k); }

FAR(void, memo_init, (void)) { g_view.top = g_view.cur = 0; g_view.total = count(); }

FAR(void, memo_draw, (void))
{
    ui_clear(COL_WHITE);
    ui_frame(T_APP_NAME, T_MEMO_TITLE);
    if (!g_view.total) ui_row_at(2, 4, T_LIST_EMPTY, COL_GRAY, COL_WHITE);
    else draw_entries();
    ui_status(g_vpick ? T_MEMO_PICK_EV : T_MEMO_HELP);
}

/* メモの行に付いている手がかり（無ければ 0xFE。0xFE どうしは表に無いので、外れとして流される） */
u8 memo_clue(const MemoRef *m)
{
    DocRow d;
    u8 c;
    if (m->stream == 1) { c = log_clue_far(m->night, m->line); return c == 0xFF ? 0xFE : c; }
    doc_row(m->night, m->line, &d);
    return d.attr & DA_CLUE ? d.arg : 0xFE;
}

/* ナビ（ui/nav.c）から: i 番の欄の手がかり（空きは 0xFE） */
FAR(u8, memo_clue_at, (u8 i)) { return g_save.memo[i].stream ? memo_clue(&g_save.memo[i]) : 0xFE; }

static void contra(u8 first, u8 second)
{
    u8 mask = g_save.met, npc, k;
    for (k = 0; k < NPC_COUNT; k++) if (g_save.gone_night[k]) mask &= (u8)~(1 << k);
    npc = pick_npc(mask, T_CONTRA_WHO);
    if (!npc) return;
    g_popup[0] = T_CONTRA_VIA; g_popup[1] = T_CONTRA_CHAT; g_popup[2] = T_CONTRA_MAIL; g_popup[3] = T_CONTRA_WHISPER;
    /* ささやきは第 10 夜から、いま部屋にいる人にだけ */
    k = popup_run((u8)((g_save.opened & (1 << OPEN_WHISPER)) && (g_vm.members & (1 << (npc - 1))) ? 3 : 2));
    if (!k) return;
    g_req_target = npc;
    g_req_via = k;                                   /* 1 チャット / 2 メール / 3 ささやき（VIA_* と同じ番号） */
    contra_make(memo_clue(&g_save.memo[first]), memo_clue(&g_save.memo[second]));
    if (g_req_via != VIA_MAIL) vm_log_ask(T_CONTRA_SAY, (u16)(npc | (g_req_via == VIA_WHISPER ? SPK_WHISPER : 0)));   /* ログに残る */
    g_save.clock += 2;
    popup_msg(T_CONTRA_SENT);
}

static void act(void)
{
    u8 i = nth((u8)g_view.cur);
    if (g_vpick) {                                   /* 推理の提出の証拠を選んでいる */
        g_vev[g_vpick - 1] = (u8)(i + 1);
        g_vpick = 0;
        screen_change(&scr_verdict);
        return;
    }
    if (g_step) {                                    /* 2 件目を選んだ */
        g_step = 0;
        ui_status(T_MEMO_HELP);
        if (i != g_view.list[0]) contra(g_view.list[0], i);
        return;
    }
    g_popup[0] = T_MEMO_ACT; g_popup[1] = T_MEMO_ACT_CONTRA; g_popup[2] = T_MEMO_ACT_DEL;
    switch (popup_run(2)) {
    case 1:
        g_step = 1;
        g_view.list[0] = i;
        ui_status(T_MEMO_PICK2);
        break;
    case 2:
        g_save.memo[i].stream = 0;
        g_view.total = count();
        if (g_view.cur && g_view.cur >= g_view.total) g_view.cur--;
        g_dirty = 1;
        break;
    default:
        break;
    }
}

FAR(void, memo_update, (void))
{
    u8 p = input_pressed();
    u16 old = g_view.cur, top = g_view.top;
    if ((p & BTN_DOWN) && g_view.cur + 1 < g_view.total) g_view.cur++;
    if ((p & BTN_UP) && g_view.cur) g_view.cur--;
    if (g_view.cur < g_view.top) g_view.top = g_view.cur;
    if (g_view.cur >= g_view.top + PER) g_view.top = (u16)(g_view.cur - PER + 1);
    if (top != g_view.top) draw_entries();
    else if (old != g_view.cur) { entry((u8)(old - top)); entry((u8)(g_view.cur - top)); }
    if (p & BTN_CANCEL) {
        if (g_step) { g_step = 0; ui_status(T_MEMO_HELP); }
        else if (g_vpick) { g_vpick = 0; screen_change(&scr_verdict); }
        else screen_change(&scr_desk);
    }
    if ((p & BTN_OK) && g_view.total) act();
}

SCREEN(scr_memo, memo_init, memo_update, memo_draw, 0)
