/* SPDX-License-Identifier: MIT */
/* chat.c — チャット画面の操作（仕様 §8.1）。リロードを押すと時計が進み、その間の発言がまとめて現れる。
 * リロードは当時の CGI チャットと同じくページ全体の読み直しで、ログの欄がいったん消え、新しい発言を含めて
 * 上から描き直される（DECISIONS #22）。発言は候補から選び、1 字ずつ打たれて送られる（送ると同時に読み直す）。
 * 黙ってリロードし続けてもよい。
 * 切断の時刻を過ぎると「そろそろ寝ないと…」。延長は 1 夜に 1 回（仕様 §3） */
#include "screen.h"
#include "common.h"
#include "chat.h"
#include "popup.h"
#include "nav.h"
#include "../far.h"
#include "../ram.h"
#include "../config.h"
#include "../data/screens.h"
#include "../data/text_ids.h"
#include "../core/scn_vm.h"
#include "../core/doc.h"
#include "../data/bgm_data.h"
#include "../core/request.h"
#include "../core/scn_ops.h"
#include "../sys/vdp.h"
#include "../sys/input.h"
#include "../sys/psg.h"
#include "../sys/pcm.h"
#include "../sys/bgmdrv.h"
#include "../sys/pointer.h"

#define SAY_MIN 1              /* 発言を打つのにかかる分 */
#define HOLD_DELAY 18          /* ↑↓ を押し続けたら、この後は続けて送る（フレーム。1 回の送りは約 11 フレーム） */
static u8 hold_frames;

static void refresh_can_say(void)
{
    u8 c = (u8)(vm_choice_n() != 0);
    if (c != g_chat_can_say) { g_chat_can_say = c; chat_draw_buttons(); }
}

static void apply_requests(void)
{
    if (g_vm.req_bgm != 0xFF) { g_vm.bgm = g_vm.req_bgm; bgm_play(g_vm.bgm); g_vm.req_bgm = 0xFF; }
    if (g_vm.req_pcm != 0xFF) { pcm_play(g_vm.req_pcm); g_vm.req_pcm = 0xFF; }
}

static void late_prompt(void);

/* 読み直しで起きたことをジングルで知らせる（重なったら、メールの着信・入室・退室の順に 1 つだけ） */
static void chime(u8 members, u8 mails)
{
    if (doc_list_tmp(DK_MAIL, 0xFF) > mails) bgm_sfx(SFX_MAIL);
    else if (g_vm.members & ~members) bgm_sfx(SFX_ENTER);
    else if (members & ~g_vm.members) bgm_sfx(SFX_LEAVE);
}

/* 時計を min 分進めて読み直す */
static void reload(u8 min)
{
    u8 members = g_vm.members, mails = doc_list_tmp(DK_MAIL, 0xFF);
    g_ui_state = UIS_BUSY;
    g_save.clock += min;
    vm_reload();
    g_view_off = 0;
    g_vm.log_new = 0;
    chat_blank_log();
    chat_draw_log();
    if (members != g_vm.members) chat_draw_members();
    apply_requests();
    chime(members, mails);
    refresh_can_say();
    ui_netstatus();
    g_chat_frames = 0;
    if (g_save.clock >= g_vm.end) late_prompt();
}

static void late_prompt(void)
{
    u8 n = 1;
    g_popup[0] = T_CHAT_LATE;
    if (!g_save.extended) { g_popup[1] = T_CHAT_EXTEND; n = 2; }
    g_popup[n] = T_CHAT_HANGUP;
    if (popup_run(n) == 1 && n == 2) {
        g_save.extended = 1;
        g_vm.end += EXTEND_MIN;
        ui_netstatus();
        return;
    }
    disconnect_run(0);
}

static void say(void)
{
    u8 n = vm_choice_n(), k;
    if (!n) { g_popup[0] = T_CHAT_NOTHING; popup_run(0); return; }
    g_popup[0] = T_CHAT_CHOOSE;
    for (k = 1; k <= n; k++) g_popup[k] = vm_choice_text(k);
    g_popup[n + 1] = T_CHAT_CANCEL;
    k = popup_run((u8)(n + 1));
    if (!k || k > n) return;
    vm_choose(k);
    g_chat_can_say = 0;
    chat_draw_buttons();
    chat_type(g_popup[k]);
    chat_draw_field();
    reload(SAY_MIN);
}

/* 頼む: 部屋にいる人から 1 人、いま頼める依頼から 1 つ。発言は全員に見える（仕様 §7.2） */
static void ask(void)
{
    u8 npc, t, w = 0;
    if (g_save.opened & (1 << OPEN_VERDICT)) { screen_change(&scr_verdict); return; }   /* 最終夜: 推理を伝える */
    npc = pick_npc(g_vm.members, T_ASK_WHO);
    if (!npc) return;
    t = pick_req(npc);
    if (t == REQ_NONE) return;
    if (g_save.opened & (1 << OPEN_WHISPER)) {            /* 第 10 夜から: みんなの前か、ささやきか */
        g_popup[0] = T_ASK_HOW; g_popup[1] = T_ASK_OPENLY; g_popup[2] = T_ASK_WHISPER;
        w = popup_run(2);
        if (!w) return;
        w--;
    }
    g_txt_target = npc;
    chat_type(req_ask(t));
    chat_draw_field();
    vm_log_ask(req_ask(t), (u16)(npc | (w ? SPK_WHISPER : 0)));
    g_req_via = w ? VIA_WHISPER : VIA_CHAT;
    req_make(t, npc);
    reload(SAY_MIN);
}

static void press(u8 b)
{
    ui_click();
    if (b == BTN_ASK) ask();
    else if (b == BTN_SAY) say();
    else if (b == BTN_RELOAD) reload(RELOAD_MIN);
    else if (b == BTN_LEAVE) screen_change(&scr_browser);
    else { g_chat_auto ^= 1; g_chat_frames = 0; chat_draw_buttons(); ui_netstatus(); }
}

/* 入った時: いまの時刻のページを読む（時計は進めない。描く前なので差し込みの演出はしない） */
FAR(void, chat_init, (void))
{
    g_cursor = BTN_RELOAD;
    g_view_off = 0;
    bgm_play(g_vm.bgm);
    vm_reload();
    apply_requests();
}

FAR(void, chat_update, (void))
{
    u8 p = input_pressed(), d = input_digit(), old = g_cursor;
    g_cursor = nav_follow(g_cursor);
    if (p & BTN_LEFT)  g_cursor = (u8)(g_cursor == BTN_SAY ? BTN_AUTO : g_cursor == BTN_ASK ? BTN_SAY : g_cursor == BTN_RELOAD ? BTN_ASK : g_cursor - 1);
    if (p & BTN_RIGHT) g_cursor = (u8)(g_cursor == BTN_SAY ? BTN_ASK : g_cursor == BTN_ASK ? BTN_RELOAD : g_cursor == BTN_AUTO ? BTN_SAY : g_cursor + 1);
    if (old != g_cursor) chat_draw_buttons();
    {                                            /* ↑↓: 押したら 1 行、押し続けたら少し待ってから続けて送る */
        u8 h = input_held() & (BTN_UP | BTN_DOWN), go = p & (BTN_UP | BTN_DOWN);
        if (!h) hold_frames = 0;
        else if (hold_frames < HOLD_DELAY) hold_frames++;
        else go = h;
        if ((go & BTN_DOWN) && g_view_off + LOG_ROWS < g_vm.log_n) { g_view_off++; chat_scroll(1); }
        else if ((go & BTN_UP) && g_view_off) { g_view_off--; chat_scroll(0); }
    }
    if (d >= 1 && d <= BTN_COUNT) { g_cursor = (u8)(d - 1); chat_draw_buttons(); press(g_cursor); return; }
    if (p & BTN_OK) { press(g_cursor); return; }
    if (p & BTN_CANCEL) { screen_change(&scr_browser); return; }
    if (g_chat_auto && ++g_chat_frames >= AUTO_RELOAD_FRAMES) reload(RELOAD_MIN);
}

FAR(void, chat_draw, (void))
{
    g_vm.log_new = 0;
    g_chat_can_say = (u8)(vm_choice_n() != 0);
    chat_draw_all();
}

SCREEN(scr_chat, chat_init, chat_update, chat_draw, 0)
