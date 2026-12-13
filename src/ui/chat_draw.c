/* SPDX-License-Identifier: MIT */
/* chat_draw.c — チャット画面の描画（仕様 §8.1）。CGI チャットの再現: 上から題字、部屋の名前、発言欄とボタン、
 * 入室者、ログ（新しい発言が上）、状態。1 行は「名前＞本文」と右端の時刻。名前は人物ごとの色。
 * ログを読み進める（↑↓）ときは、ログの範囲だけを縦スクロール（R#23）で 2 ドットずつ滑らかに送る（ring.c） */
#include "chat.h"
#include "common.h"
#include "ring.h"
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
        /* ホストを出す行は「入室」と短くして、ホストを全部入れる（前は「さんが入室しました」の後ろで、ホストの .example が
         * 欄の端で切れていた。DECISIONS #75） */
        cx = txt_id(cx, y, r->kind == LR_LEAVE ? T_CHAT_LEAVE : (r->text & ENTER_HOST) ? T_CHAT_ENTER_HOST : T_CHAT_ENTER, COL_DGRAY, CHAT_BG);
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

/* older: 古い方へ（中身が上へ動き、下に 1 行出る）。そうでなければ新しい方へ（中身が下へ、上に 1 行）。
 * ログの範囲だけを縦スクロールで滑らかに送る（ring.c） */
void chat_scroll(u8 older)
{
    const LogRow *r = display_row((u8)(older ? g_view_off + LOG_ROWS - 1 : g_view_off));
    u8 slot;
    g_ringq_y0 = ROW_Y(LOG_ROW0);
    g_ringq_rows = LOG_ROWS;
    slot = ring_begin(older, CHAT_BG);
    g_gpage = 1;                                     /* ★字を描き終えてから表示を切り替える（ring_end） */
    if (r) row_body(r, slot);
    g_gpage = 0;
    ring_end(older);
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
