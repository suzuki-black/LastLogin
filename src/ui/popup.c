/* SPDX-License-Identifier: MIT */
/* popup.c — 選択の箱と、切断から保存までの流れ。箱の下になる本文（4〜11 行と、上下の縁の 2 ドット）は裏（ページ 1 の y 98〜）へ
 * 写しておき、閉じたら戻す（描き直すより速い）。ページ 1 の 66〜81 は行の差し込みの下書きに使うので避ける */
#include "popup.h"
#include "nav.h"
#include "../core/save.h"
#include "screen.h"
#include "common.h"
#include "savedisk.h"
#include "../far.h"
#include "../core/ending.h"
#include "../ram.h"
#include "../config.h"
#include "../data/screens.h"
#include "../data/text_ids.h"
#include "../data/pcm_data.h"
#include "../sys/vdp.h"
#include "../sys/text.h"
#include "../sys/input.h"
#include "../sys/psg.h"
#include "../sys/pcm.h"
#include "../sys/disk.h"
#include "../sys/bgmdrv.h"
#include "../core/request.h"
#include "../data/scn_ids.h"
#include "../sys/pointer.h"

#define AREA_Y   (ROW_Y(4) - 2)          /* 箱の灰色の縁は 4 行目の 2 ドット上から描くので、そこから退避する */
#define AREA_H   (ROW_H * 8 + 4)         /* 下も 7 件のときは縁が 2 ドットはみ出す */
#define BACKUP_Y (VDP_PAGE1 + 98)
#define BOX_X    48
#define BOX_W    416

static void item(u8 i, u8 sel)
{
    u8 y = ROW_Y(5 + i);
    vdp_fill(BOX_X + 8, y, BOX_W - 16, ROW_H, sel ? COL_NAVY : COL_WHITE);
    txt_num(8, y, (u32)(i + 1), sel ? COL_YELLOW : COL_GRAY, sel ? COL_NAVY : COL_WHITE);
    txt_id(10, y, g_popup[i + 1], sel ? COL_WHITE : COL_BLACK, sel ? COL_NAVY : COL_WHITE);
    if (sel) ptr_to(BOX_X + 96, (u8)(y + 9));
}

/* ナビゲーションモード: 指す項目に桃色のポインタを出す（ui/nav.c）。その項目の番号を返す（無ければ 0xFF）。
 * 選択もそこへ動かすので、SPACE だけでナビのとおりに進める（DECISIONS #69） */
static u8 nav_item(u8 n)
{
    u16 want;
    u8 i;
    nav_off();
    if (!(g_save.settings & SET_NAV)) return 0xFF;
    want = nav_popup(g_popup[0]);
    if (!want) return 0xFF;
    if (!n) { nav_to(40 * 8 + 16, (u8)(ROW_Y(5) + 9)); return 0xFF; }
    for (i = 0; i < n; i++) if (g_popup[i + 1] == want) { nav_to(BOX_X + 96, (u8)(ROW_Y(5 + i) + 9)); return i; }
    for (i = 0; i < n; i++) if (g_popup[i + 1] == T_ASK_MORE) { nav_to(BOX_X + 96, (u8)(ROW_Y(5 + i) + 9)); return i; }   /* 次の組にある */
    return 0xFF;
}

/* 題は 4 行目、選択肢は 5〜11 行目（7 件まで）。箱は 4〜11 行目の中に収める（下は退避してある） */
static u8 draw(u8 n)
{
    u8 i, rows = (u8)(n ? n + 1 : 2);
    vdp_fill(BOX_X - 4, ROW_Y(4) - 2, BOX_W + 8, ROW_H * rows + 4, COL_GRAY);
    vdp_fill(BOX_X, ROW_Y(4), BOX_W, ROW_H * rows, COL_WHITE);
    txt_id(8, ROW_Y(4), g_popup[0], COL_BLUE, COL_WHITE);
    for (i = 0; i < n; i++) item(i, (u8)(i == 0));
    if (!n) { txt_id(40, ROW_Y(5), T_POPUP_OK, COL_GRAY, COL_WHITE); ptr_to(40 * 8 + 16, (u8)(ROW_Y(5) + 9)); }
    return nav_item(n);
}

static void frame(void)
{
    vdp_wait_vsync();
    input_update();
    psg_tick();
    ptr_tick();
    g_ui_state = UIS_WAITKEY;
}

FAR(u8, popup_run, (u8 n))
{
    u8 sel = 0, p, d, tx = g_ptr_tx, ty = g_ptr_ty, hid = g_ptr_hide;
    vdp_copy(AREA_Y, BACKUP_Y, AREA_H);
    g_ring_ok = 0;                               /* ページ 1 に書いた（チャットのログの輪を作り直す） */
    p = draw(n);
    if (p < n) { item(0, 0); sel = p; item(sel, 1); }   /* ナビの指す項目を選んでおく */
    for (;;) {
        frame();
        p = input_pressed();
        d = input_digit();
        if (n && (p & (BTN_UP | BTN_DOWN))) {
            item(sel, 0);
            sel = (u8)((sel + (p & BTN_UP ? n - 1 : 1)) % n);
            item(sel, 1);
            psg_beep(0x100, 2);
        }
        if (n && d >= 1 && d <= n) { item(sel, 0); sel = (u8)(d - 1); item(sel, 1); break; }   /* 選び直してから押す */
        if (p & BTN_OK) break;
        if (p & BTN_CANCEL) { sel = 0xFF; break; }
    }
    ui_click();
    vdp_copy(BACKUP_Y, AREA_Y, AREA_H);
    g_ptr_tx = tx; g_ptr_ty = ty;                /* ポインタは箱を開く前の場所へ帰る */
    ptr_hide(hid);
    g_ui_state = UIS_BUSY;
    return (u8)(sel == 0xFF ? 0 : sel + 1);
}

FAR(void, popup_msg, (u16 id))
{
    g_popup[0] = id;
    popup_run(0);
}

static u8 ask_yes_no(u16 id)
{
    g_popup[0] = id;
    g_popup[1] = T_YES;
    g_popup[2] = T_NO;
    return (u8)(popup_run(2) == 1);
}

/* 保存。セーブのファイルが無いディスクには、聞いてから作る（前作 DECISIONS #83） */
static void save_now(void)
{
    u8 e;
    ui_status(T_DISC_SAVING);
    e = savedisk_save(0);
    if (e == DISK_NEWFILE && ask_yes_no(T_DISC_NEWFILE)) e = savedisk_save(1);
    if (e == DISK_NOFDD || e == DISK_NODISK) popup_msg(T_DISC_NODISK);
    else if (e != DISK_OK && e != DISK_NEWFILE) popup_msg(T_DISC_FAIL);
}

/* 切断の時に保存するのは「次の夜の始め」。夜の途中では保存しない（仕様 §10） */
FAR(void, disconnect_run, (u8 ask))
{
    if (ask && !ask_yes_no(T_DISC_ASK)) return;
    if (g_save.night >= NIGHT_COUNT || ending_lurk()) {   /* 最終夜: 伝えずに落ちたら、そのときの答えのまま結末へ。第 1 夜に一度も発言しなかったときも結末へ（DECISIONS #67） */
        bgm_play(0);
        pcm_play(PCM_HANGUP);
        g_ending = ending_eval();
        screen_change(&scr_ending);
        return;
    }
    bgm_play(0);
    g_chat_auto = 0;
    pcm_play(PCM_HANGUP);
    g_save.night++;
    g_save.clock = NIGHT_START_MIN;
    g_save.extended = 0;
    save_now();
    screen_change(&scr_night);
}

/* ---- 依頼と突きつけで、相手と依頼を選ぶ ---- */
static const u16 npc_names[NPC_COUNT] = { NPC_NAME_IDS };

/* 箱に収まらない数（POPUP_MAX を超える）の項目を、POPUP_MAX - 1 件ずつめくって選ぶ。最後の項目は「（ほか）」。
 * ★前は POPUP_MAX 件で打ち切っていて、ゆきうさぎに頼める依頼が 8 件を超えると「病院に問い合わせてもらう」が
 *   出ず、選べなかった（ナビゲーションモードの自動操縦の試験で見つかった）。返すのは 1..n（0 = やめた） */
static u8 pick_paged(u16 title, const u16 *labels, u8 n)
{
    u8 off = 0, k, m, per = POPUP_MAX - 1;
    for (;;) {
        if (n <= POPUP_MAX) m = n;
        else m = (u8)(n - off < per ? n - off : per);
        for (k = 0; k < m; k++) g_popup[k + 1] = labels[off + k];
        g_popup[0] = title;
        if (n > POPUP_MAX) g_popup[++m] = T_ASK_MORE;
        k = popup_run(m);
        if (!k) return 0;
        if (n > POPUP_MAX && k == m) { off = (u8)(off + per >= n ? 0 : off + per); continue; }
        return (u8)(off + k);
    }
}

FAR(u8, pick_npc, (u16 mask, u16 title))
{
    u8 ids[NPC_COUNT], n = 0, k;
    u16 labels[NPC_COUNT];
    for (k = 1; k <= NPC_COUNT; k++) {
        if (!(mask & (1 << (k - 1)))) continue;
        ids[n] = k;
        labels[n++] = npc_names[k - 1];
    }
    if (!n) { popup_msg(T_ASK_NOBODY); return 0; }
    k = pick_paged(title, labels, n);
    return k ? ids[k - 1] : 0;
}

#define REQ_LIST_MAX 32
FAR(u8, pick_req, (u8 npc))
{
    u8 ids[REQ_LIST_MAX], n = 0, t, nt = req_types();
    u16 labels[REQ_LIST_MAX];
    for (t = 0; t < nt && n < REQ_LIST_MAX; t++) {
        if (!req_avail(t, npc)) continue;
        ids[n] = t;
        labels[n++] = req_label(t);
    }
    if (!n) { popup_msg(T_ASK_NONE); return REQ_NONE; }
    t = pick_paged(T_ASK_WHAT, labels, n);
    return t ? ids[t - 1] : REQ_NONE;
}
