/* SPDX-License-Identifier: MIT */
/* nav.c — ナビゲーションモード（隠しコンフィグ。DECISIONS #66）。最短クリア（真犯人逮捕＋シオンが助かる）の道筋
 * （data/nav/route.csv → src/data/route.h。make route が探す）から、まだ済んでいない最初の一歩を目標にして、
 * いまの画面で次に押す所を桃色のポインタ（sys/pointer.c の nav_to）で指す。
 *
 * 済んだかは、セーブの中身から見る（セーブの形は変えない）: 発言 = その夜のその選択肢を選んだ（g_save.chosen）/
 * 依頼 = 頼んだ（g_save.asked）/ 写す = その手がかりの行がメモ帳にある / 伝える = 最後の一歩。
 * 道から外れた（その選択肢が過ぎた・その依頼がもうできない）一歩は飛ばす。毎フレーム screen.c から呼ばれる */
#include "nav.h"
#include "../far.h"
#include "../ram.h"
#include "../config.h"
#include "../core/save.h"
#include "../core/scn_vm.h"
#include "../core/request.h"
#include "../core/scn_ops.h"
#include "../core/ending.h"
#include "../data/route.h"
#include "../data/screens.h"
#include "../data/text_ids.h"
#include "../data/scn_ids.h"
#include "../sys/pointer.h"
#include "view.h"
#include "chat.h"

#define G_NONE    0
#define G_CHAT    1             /* チャットで時間を進める（リロード） */
#define G_CHOOSE  2             /* 発言を選ぶ（a = 選ぶ番号） */
#define G_MAILASK 3             /* メールで頼む（a = 依頼の種類, b = 相手） */
#define G_COPY    4             /* 過去ログの行をメモ帳へ写す（a = 夜, b = 手がかり） */
#define G_TELL    5             /* 推理を伝える（a = 託す相手） */
#define G_HANGUP  6             /* 回線を切って次の夜へ（その夜の出来事は全部過ぎ、次の一歩は先の夜） */

static const u8 route[ROUTE_STEPS * 6] = { ROUTE_DATA };
static const u16 npc_names[NPC_COUNT] = { NPC_NAME_IDS };
static u8 g_a, g_b;
static u8 cache_night, cache_clue;   /* 過去ログで、写す手がかりの行を探した結果 */
static u16 cache_row;

u8 memo_clue_at(u8 i);               /* ui/memo.c（FAR）: メモ帳の i 番の欄の手がかり（空き・無しは 0xFE） */
u8 memo_row_at(u8 k);                /* ui/memo.c（FAR）: k 件目の欄が始まる行（0 = 上に隠れている / 0xFF = 下にはみ出す） */
u16 log_find_clue_far(u16 night, u16 clue);   /* core/replay.c（FAR） */

static u8 chosen(u8 night, u8 no)
{
    u8 v = g_save.chosen[night - 1][no >> 1];
    return (u8)((no & 1) ? v >> 4 : v & 15);
}

static u8 memo_has(u8 clue)
{
    u8 i;
    for (i = 0; i < MEMO_MAX; i++) if (g_save.memo[i].stream && memo_clue_at(i) == clue) return 1;
    return 0;
}

/* 次の一歩が先の夜にあるとき。その夜の台本の出来事を全部過ぎていれば、回線を切る（部屋が空になってから
 * 夜の終わりの時刻までリロードしても、何も起きない。夜の途中で頼んだ依頼の報告は、次の夜に届く）。最終夜は切らない */
static u8 later(u8 night)
{
    if (night < NIGHT_COUNT && g_vm.night == night && g_vm.pos >= g_vm.nblocks && !g_vm.choice) return G_HANGUP;
    return G_CHAT;
}

/* 道筋の、まだ済んでいない最初の一歩から目標を決める（重い: メモ帳の手がかりは過去ログを読み直して調べる） */
static u8 goal_now(void)
{
    const u8 *s = route;
    u8 i, night = g_save.night;
    if (!(g_save.settings & SET_NAV) || !night) return G_NONE;
    for (i = 0; i < ROUTE_STEPS; i++, s += 6) {
        if (s[0] == NAV_CHOOSE) {
            if (s[1] < night || chosen(s[1], s[2])) continue;            /* 過ぎた夜・選んだ */
            if (s[1] > night) return later(night);
            if (g_vm.night == night && g_vm.choices > s[2] && !(g_vm.choice && g_vm.choice_no == s[2])) continue;   /* 選ばずに過ぎた */
            if (g_vm.night == night && g_vm.choice && g_vm.choice_no == s[2]) { g_a = s[3]; return G_CHOOSE; }
            return G_CHAT;
        }
        if (s[0] == NAV_ASK) {
            if (g_save.asked[s[2]] & (1 << (s[3] - 1))) continue;          /* 頼んだ */
            if (s[1] > night) return later(night);
            if (s[1] == night && g_save.clock < (u16)(s[4] | (s[5] << 8))) return G_CHAT;   /* 道筋の時刻を過ぎてから（早いと断られる） */
            if (req_avail(s[2], s[3])) { g_a = s[2]; g_b = s[3]; return G_MAILASK; }
            if (s[1] < night) continue;                                    /* もう頼めない */
            return G_CHAT;
        }
        if (s[0] == NAV_COPY) {
            if (night < s[1]) return later(night);
            if (memo_has(s[3])) continue;
            g_a = s[2]; g_b = s[3];
            return G_COPY;
        }
        if (s[0] == NAV_TELL) {
            if (night < s[1]) return later(night);
            if (!(g_save.opened & (1 << OPEN_VERDICT))) return G_CHAT;
            g_a = s[2];
            return G_TELL;
        }
    }
    return G_NONE;
}

/* 決め直すのは 16 フレームに 1 回。ただし画面・時計・選択肢が変わったときはすぐ（リロードで出た選択肢を、古い目標の
 * まま「リロード」と指して逃させないため。自動操縦の試験で第 3 夜の選択肢を逃した） */
static u8 last_goal, goal_age;
static const void *goal_scr;
static u16 goal_clock, goal_choice;
static u8 goal(void)
{
    if (goal_scr != g_screen_cur || goal_clock != g_save.clock || goal_choice != g_vm.choice || !goal_age--) {
        last_goal = goal_now();
        goal_age = 15;
        goal_scr = g_screen_cur;
        goal_clock = g_save.clock;
        goal_choice = g_vm.choice;
    }
    return last_goal;
}

/* ---- 画面ごとの指す所（各画面の並び方に合わせる。変えたらここも） ---- */
#define STATUS_Y (ROW_Y(12) + 9)
static void at(u16 x, u8 y) { nav_to(x, y); }
static void back(void) { at(440, STATUS_Y); }                     /* 状態の行の右（「ESC：戻る」のあたり） */
static void list_row(u8 i) { at(120, (u8)(ROW_Y(1 + i) + 9)); }  /* lists.c の一覧 */
static void icon(u8 i) { at((u16)(16 + (i / 3) * 96 + 52), (u8)(8 + (i % 3) * 56 + 14)); }   /* desktop.c の slot_x / slot_y */
static void chat_btn(u8 col, u8 wid) { at((u16)col * 8 + (u16)wid * 4, (u8)(ROW_Y(2) + 9)); }   /* chat_draw.c のボタン */
#define BTN_SAY_AT    25, 5
#define BTN_RELOAD_AT 38, 10
#define BTN_LEAVE_AT  49, 6
#define BTN_ASK_AT    31, 6

/* 過去ログの夜 night で、手がかり clue の行（見つからなければ 0xFFFF）。夜と手がかりごとに 1 度だけ探す */
static u16 clue_row(u8 night, u8 clue)
{
    if (cache_night == night && cache_clue == clue) return cache_row;
    cache_night = night; cache_clue = clue;
    cache_row = log_find_clue_far(night, clue);
    return cache_row;
}

/* 一覧の中の k 行目を指す。見えていなければ、送る向きの端の行の右端を指す（その行を選べ、と読めないように。
 * 自動操縦の試験で、端の行を写し続けた） */
#define SCROLL_X 480
static void view_row(u16 k, u16 top, u8 rows, u8 pitch, u8 off)
{
    if (k < top) { at(SCROLL_X, (u8)(ROW_Y(1) + off + 9)); return; }
    if (k >= top + rows) { at(SCROLL_X, (u8)(ROW_Y(1 + (rows - 1) * pitch) + off + 9)); return; }
    at(120, (u8)(ROW_Y(1 + (k - top) * pitch) + off + 9));
}

static void on_view(u8 g)
{
    u16 k;
    if (g != G_COPY || g_view.src != VS_LOG || g_view.doc != g_a) { back(); return; }
    k = clue_row(g_a, g_b);
    if (k == 0xFFFF) { back(); return; }
    view_row(k, g_view.top, 11, 1, 0);
}

static void on_memo(void)
{
    u8 i, k = 0, want = 0xFE, j;
    const u8 *s = route;
    if (!g_vpick) { back(); return; }
    for (j = 0; j < ROUTE_STEPS && want == 0xFE; j++, s += 6) {    /* まだ添えていない、写した証拠 */
        if (s[0] != NAV_COPY) continue;
        want = s[3];
        for (i = 0; i < 3; i++) if (i != g_vpick - 1 && g_vev[i] && memo_clue_at((u8)(g_vev[i] - 1)) == want) want = 0xFE;
    }
    for (i = 0; i < MEMO_MAX; i++) {
        if (!g_save.memo[i].stream) continue;
        if (memo_clue_at(i) == want) {                     /* 欄の高さは発言の行の数で変わる（memo.c の row_of） */
            u8 r = memo_row_at(k);
            if (!r) at(SCROLL_X, (u8)(ROW_Y(1) + 9));
            else if (r == 0xFF) at(SCROLL_X, (u8)(ROW_Y(11) + 9));
            else at(120, (u8)(ROW_Y(r + 1) + 9));
            return;
        }
        k++;
    }
    back();
}

static void on_verdict(void)
{
    static const u8 want[4] = { NPC_MARON, NPC_HARU, V_ACCIDENT, NPC_HARU };
    static const u8 cnt[4] = { N_V1, N_V2, N_V3, N_V4 };
    u8 r, i, c, ok;
    for (r = 0; r < 4; r++) if (g_save.counters[cnt[r]] != want[r]) { at(24 * 8 + 24, (u8)(ROW_Y(2 + r) + 9)); return; }
    for (r = 0; r < 3; r++) {                                   /* 証拠: 道筋の 3 つの手がかりが、重ならずに */
        const u8 *s = route;
        ok = 0;
        if (g_vev[r]) {
            c = memo_clue_at((u8)(g_vev[r] - 1));
            for (i = 0; i < ROUTE_STEPS; i++, s += 6) if (s[0] == NAV_COPY && s[3] == c) ok = 1;
            for (i = 0; i < r; i++) if (g_vev[i] && memo_clue_at((u8)(g_vev[i] - 1)) == c) ok = 0;
        }
        if (!ok) { at(24 * 8 + 24, (u8)(ROW_Y(6 + r) + 9)); return; }
    }
    if (g_save.counters[N_VTO] != g_a) { at(24 * 8 + 24, (u8)(ROW_Y(9) + 9)); return; }
    at(200, (u8)(ROW_Y(10) + 9));
}

FAR(void, nav_screen, (void))
{
    const Screen *s = g_screen_cur;
    u8 g;
    if (g_screen_next) return;                       /* 画面が変わる途中（次の画面で決める。前の画面の「戻る」を一瞬指さない） */
    g = goal();
    if (g == G_NONE) { nav_off(); return; }
    if (s == &scr_night) at(28 * 8, (u8)(ROW_Y(4) + 9));
    else if (s == &scr_dialer) at(27 * 8 + 40, (u8)(ROW_Y(7) + 9));
    else if (s == &scr_desk) icon(g == G_MAILASK ? 1 : g == G_HANGUP ? 4 : 0);   /* 4 = 回線を切る（desktop.c の DIAL） */
    else if (s == &scr_browser) { if (g == G_MAILASK || g == G_HANGUP) back(); else list_row(g == G_COPY ? 2 : 0); }
    else if (s == &scr_chat) {
        if (g == G_CHOOSE && g_chat_can_say) chat_btn(BTN_SAY_AT);
        else if (g == G_MAILASK || g == G_COPY || g == G_HANGUP) chat_btn(BTN_LEAVE_AT);
        else if (g == G_TELL) chat_btn(BTN_ASK_AT);
        else chat_btn(BTN_RELOAD_AT);
    }
    else if (s == &scr_mail) { if (g == G_MAILASK) at(16, STATUS_Y); else back(); }
    else if (s == &scr_pastlog) { if (g == G_COPY) list_row((u8)(g_a - 1)); else back(); }
    else if (s == &scr_view) on_view(g);
    else if (s == &scr_memo) on_memo();
    else if (s == &scr_verdict) on_verdict();
    else if (s == &scr_title || s == &scr_config || s == &scr_name || s == &scr_ending || s == &scr_juke || s == &scr_diag) nav_off();
    else back();
}

/* 選ぶ所が並んだ画面で、ナビの指す所の番号（机のアイコン・チャットのボタン・ブラウザの一覧。無ければ 0xFF） */
static u8 pick(u8 g)
{
    const Screen *s = g_screen_cur;
    if (s == &scr_desk) return g == G_MAILASK ? 1 : g == G_HANGUP ? 4 : 0;
    if (s == &scr_chat) return g == G_CHOOSE && g_chat_can_say ? BTN_SAY : g == G_MAILASK || g == G_COPY || g == G_HANGUP ? BTN_LEAVE :
                               g == G_TELL ? BTN_ASK : BTN_RELOAD;
    if (s == &scr_browser && g != G_MAILASK && g != G_HANGUP) return g == G_COPY ? 2 : 0;
    if (s == &scr_pastlog && g == G_COPY) return (u8)(g_a - 1);
    return 0xFF;
}

/* 選択（白いポインタ）を、ナビの指す所へ動かす。指す所が変わったときだけ（その後はプレイヤーが自由に動かせる）。
 * これで SPACE だけでナビのとおりに進める。前は桃色のポインタが別の所を指しても選択は動かず、どのキーを押すかが
 * 分からなかった（第 11 夜に初めて HatoBin を指したところで止まった。DECISIONS #69） */
static const void *follow_scr;
static u8 follow_last;
FAR(u8, nav_follow, (u8 cur))
{
    u8 g, w;
    if (!(g_save.settings & SET_NAV) || g_screen_next) return cur;
    g = goal();
    w = g == G_NONE ? 0xFF : pick(g);
    if (follow_scr != g_screen_cur) { follow_scr = g_screen_cur; follow_last = 0xFE; }
    if (w == follow_last) return cur;
    follow_last = w;
    return w == 0xFF ? cur : w;
}

/* 過去ログを開くとき: ナビがその夜の行を写させたいなら、その行（無ければ 0xFFFF） */
FAR(u16, nav_copy_row, (void))
{
    if (!(g_save.settings & SET_NAV) || goal_now() != G_COPY || g_view.src != VS_LOG || g_view.doc != g_a) return 0xFFFF;
    return clue_row(g_a, g_b);
}

/* ポップアップの中で指す項目の本文 id（0 = 指さない。0xFFFF = 「SPACE：OK」） */
FAR(u16, nav_popup, (u16 title))
{
    u8 g = goal_now();
    if (g == G_NONE) return 0;
    if (title == T_CHAT_LATE) return T_CHAT_HANGUP;
    if (title == T_CHAT_CHOOSE) return g == G_CHOOSE ? vm_choice_text(g_a) : T_CHAT_CANCEL;
    if (title == T_ASK_WHO && g == G_MAILASK) return npc_names[g_b - 1];
    if (title == T_ASK_WHAT && g == G_MAILASK) return req_label(g_a);
    if (title == T_VIEW_COPY) return g == G_COPY ? T_YES : T_NO;
    if (title == T_VD_SURE) return T_YES;
    if (title == T_DISC_ASK) return g == G_HANGUP ? T_YES : T_NO;
    return 0xFFFF;
}
