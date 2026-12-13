/* SPDX-License-Identifier: MIT */
/* view.c — 行を読む画面。行は「出どころ」（文書 1 つ / 掲示板の書き込みの列 / 過去ログ）から 1 行ずつ取り出して描き、
 * RAM には持たない。カーソルの行を SPACE で、リンクならたどり、文の行ならメモ帳へ写す（仕様 §8.2: 出典つき）。
 * カーソルは「発言」ごとに動く（チャットの 1 発言・文書の元の 1 行。折り返した続きの行もまとめて選ぶ。DECISIONS #72）。
 * ホームページは上から 1 行ずつ現れ（回線の速さの再現, 仕様 §8.3）、SPACE で文字だけ先に出せる。
 * ページの画像・流れる文字・ステータスバーの文は ui/anim.c が動かす */
#include "view.h"
#include "screen.h"
#include "common.h"
#include "popup.h"
#include "anim.h"
#include "ring.h"
#include "nav.h"
#include "../far.h"
#include "../ram.h"
#include "../config.h"
#include "../data/screens.h"
#include "../data/text_ids.h"
#include "../data/scn_ids.h"
#include "../core/doc.h"
#include "../core/scn_ops.h"
#include "../sys/vdp.h"
#include "../sys/text.h"
#include "../sys/input.h"
#include "../sys/psg.h"
#include "../sys/bgmdrv.h"
#include "../sys/pointer.h"
#include "../sys/pcm.h"

#define ROWS     11             /* 1〜11 行目 */
#define HOLD_DELAY 18          /* ↑↓ を押し続けたら、この後は続けて動かす（フレーム） */
static u8 hold_frames;
static u8 ptr_off;              /* 送るためにポインタを隠している */
static u8 cur_n = 1;            /* カーソルの発言の行の数（g_view.cur がその 1 行目） */
#define VK_NONE  0
#define VK_TEXT  1
#define VK_CHAT  2
#define VK_HEAD  3              /* メールの件名 / 書き込みの No. と名前と日時 / ページのカウンタ */
#define VK_META  4              /* メールの差出人 / 書き込みのホスト / ページの最終更新日 */
#define VK_DATE  5              /* メールの日付 */
#define VK_BLANK 6
#define LOAD_FRAMES 3           /* ページの 1 行が現れるまで */

typedef struct { u8 kind, doc; u16 row; DocRow d; LogRow c; } VRow;

static const u16 npc_names[NPC_COUNT] = { NPC_NAME_IDS };
static const u8 npc_colors[NPC_COUNT] = { NPC_COLORS };
static const u16 npc_hosts[NPC_COUNT] = { NPC_HOST_IDS };

/* ---- 行の取り出し ---- */
static u8 head_rows(u8 doc)           /* メールのヘッダの行の数（文書の頭に並んでいる） */
{
    DocRow r;
    u8 n = 0;
    while (n < doc_rows(doc)) { doc_row(doc, n, &r); if (!(r.attr & DA_HEADER)) break; n++; }
    return n;
}

static u8 lead(void) { return (u8)(doc_byte(g_view.doc, DH_KIND) == DK_MAIL ? 4 : 3); }

static u16 total(void)
{
    u16 t = 0;
    u8 i;
    if (g_view.src == VS_LOG) return log_rows_far(g_view.doc);   /* 過去ログの再生はバンク 12（FAR） */
    if (g_view.src == VS_BOARD) {
        for (i = 0; i < g_view.n; i++) t += (u16)(doc_rows(g_view.list[i]) + 3);
        return t;
    }
    t = (u16)(lead() + doc_rows(g_view.doc));
    if (doc_byte(g_view.doc, DH_KIND) == DK_MAIL && !g_view.hdr) t -= head_rows(g_view.doc);
    return t;
}

static void doc_part(VRow *v, u8 doc, u16 k, u8 lead_n, u8 skip)
{
    v->doc = doc;
    if (k < lead_n) {
        static const u8 mail_kinds[4] = { VK_HEAD, VK_META, VK_DATE, VK_BLANK };
        static const u8 other[3] = { VK_HEAD, VK_META, VK_BLANK };
        v->kind = lead_n == 4 ? mail_kinds[k] : other[k];
        return;
    }
    v->kind = VK_TEXT;
    v->row = (u16)(k - lead_n + skip);
    doc_row(doc, v->row, &v->d);
}

static void get(u16 k, VRow *v)
{
    u8 i;
    v->kind = VK_NONE;
    if (k >= g_view.total) return;
    if (g_view.src == VS_LOG) {
        if (log_get(g_view.doc, k)) { v->c = g_logrow; v->kind = VK_CHAT; v->row = k; }
        return;
    }
    if (g_view.src == VS_DOC) {
        u8 skip = (u8)(doc_byte(g_view.doc, DH_KIND) == DK_MAIL && !g_view.hdr ? head_rows(g_view.doc) : 0);
        doc_part(v, g_view.doc, k, lead(), skip);
        return;
    }
    for (i = 0; i < g_view.n; i++) {          /* 掲示板: 書き込みごとに 見出し・ホスト・本文・空行 */
        u16 len = (u16)(doc_rows(g_view.list[i]) + 3);
        if (k < len) {
            if (k == len - 1) { v->kind = VK_BLANK; return; }
            doc_part(v, g_view.list[i], k, 2, 0);
            return;
        }
        k -= len;
    }
}

/* k 行目を含む発言（チャットの 1 発言 / 文書の元の 1 行）の 1 行目。*n = 行の数。見出しなどは 1 行ずつ */
static u16 unit(u16 k, u8 *n)
{
    VRow v;
    u16 h;
    *n = 1;
    if (g_view.src == VS_LOG) { h = log_unit_far(g_view.doc, k); *n = UNIT_N(h); return UNIT_HEAD(h); }
    get(k, &v);
    if (v.kind != VK_TEXT) return k;
    h = doc_unit(v.doc, v.row, n);
    return (u16)(k - (v.row - h));
}

static u8 in_cur(u16 k) { return (u8)(k >= g_view.cur && k < g_view.cur + cur_n); }

/* ---- 描画 ---- */
/* 地の色が暗いページ（紺・茶など）では、リンクや見出しの文字を明るい色にする */
static u8 dark(u8 bg) { return (u8)(bg == COL_BLACK || bg == COL_NAVY || bg == COL_DGRAY || bg == COL_BROWN ||
                                     bg == COL_TEAL || bg == COL_BLUE || bg == COL_PURPLE || bg == COL_RED); }
static u8 ink(u8 bg) { return dark(bg) ? COL_WHITE : COL_BLACK; }
static u8 link_ink(u8 bg) { return dark(bg) ? COL_CYAN : COL_BLUE; }

static u8 name(u8 cx, u8 y, u8 spk, u8 bg)
{
    if (spk == SPK_PLAYER) return txt_draw(cx, y, g_save.handle, COL_NAVY, bg);
    if (spk >= 1 && spk <= NPC_COUNT) return txt_id(cx, y, npc_names[spk - 1], npc_colors[spk - 1], bg);
    return cx;
}

static void draw_chat(const LogRow *r, u8 y, u8 fg, u8 bg)
{
    u8 cx = 1;
    if (r->kind == LR_SAY || r->kind == LR_CONT || r->kind == LR_WHISPER) {
        if (r->kind == LR_WHISPER) { cx = name(1, y, r->spk, bg); cx = txt_id(cx, y, T_CHAT_WHISPER, COL_PURPLE, bg); }
        if (r->kind == LR_SAY) { cx = name(1, y, r->spk, bg); cx = txt_id(cx, y, T_CHAT_ARROW, COL_GRAY, bg); }
        else cx = 4;
        txt_id(cx, y, r->text, fg, bg);
    } else {
        cx = txt_id(1, y, T_CHAT_STAR, COL_GRAY, bg);
        if (r->kind == LR_SYS) txt_id(cx, y, r->text, COL_DGRAY, bg);
        else {
            cx = txt_id(name(cx, y, r->spk, bg), y, r->kind == LR_LEAVE ? T_CHAT_LEAVE :
                        (r->text & ENTER_HOST) ? T_CHAT_ENTER_HOST : T_CHAT_ENTER, COL_DGRAY, bg);   /* ui/chat_draw.c と同じ */
            if (r->kind == LR_ENTER && (r->text & ENTER_HOST)) {      /* ホストの表示（なりすましは実際の人） */
                g_txt_maxcol = 57;
                txt_id((u8)(cx + 1), y, npc_hosts[((u8)r->text ? (u8)r->text : 1) - 1], COL_GRAY, bg);
                g_txt_maxcol = 0;
            }
        }
    }
    ui_clock(58, y, r->time, COL_GRAY, bg);
}

static void draw_head(const VRow *v, u8 y, u8 bg)
{
    u8 d = v->doc, kind = doc_byte(d, DH_KIND), cx, who = doc_byte(d, DH_WHO);
    if (kind == DK_MAIL) {
        cx = txt_id(1, y, T_VIEW_SUBJECT, COL_GRAY, bg);
        txt_id(cx, y, doc_word(d, DH_TITLE), COL_BLUE, bg);
    } else if (kind == DK_POST) {
        cx = txt_id(1, y, T_VIEW_NO, COL_GRAY, bg);
        cx = txt_num(cx, y, doc_byte(d, DH_NO), COL_GRAY, bg);
        cx = txt_id((u8)(cx + 1), y, doc_word(d, DH_TITLE), who ? npc_colors[who - 1] : COL_BLACK, bg);
        txt_id((u8)(cx + 2), y, doc_word(d, DH_META), COL_DGRAY, bg);
    } else {
        cx = txt_id(16, y, T_VIEW_COUNTER1, ink(bg), bg);
        txt_num_pad(cx, y, doc_counter(d), 6, dark(bg) ? COL_YELLOW : COL_RED, bg);
        txt_id((u8)(cx + 7), y, T_VIEW_COUNTER2, ink(bg), bg);
    }
}

static void draw_meta(const VRow *v, u8 y, u8 bg)
{
    u8 d = v->doc, kind = doc_byte(d, DH_KIND), cx;
    if (kind == DK_MAIL) {
        cx = txt_id(1, y, v->kind == VK_META ? T_VIEW_FROM : T_VIEW_DATE, COL_GRAY, bg);
        if (v->kind == VK_DATE && !doc_word(d, DH_META)) ui_date(cx, y, doc_when(d), COL_BLACK, bg);   /* 依頼の報告 */
        else txt_id(cx, y, doc_word(d, v->kind == VK_META ? DH_META2 : DH_META), COL_BLACK, bg);
    } else if (doc_word(d, DH_META2)) {
        txt_id(kind == DK_POST ? 3 : 40, y, doc_word(d, DH_META2), dark(bg) ? COL_CREAM : COL_GRAY, bg);
    }
}

/* ページの中の流れる文字を、この行で流し始める */
static void marquee_at(const VRow *v, u8 y)
{
    Marquee *m = &g_mq[MQ_PAGE];
    m->text = v->d.text;
    m->dy = y;
    m->fg = v->d.color;
    m->bg = g_view.bg;
    anim_start(MQ_PAGE);
}

static u8 slot_y;               /* 0 でなければ、表ではなく輪（ページ 1）のこの行に描く（滑らかな送りの新しい行。ring.c） */

/* i 行目（0〜10）に k 行目を描く（カーソルの発言の行なら選んだ色で）。表に描いたら、輪の写しが古くなるので印を付ける */
static void draw_row(u8 i, u16 k)
{
    VRow v;
    u8 sel = in_cur(k), y = slot_y ? slot_y : ROW_Y(1 + i), bg = sel ? COL_NAVY : g_view.bg;
    vdp_fill(0, slot_y ? vdp_p1(slot_y) : y, SCREEN_W, ROW_H, bg);
    if (slot_y) { vdp_wait_cmd(); g_gpage = 1; }
    else g_ring_dirty |= (u16)(1u << i);
    if (k == g_view.cur) ptr_to(120, (u8)(ROW_Y(1 + i) + 9));
    get(k, &v);
    switch (v.kind) {
    case VK_TEXT:
        if ((v.d.attr & DA_SOUND) && !v.d.arg) break;      /* 音の説明は、再生した後に箱で出す */
        if (v.d.attr & DA_IMAGE) { g_gx = v.d.col; g_gy = y; anim_image(v.d.arg, (u8)v.d.text); break; }
        if (v.d.attr & DA_MARQUEE) { if (!slot_y) marquee_at(&v, y); break; }   /* 輪の行では流さない（送った後に rescan）*/
        if (v.d.text) {
            u8 fg = v.d.attr & (DA_LINK | DA_GUEST | DA_SITE) ? link_ink(bg) : v.d.color;
            txt_id(v.d.col, y, v.d.text, sel ? COL_WHITE : fg, bg);
        }
        break;
    case VK_CHAT: draw_chat(&v.c, y, sel ? COL_WHITE : COL_BLACK, bg); break;
    case VK_HEAD: draw_head(&v, y, bg); break;
    case VK_META: case VK_DATE: draw_meta(&v, y, bg); break;
    default: break;
    }
    g_gpage = 0;
}

/* 見えている 11 行を描く。ページを開いたときは 1 行ずつ現れる（SPACE で待たずに） */
static void draw_rows(u8 slow)
{
    u8 i, w;
    for (i = 0; i < ROWS; i++) {
        draw_row(i, (u16)(g_view.top + i));
        if (!slow) continue;
        for (w = 0; w < LOAD_FRAMES; w++) {
            vdp_wait_vsync();
            input_update();
            if (input_pressed() & BTN_OK) slow = 0;
        }
    }
}

static u8 is_page(void) { return (u8)(g_view.src == VS_DOC && doc_byte(g_view.doc, DH_KIND) == DK_PAGE); }

/* 見えている行を見直す: 流れる文字の行の位置が変わったら流し直す。絵を差し替える時は画像の段を描き直す */
static void rescan(u8 images_only)
{
    VRow v;
    u8 i;
    if (!images_only) g_mq[MQ_PAGE].on = 0;
    for (i = 0; i < ROWS; i++) {
        get((u16)(g_view.top + i), &v);
        if (v.kind != VK_TEXT) continue;
        if ((v.d.attr & DA_IMAGE) && images_only) {
            g_gx = v.d.col; g_gy = ROW_Y(1 + i); anim_image(v.d.arg, (u8)v.d.text);
            g_ring_dirty |= (u16)(1u << i);
        }
        if ((v.d.attr & DA_MARQUEE) && !images_only) marquee_at(&v, ROW_Y(1 + i));
    }
}

static void frame(void)
{
    u16 addr = g_view.src == VS_LOG ? T_VIEW_LOG : g_view.src == VS_BOARD ? T_VIEW_BBS :
               is_page() ? doc_word(g_view.doc, DH_META) : T_VIEW_MAIL;
    ui_frame(is_page() ? doc_word(g_view.doc, DH_TITLE) : g_view.src == VS_DOC ? T_MAIL_APP : T_APP_NAME, addr);
}

/* ---- 開く ---- */
static void mark_seen(u8 d) { g_save.doc_seen[d >> 3] |= (u8)(1 << (d & 7)); }

FAR(void, view_open, (void))
{
    u8 i;
    anim_stop();
    g_view.top = g_view.cur = 0;
    g_view.total = total();
    if (g_view.src == VS_LOG) {                      /* ナビ: 写す行を選んだ形で開く（SPACE で写せる。DECISIONS #69） */
        u16 k = nav_copy_row();
        if (k < g_view.total) {
            g_view.cur = k;
            g_view.top = k > ROWS / 2 ? (u16)(k - ROWS / 2) : 0;
            if (g_view.total > ROWS && g_view.top > g_view.total - ROWS) g_view.top = (u16)(g_view.total - ROWS);
        }
    }
    g_view.bg = is_page() ? doc_byte(g_view.doc, DH_BG) : COL_WHITE;
    cur_n = 1;
    if (g_view.total) g_view.cur = unit(g_view.cur, &cur_n);
    if (g_view.src == VS_DOC) mark_seen(g_view.doc);
    for (i = 0; i < g_view.n && g_view.src == VS_BOARD; i++) mark_seen(g_view.list[i]);
    if (is_page()) {
        g_view.site = doc_byte(g_view.doc, DH_GROUP);
        if (g_save.visits[g_view.site - 1] < 255) g_save.visits[g_view.site - 1]++;
        g_save.clock += (u16)(1 + doc_rows(g_view.doc) / 16);     /* 28.8k で読み込むぶん（仮） */
        bgm_play(doc_byte(g_view.doc, DH_BGM));
    } else if (g_view.src != VS_LOG) {
        g_save.clock += g_view.src == VS_BOARD ? 2 : 1;
    }
    screen_change(&scr_view);
    g_dirty = 1;
}

/* ---- メモ帳へ写す ---- */
static void copy(const VRow *v)
{
    u8 i, free = 0xFF, stream = v->kind == VK_CHAT ? 1 : 2, a = v->kind == VK_CHAT ? g_view.doc : v->doc;
    for (i = 0; i < MEMO_MAX; i++) {
        MemoRef *m = &g_save.memo[i];
        if (!m->stream) { if (free == 0xFF) free = i; continue; }
        if (m->stream == stream && m->night == a && m->line == v->row) { popup_msg(T_VIEW_DUP); return; }
    }
    if (free == 0xFF) { popup_msg(T_VIEW_FULL); return; }
    g_save.memo[free].stream = stream;
    g_save.memo[free].night = a;
    g_save.memo[free].line = v->row;
    popup_msg(T_VIEW_COPIED);
}

static void follow(const VRow *v)
{
    u8 d;
    if (v->d.attr & DA_GUEST) {                          /* ゲストブック: 閉じたらこのページへ戻る */
        g_view.ret = g_view.doc;
        g_view.back = VB_PAGE;
        g_view.src = VS_BOARD;
        g_view.n = doc_list(DK_POST, v->d.arg, g_view.list, VIEW_LIST_MAX);
        bgm_play(0);
        view_open();
        return;
    }
    if ((v->d.attr & DA_SITE) && !(g_save.sites & (1 << (v->d.arg - 1)))) { popup_msg(T_VIEW_NOSITE); return; }
    d = doc_page(v->d.attr & DA_SITE ? v->d.arg : g_view.site, v->d.attr & DA_SITE ? 0 : v->d.arg);
    if (d == DOC_NONE) { psg_beep(0x300, 3); return; }
    g_view.doc = d;
    view_open();
}

static u16 help(void) { return g_view.src == VS_DOC && !is_page() ? T_VIEW_HELP_MAIL : T_VIEW_HELP; }

/* 録音を再生する（何度でも）。鳴っている間は下端に音量の棒。音の説明は、設定が入のときだけ出す */
static void listen(const VRow *v)
{
    VRow c;
    ui_status(T_VIEW_PLAYING);
    g_pcm_meter = (u8)(ROW_Y(12) + 5);
    pcm_play(v->d.arg);
    g_pcm_meter = 0;
    vdp_wait_cmd();
    ui_status(help());
    get((u16)(g_view.cur + 1), &c);
    if (c.kind == VK_TEXT && (c.d.attr & DA_SOUND) && !c.d.arg && (g_save.settings & SET_CAPTION))
        popup_msg(c.d.text);
}

static void press(void)
{
    VRow v;
    get(g_view.cur, &v);
    if (v.kind == VK_TEXT && (v.d.attr & DA_SOUND)) { if (v.d.arg) listen(&v); return; }
    if (v.kind == VK_TEXT && (v.d.attr & (DA_LINK | DA_GUEST | DA_SITE))) { follow(&v); return; }
    if (v.kind != VK_TEXT && v.kind != VK_CHAT) return;
    if (v.kind == VK_TEXT && !v.d.text) return;
    if (!(g_save.opened & (1 << OPEN_MEMO))) return;
    g_popup[0] = T_VIEW_COPY;
    g_popup[1] = T_YES;
    g_popup[2] = T_NO;
    if (popup_run(2) == 1) copy(&v);
}

/* 見えている行だけ描き直す */
static void paint(u16 k, u8 n)
{
    for (; n; n--, k++) if (k >= g_view.top && k < g_view.top + ROWS) draw_row((u8)(k - g_view.top), k);
}

/* 1 行滑らかに送って、新しく出る行だけ描く（ring.c） */
static void scroll(u8 down)
{
    if (g_mq[MQ_PAGE].on)                            /* 流れる文字の行は、表でいまの形を輪へ写す */
        g_ring_dirty |= (u16)(1u << ((g_mq[MQ_PAGE].dy - ROW_Y(1)) / ROW_H));
    g_view.top = (u16)(down ? g_view.top + 1 : g_view.top - 1);
    g_ringq_y0 = ROW_Y(1);                           /* 本文の 11 行を縦スクロールで滑らかに送る */
    g_ringq_rows = ROWS;
    slot_y = ring_begin(down, g_view.bg);
    if (down) draw_row(ROWS - 1, (u16)(g_view.top + ROWS - 1));   /* ★字を描き終えてから表示を切り替える */
    else draw_row(0, g_view.top);
    slot_y = 0;
    ptr_hide(1);                                     /* 送っている間はポインタを隠す（本文の中にあるので、切れて見える）。 */
    ptr_tick();                                      /* ↑↓を離したら戻す（view_update） */
    ptr_off = 1;
    ring_end(down);
    if (is_page()) rescan(0);
}

/* カーソルを 1 発言動かす。発言の全部が見えるまで、1 行ずつ滑らかに送る */
static void move(u8 down)
{
    u16 old = g_view.cur;
    u8 on = cur_n, n;
    if (down) {
        if (g_view.cur + cur_n >= g_view.total) return;
        g_view.cur = unit((u16)(g_view.cur + cur_n), &n);
    } else {
        if (!g_view.cur) return;
        g_view.cur = unit((u16)(g_view.cur - 1), &n);
    }
    cur_n = n;
    paint(old, on);                                  /* 前の発言の色を戻す */
    paint(g_view.cur, cur_n);                        /* 見えている所だけ先に */
    while (g_view.cur < g_view.top) scroll(0);
    while (g_view.cur + cur_n > g_view.top + ROWS && g_view.cur > g_view.top) scroll(1);
}

static void back(void)
{
    static const Screen * const to[5] = { &scr_browser, &scr_mail, 0, &scr_web, &scr_pastlog };
    if (is_page()) bgm_play(0);
    anim_stop();
    if (g_view.back == VB_PAGE) {
        g_view.src = VS_DOC;
        g_view.doc = g_view.ret;
        g_view.back = VB_WEB;
        view_open();
        return;
    }
    screen_change(to[g_view.back]);
}

FAR(void, view_update, (void))
{
    u8 p = input_pressed(), h = input_held() & (BTN_UP | BTN_DOWN), go = p & (BTN_UP | BTN_DOWN);
    if (is_page() && anim_tick()) rescan(1);
    if (!h) {                                        /* ↑↓: 押したら 1 行、押し続けたら少し待ってから続けて動かす */
        hold_frames = 0;
        if (ptr_off) { ptr_off = 0; ptr_hide(0); }
    }
    else if (hold_frames < HOLD_DELAY) hold_frames++;
    else go = h;
    if (go & BTN_DOWN) move(1);
    else if (go & BTN_UP) move(0);
    if (p & BTN_OK) { ui_click(); press(); }
    if (p & BTN_CANCEL) back();
    if (input_digit() == 1 && g_view.src == VS_DOC && !is_page()) {
        g_view.hdr ^= 1;
        g_view.total = total();
        g_view.top = g_view.cur = 0;
        cur_n = 1;
        if (g_view.total) g_view.cur = unit(0, &cur_n);
        draw_rows(0);
    }
}

FAR(void, view_draw, (void))
{
    ui_clear(g_view.bg);
    frame();
    ui_status(is_page() ? T_VIEW_LOADING : help());
    draw_rows(is_page());
    if (!is_page()) return;
    ui_status(T_VIEW_HELP);
    if (doc_word(g_view.doc, DH_STATUS)) {             /* ステータスバーに文を流すページ */
        Marquee *m = &g_mq[MQ_STATUS];
        m->text = doc_word(g_view.doc, DH_STATUS);
        m->dy = ROW_Y(12);
        m->fg = COL_WHITE;
        m->bg = COL_DGRAY;
        anim_start(MQ_STATUS);
    }
}

SCREEN(scr_view, 0, view_update, view_draw, 0)
