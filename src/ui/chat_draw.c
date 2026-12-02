/* SPDX-License-Identifier: MIT */
/* chat_draw.c — チャット画面の描画（仕様 §8.1）。CGI チャットの再現: 上から題字、部屋の名前、発言欄とボタン、
 * 入室者、ログ（新しい発言が上）、状態。1 行は「名前＞本文」と右端の時刻。名前は人物ごとの色。
 * ログを読み進める（↑↓）ときは、ログの範囲だけをページ 1 の「輪」で見せ、縦スクロール（R#23）で 2 ドットずつ滑らかに送る。
 * 輪: ページ 1 の 256 行を、ログの 8 行ぶんの窓が回る輪として使う（窓の上端は 16 の倍数）。送るときは、窓のすぐ外に
 * 新しい行を描き、R#23 を 16 ドット動かす。その間に表（ページ 0）を VDP の写しで送り終えた形にしておき、最後に
 * 表示をページ 0 に戻す。輪はページ 1 のほかの使い道（選択の箱の退避など）が書いたら作り直す（g_ring_ok） */
#include "chat.h"
#include "common.h"
#include "../ram.h"
#include "../config.h"
#include "../data/text_ids.h"
#include "../data/scn_ids.h"
#include "../data/pcm_data.h"
#include "../core/scn_vm.h"
#include "../core/scn_ops.h"
#include "../core/rng.h"
#include "../sys/vdp.h"
#include "../sys/text.h"
#include "../sys/input.h"
#include "../sys/pcm.h"
#include "../sys/pointer.h"

#define TIME_COL 58
static const u16 npc_names[NPC_COUNT] = { NPC_NAME_IDS };
static const u8 npc_colors[NPC_COUNT] = { NPC_COLORS };

static const u16 npc_hosts[NPC_COUNT] = { NPC_HOST_IDS };
static const char *npc_host(u8 npc) { return txt_ptr(npc_hosts[(npc ? npc : 1) - 1]); }

static u8 name_color(u8 spk) { return spk == SPK_PLAYER ? COL_NAVY : npc_colors[spk - 1]; }

/* 名前を描いて次の桁を返す（y < 0 相当の「描かずに幅だけ」は draw = 0） */
static u8 name_at(u8 cx, u8 y, u8 spk, u8 draw)
{
    const char *s = spk == SPK_PLAYER ? g_save.handle : txt_ptr(npc_names[spk - 1]);
    return draw ? txt_draw(cx, y, s, name_color(spk), CHAT_BG) : (u8)(cx + txt_width(s));
}

static void row_body(const LogRow *r, u8 y)
{
    u8 cx;
    switch (r->kind) {
    case LR_SAY:
    case LR_WHISPER:                                 /* ささやき: 自分にしか見えない（紫で「≫」） */
        cx = name_at(1, y, r->spk, 1);
        cx = txt_id(cx, y, r->kind == LR_SAY ? T_CHAT_ARROW : T_CHAT_WHISPER, r->kind == LR_SAY ? COL_GRAY : COL_PURPLE, CHAT_BG);
        txt_id(cx, y, r->text, r->kind == LR_SAY ? COL_BLACK : COL_PURPLE, CHAT_BG);
        break;
    case LR_CONT:
        txt_id((u8)(name_at(1, y, r->spk, 0) + 2), y, r->text, COL_BLACK, CHAT_BG);
        return;
    case LR_SYS:
        cx = txt_id(1, y, T_CHAT_STAR, COL_GRAY, CHAT_BG);
        txt_id(cx, y, r->text, COL_DGRAY, CHAT_BG);
        break;
    case LR_ASK:                                     /* 自分の依頼・突きつけ: 03h は相手の名前 */
    case LR_ASKW:
        cx = name_at(1, y, SPK_PLAYER, 1);
        cx = txt_id(cx, y, r->kind == LR_ASK ? T_CHAT_ARROW : T_CHAT_WHISPER, r->kind == LR_ASK ? COL_GRAY : COL_PURPLE, CHAT_BG);
        g_txt_target = r->spk;
        txt_id(cx, y, r->text, r->kind == LR_ASK ? COL_BLACK : COL_PURPLE, CHAT_BG);
        break;
    default:
        cx = txt_id(1, y, T_CHAT_STAR, COL_GRAY, CHAT_BG);
        cx = name_at(cx, y, r->spk, 1);
        cx = txt_id(cx, y, r->kind == LR_ENTER ? T_CHAT_ENTER : T_CHAT_LEAVE, COL_DGRAY, CHAT_BG);
        if (r->kind == LR_ENTER && (r->text & ENTER_HOST)) {   /* 管理人がホストを出す設定にした夜から（なりすましは実際の人） */
            g_txt_maxcol = TIME_COL - 1;
            txt_draw((u8)(cx + 1), y, npc_host((u8)r->text), COL_GRAY, CHAT_BG);
            g_txt_maxcol = 0;
        }
    }
    ui_clock(TIME_COL, y, r->time, COL_GRAY, CHAT_BG);
}

/* 上から k 番目に出す行。発言は新しいものが上、1 つの発言の中は 1 行目が上（64 行まで歩く） */
static const LogRow *display_row(u8 k)
{
    s16 i = (s16)g_vm.log_n - 1;
    while (i >= 0) {
        s16 s = i;
        u8 len;
        while (s > 0 && g_log[s].kind == LR_CONT) s--;
        len = (u8)(i - s + 1);
        if (k < len) return &g_log[s + k];
        k -= len;
        i = s - 1;
    }
    return 0;
}

static void draw_row_at(u8 row, const LogRow *r)
{
    u8 y = ROW_Y(row);
    vdp_fill(0, y, SCREEN_W, ROW_H, CHAT_BG);
    if (r) row_body(r, y);
}

void chat_draw_log(void)
{
    u8 i;
    g_ring_ok = 0;
    for (i = 0; i < LOG_ROWS; i++) draw_row_at((u8)(LOG_ROW0 + i), display_row((u8)(g_view_off + i)));
}

/* 読み直しの間（ページが白くなって描き直されるまで）。当時の回線と描画の待ちの感じ */
#define BLANK_FRAMES 8

void chat_blank_log(void)
{
    u8 w;
    vdp_fill(0, ROW_Y(LOG_ROW0), SCREEN_W, ROW_H * LOG_ROWS, CHAT_BG);
    for (w = 0; w < BLANK_FRAMES; w++) vdp_wait_vsync();
}

#define LOG_Y0  ROW_Y(LOG_ROW0)
#define LOG_Y1  ROW_Y(LOG_ROW0 + LOG_ROWS)
#define LOG_H   (ROW_H * LOG_ROWS)
#define SCROLL_STEP 2           /* 1 フレームに動くドット（16 / 2 = 8 フレームで 1 行。表を写し終えるのとほぼ同じ） */

/* ページ 1 の行 y の VDP の番地。★`VDP_PAGE1 + y`（y は u8）と書くと、SDCC 4.x は上位バイトを 0 と決めつけて
 * `ld l,a / inc h` にし、H に残っていた値で範囲外の行を指した（塗りが黙って消えた）。上位バイトを決め打ちにする */
static u16 p1(u8 y)
{
    u16 v = y;
    v |= VDP_PAGE1;
    return v;
}

/* 表へ写す帯の順番待ち（送りを動かしながら、VDP が空くたびに 1 本ずつ渡す。待つと動きが止まるため） */
static u8 q_sy[4], q_dy[4], q_h[4], q_n, q_i;

/* 輪の行 rl から h 行を、表の行 dy へ写す帯を並べる（輪の 255 行目を越えるところで 2 つに分ける） */
static void ring_to_front(u8 rl, u8 dy, u8 h)
{
    u16 first = (u16)(256 - rl);
    if (h > first) {
        q_sy[q_n] = rl; q_dy[q_n] = dy; q_h[q_n++] = (u8)first;
        dy = (u8)(dy + first); h = (u8)(h - first); rl = 0;
    }
    q_sy[q_n] = rl; q_dy[q_n] = dy; q_h[q_n++] = h;
}

static void q_pump(void)
{
    if (q_i < q_n && !vdp_busy()) { vdp_copy(p1(q_sy[q_i]), q_dy[q_i], q_h[q_i]); q_i++; }
}

/* older: 古い方へ（中身が上へ動き、下に 1 行出る）。そうでなければ新しい方へ（中身が下へ、上に 1 行） */
void chat_scroll(u8 older)
{
    const LogRow *r = display_row((u8)(older ? g_view_off + LOG_ROWS - 1 : g_view_off));
    u8 top, slot, k;
    if (!g_ring_ok) {                                /* 表のログを輪の 64〜191 行へ（窓の上端を 16 の倍数にする） */
        vdp_copy(LOG_Y0, VDP_PAGE1 + 64, LOG_H);
        g_ring_b = (u8)(64 - LOG_Y0);
        g_ring_ok = 1;
    }
    top = (u8)(LOG_Y0 + g_ring_b);
    slot = older ? (u8)(top + LOG_H) : (u8)(top - ROW_H);
    vdp_fill(0, p1(slot), SCREEN_W, ROW_H, CHAT_BG);   /* 新しい行を、窓のすぐ外に描く（まだ見えない） */
    vdp_wait_cmd();
    g_gpage = 1;
    if (r) row_body(r, slot);
    g_gpage = 0;
    /* ★字を描き終えてから表示を切り替える。切り替えている間は CPU が長く割り込みを止めないこと（境目がずれる）。
     *   この後は VDP の写しと待つだけ */
    q_n = q_i = 0;
    ring_to_front(slot, older ? LOG_Y1 - ROW_H : LOG_Y0, ROW_H);
    if (older) ring_to_front((u8)(top + ROW_H), LOG_Y0, LOG_H - ROW_H);
    else ring_to_front(top, LOG_Y0 + ROW_H, LOG_H - ROW_H);
    /* ★表示を切り替えている間、VDP に触るのは VBLANK の直後だけにする。VDP を読む・書く間は割り込みを止めるので
     *   （R800 は VDP の I/O ごとに待たされ、1 回で行の何分の 1 にもなる）、境目の割り込みが遅れて 1 行ずれる */
    vdp_split_on(LOG_Y0, LOG_Y1, g_ring_b);          /* ログの範囲は輪を見せる（表はこの後、裏で送る） */
    for (k = SCROLL_STEP; k <= ROW_H; k += SCROLL_STEP) {
        q_pump();
        vdp_wait_vsync();
        g_split_r23 = (u8)(older ? g_ring_b + k : g_ring_b - k);
    }
    g_ring_b = g_split_r23;
    for (;;) {                                       /* 表が送り終わってから、表示を表に戻す */
        q_pump();
        if (q_i >= q_n && !vdp_busy()) break;
        vdp_wait_vsync();
    }
    vdp_split_off();
}

void chat_draw_buttons(void)
{
    static const u8 col[BTN_COUNT] = { 25, 38, 49, 56, 31 };
    static const u8 wid[BTN_COUNT] = { 5, 10, 6, 6, 6 };
    static const u16 ids[BTN_COUNT] = { T_CHAT_BTN_SAY, T_CHAT_BTN_RELOAD, T_CHAT_BTN_LEAVE, T_CHAT_BTN_AUTO, T_CHAT_BTN_ASK };
    u8 i, y = ROW_Y(2), tell = (u8)((g_save.opened & (1 << OPEN_VERDICT)) != 0);
    for (i = 0; i < BTN_COUNT; i++) {
        u8 sel = (u8)(i == g_cursor);
        u8 bg = sel ? COL_NAVY : COL_GRAY;
        u8 fg = (i == BTN_SAY && g_chat_can_say) ? COL_YELLOW : (i == BTN_AUTO && g_chat_auto) ? COL_CYAN : COL_WHITE;
        if (!sel && fg == COL_WHITE) fg = COL_BLACK;
        vdp_fill((u16)col[i] * 8, y, (u16)wid[i] * 8, ROW_H, bg);
        txt_id((u8)(col[i] + 1), y, i == BTN_ASK && tell ? T_CHAT_BTN_TELL : ids[i], fg, bg);
        if (sel) ptr_to((u16)col[i] * 8 + (u16)wid[i] * 4, (u8)(y + 9));
    }
}

void chat_draw_field(void)
{
    vdp_fill(FIELD_COL * 8, ROW_Y(2), FIELD_COLS * 8, ROW_H, COL_WHITE);
}

void chat_draw_members(void)
{
    u8 y = ROW_Y(3), cx, k;
    vdp_fill(0, y, SCREEN_W, ROW_H, CHAT_BG);
    cx = txt_id(1, y, T_CHAT_MEMBERS, COL_DGRAY, CHAT_BG);
    cx = (u8)(name_at(cx, y, SPK_PLAYER, 1) + 1);
    for (k = 1; k <= NPC_COUNT; k++) {
        if (!(g_vm.members & (1 << (k - 1)))) continue;
        cx = (u8)(name_at(cx, y, k, 1) + 1);
    }
}

void chat_draw_all(void)
{
    ui_clear(CHAT_BG);
    ui_frame(T_APP_NAME, T_CHAT_URL);
    vdp_fill(0, ROW_Y(1), SCREEN_W, ROW_H, COL_PINK);
    ui_row_at(1, 1, T_CHAT_ROOM, COL_WHITE, COL_PINK);
    ui_row_at(2, 1, T_CHAT_SAY_LABEL, COL_BLACK, CHAT_BG);
    chat_draw_field();
    chat_draw_buttons();
    chat_draw_members();
    chat_draw_log();
    ui_netstatus();
}

/* 発言欄に 1 字ずつ打つ。打鍵は PCM の 4 種を混ぜる（0.3 秒以下なので BGM は止めない）。SPACE で残りを一気に */
void chat_type(u16 id)
{
    char buf[72], one[3];
    const char *s = txt_ptr(id);
    u8 n = 0, cx = FIELD_COL, w, fast = 0;
    while (s[n] && n < sizeof buf - 1) { buf[n] = s[n]; n++; }
    buf[n] = 0;
    s = buf;
    while (*s) {
        u8 lead = (u8)(((u8)*s >= 0x81 && (u8)*s <= 0x9F) || (u8)*s >= 0xE0);
        one[0] = *s++;
        one[1] = lead ? *s++ : 0;
        one[2] = 0;
        w = (u8)(lead ? 2 : 1);
        if (cx + w > FIELD_COL + FIELD_COLS) { chat_draw_field(); cx = FIELD_COL; }
        cx = txt_draw(cx, ROW_Y(2), one, COL_BLACK, COL_WHITE);
        if (fast) continue;
        if (one[0] != ' ') pcm_play((u8)(PCM_KEY1 + (rng_next(&g_save.rng) & 3)));
        input_update();
        if (input_pressed() & BTN_OK) fast = 1;
        vdp_wait_vsync();
        vdp_wait_vsync();
    }
}
