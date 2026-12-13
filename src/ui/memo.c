/* SPDX-License-Identifier: MIT */
/* memo.c — メモ帳（仕様 §8.2）。写した発言を、出典（どこで・誰が・いつ）の 1 行と、発言の全部の行で並べる。
 * 写すのは発言ごと（チャットの 1 発言・文書の元の 1 行。折り返した続きの行もまとめて。DECISIONS #72）。欄には
 * 発言の 1 行目を持つ（前の版のセーブは続きの行を持っていることがあるので、出すときに 1 行目へ直す）。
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

#define LAST_ROW 11             /* 欄を並べる行（1〜11 行目） */
static u8 hgt[MEMO_MAX];        /* 欄ごとの行の数（出典 + 発言）。0 = まだ数えていない。メモ帳を開くたびに数え直す */
static const u16 npc_names[NPC_COUNT] = { NPC_NAME_IDS };
static const u8 npc_colors[NPC_COUNT] = { NPC_COLORS };

static u8 who(u8 cx, u8 y, u8 spk, u8 bg)
{
    if (spk == SPK_PLAYER) return txt_draw(cx, y, g_save.handle, COL_NAVY, bg);
    if (spk >= 1 && spk <= NPC_COUNT) return txt_id(cx, y, npc_names[spk - 1], npc_colors[spk - 1], bg);
    return cx;
}

/* 欄の発言を読む: 1 行目へ直し、行の数を返す。チャットの行は g_unit に入る */
static u8 load(MemoRef *m)
{
    u8 n;
    if (m->stream == 1) {
        u16 v = log_unit_far(m->night, m->line);
        m->line = UNIT_HEAD(v);
        return UNIT_N(v);
    }
    m->line = doc_unit(m->night, m->line, &n);
    return n;
}

/* 出典の行: 第 n 夜 23:32 チャット ハル / メール 日時 差出人 / 掲示板 名前 日時 / ページ 題（チャットは load の後に） */
static void source(const MemoRef *m, u8 y, u8 bg)
{
    u8 cx;
    if (m->stream == 1) {
        cx = txt_id(1, y, T_NIGHT_DAI, COL_GRAY, bg);
        cx = txt_num(cx, y, m->night, COL_GRAY, bg);
        cx = txt_id(cx, y, T_NIGHT_YA, COL_GRAY, bg);
        ui_clock((u8)(cx + 1), y, g_unit[0].time, COL_GRAY, bg);
        cx = txt_id((u8)(cx + 7), y, T_MEMO_SRC_CHAT, COL_GRAY, bg);
        who((u8)(cx + 1), y, g_unit[0].spk, bg);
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

/* 発言の j 行目を (x, y) に描く（load の後に）。チャットの 1 行目は名前と「＞」から、続きの行は本文の頭の桁に揃える。
 * 戻り値 = 1 行目の本文が始まる桁（続きの行に使う） */
static u8 body_row(const MemoRef *m, u8 j, u8 x, u8 y, u8 fg, u8 bg)
{
    if (m->stream == 1) {
        const LogRow *r = &g_unit[j];
        u8 cx = x;
        if (r->kind == LR_SYS || r->kind == LR_CONT) { txt_id(x, y, r->text, fg, bg); return x; }
        cx = who(x, y, r->spk, bg);
        if (r->kind == LR_ENTER || r->kind == LR_LEAVE) { txt_id(cx, y, r->kind == LR_ENTER ? T_CHAT_ENTER : T_CHAT_LEAVE, fg, bg); return cx; }
        cx = txt_id(cx, y, r->kind == LR_WHISPER ? T_CHAT_WHISPER : T_CHAT_ARROW, COL_GRAY, bg);
        txt_id(cx, y, r->text, fg, bg);
        return cx;
    }
    {
        DocRow d;
        doc_row(m->night, (u16)(m->line + j), &d);
        txt_id(x, y, d.text, fg, bg);
        return x;
    }
}

/* 推理の提出の欄（1 行）: 発言の 1 行目だけ（欄は 40 桁ほどで、1 行目で埋まる） */
void memo_body(MemoRef *m, u8 x, u8 y, u8 fg, u8 bg)
{
    load(m);
    body_row(m, 0, x, y, fg, bg);
}

/* 使っている欄を詰めて数える（消すと欄に穴があくので、表示は詰める） */
static u8 nth(u8 k)
{
    u8 i;
    for (i = 0; i < MEMO_MAX; i++) if (g_save.memo[i].stream && !k--) return i;
    return 0xFF;
}

static u8 count(void) { u8 n = 0, i; for (i = 0; i < MEMO_MAX; i++) if (g_save.memo[i].stream) n++; return n; }

static u8 height(u8 i)
{
    if (!hgt[i]) hgt[i] = (u8)(1 + load(&g_save.memo[i]));
    return hgt[i];
}

/* k 件目（詰めた番号）の欄が始まる行（上に隠れていれば 0、下にはみ出すなら 0xFF） */
static u8 row_of(u16 k)
{
    u16 j;
    u8 row = 1;
    if (k < g_view.top) return 0;
    for (j = g_view.top; j < k; j++) {
        row += height(nth((u8)j));
        if (row > LAST_ROW) return 0xFF;
    }
    return (u8)(row + height(nth((u8)k)) - 1 <= LAST_ROW ? row : 0xFF);
}

/* k 件目を row 行目から描く（出典 1 行 + 発言の行） */
static void entry(u16 k, u8 row)
{
    u8 i = nth((u8)k), y = ROW_Y(row), sel = (u8)(k == g_view.cur), n, j, tx;
    u8 bg = sel ? COL_NAVY : COL_WHITE, fg = sel ? COL_WHITE : COL_BLACK;
    MemoRef *m = &g_save.memo[i];
    n = load(m);
    hgt[i] = (u8)(1 + n);
    vdp_fill(0, y, SCREEN_W, (u16)ROW_H * (1 + n), bg);
    if (sel) ptr_to(120, (u8)(y + ROW_H + 9));
    source(m, y, bg);
    tx = body_row(m, 0, m->stream == 1 ? 3 : 1, (u8)(y + ROW_H), fg, bg);     /* 文書の行は 62 桁あるので 1 桁目から */
    for (j = 1; j < n; j++) body_row(m, j, tx, (u8)(y + ROW_H * (1 + j)), fg, bg);
}

static void draw_entries(void)
{
    u16 k = g_view.top;
    u8 row = 1;
    while (k < g_view.total && row + height(nth((u8)k)) - 1 <= LAST_ROW) {
        entry(k, row);
        row += hgt[nth((u8)k)];
        k++;
    }
    if (row <= LAST_ROW) vdp_fill(0, ROW_Y(row), SCREEN_W, (u16)ROW_H * (LAST_ROW + 1 - row), COL_WHITE);
}

FAR(void, memo_init, (void))
{
    u8 i;
    for (i = 0; i < MEMO_MAX; i++) hgt[i] = 0;
    g_view.top = g_view.cur = 0;
    g_view.total = count();
}

FAR(void, memo_draw, (void))
{
    ui_clear(COL_WHITE);
    ui_frame(T_APP_NAME, T_MEMO_TITLE);
    if (!g_view.total) ui_row_at(2, 4, T_LIST_EMPTY, COL_GRAY, COL_WHITE);
    else draw_entries();
    ui_status(g_vpick ? T_MEMO_PICK_EV : T_MEMO_HELP);
}

/* ナビ（ui/nav.c）から: k 件目の欄が始まる行（0 = 上に隠れている / 0xFF = 下にはみ出す） */
FAR(u8, memo_row_at, (u8 k)) { return row_of(k); }

/* メモの発言に付いている手がかり（無ければ 0xFE。0xFE どうしは表に無いので、外れとして流される） */
u8 memo_clue(const MemoRef *m)
{
    DocRow d;
    u8 c, n;
    u16 k;
    if (m->stream == 1) { c = log_clue_far(m->night, m->line); return c == 0xFF ? 0xFE : c; }   /* その発言の終わりまで見る */
    for (k = doc_unit(m->night, m->line, &n); n; n--, k++) {        /* 元の 1 行の、どの行に付いていても */
        doc_row(m->night, k, &d);
        if (d.attr & DA_CLUE) return d.arg;
    }
    return 0xFE;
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
        if (g_view.top > g_view.cur) g_view.top = g_view.cur;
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
    while (row_of(g_view.cur) == 0xFF) g_view.top++;      /* 選んだ欄の全部が見えるまで送る */
    if (top != g_view.top) draw_entries();
    else if (old != g_view.cur) { entry(old, row_of(old)); entry(g_view.cur, row_of(g_view.cur)); }
    if (p & BTN_CANCEL) {
        if (g_step) { g_step = 0; ui_status(T_MEMO_HELP); }
        else if (g_vpick) { g_vpick = 0; screen_change(&scr_verdict); }
        else screen_change(&scr_desk);
    }
    if ((p & BTN_OK) && g_view.total) act();
}

SCREEN(scr_memo, memo_init, memo_update, memo_draw, 0)
