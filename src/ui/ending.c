/* SPDX-License-Identifier: MIT */
/* ending.c — 結末の画面（仕様 §8 の「結末」, §9）。黒い地に、選ばれた結末の文を 1 ページずつ（SPACE で次へ）。
 * 続けて、どの結末の後にも出す行（シオンが助かったか・Virtual Town のサービス終了の告知・各人物の最終ログイン）、
 * 最後にスタッフロール（下から上へ流れる）。終わったらタイトルへ。
 * 行は core/ending.c の表から 1 行ずつ読み、条件の付いた行は合うときだけ出す */
#include "screen.h"
#include "common.h"
#include "../far.h"
#include "../ram.h"
#include "../config.h"
#include "../data/screens.h"
#include "../data/text_ids.h"
#include "../core/ending.h"
#include "../sys/vdp.h"
#include "../sys/text.h"
#include "../sys/input.h"
#include "../sys/psg.h"
#include "../sys/pointer.h"
#include "../sys/bgmdrv.h"
#include "../data/bgm_data.h"
#include "savedisk.h"

#define PAGE_ROWS 11
#define LINE_SIZE 5
#define ST_PAGE 0               /* g_step: ページを出して SPACE を待つ */
#define ST_ROLL 1               /* スタッフロールを流している */
#define ST_DONE 2               /* 流し終えて SPACE を待つ */

u8 scn_cond(const u8 *p);

static u16 rd16(const u8 *p) { return (u16)(p[0] | (p[1] << 8)); }

/* いまの区切りの行の列（g_end_sec: 0 = 結末 / 1 = 結末の後 / 2 = スタッフロール） */
static const u8 *list(void)
{
    u16 off = ending_lines(g_end_sec == 0 ? g_ending : g_end_sec == 1 ? 0xFE : 0xFD);
    return scn_end() + off;
}

/* k 行目を読む。条件に合わなければ 0 */
static u8 line(u16 k, u16 *text, u8 *style)
{
    const u8 *l = list(), *e = l + 2 + k * LINE_SIZE;
    u16 c = rd16(e);
    *text = rd16(e + 2);
    *style = e[4];
    return (u8)(!c || scn_cond(scn_end() + c));
}

static u16 count(void) { return rd16(list()); }

static void put(u8 r, u16 text, u8 style)
{
    if (text) txt_id(3, ROW_Y(r), text, style == LS_HEAD ? COL_YELLOW : COL_WHITE, COL_BLACK);
}

/* 1 ページを描く。区切りを使い切ったら次の区切りへ。スタッフロールに着いたら 1 を返す */
static u8 page(void)
{
    u8 r = 1;
    u16 text;
    u8 style;
    if (g_end_sec == 2) return 1;
    for (;;) {
        if (g_end_line >= count()) {
            g_end_sec++;
            g_end_line = 0;
            if (g_end_sec == 2) return (u8)(r == 1);
            if (r > 1) break;                     /* 区切りの変わり目で改ページ */
            continue;
        }
        if (!line(g_end_line, &text, &style)) { g_end_line++; continue; }
        if (style == LS_BREAK) { g_end_line++; if (r > 1) break; continue; }
        if (r > PAGE_ROWS) break;
        put(r++, text, style);
        g_end_line++;
    }
    return 0;
}

static void next_page(void)
{
    vdp_fill(0, 0, SCREEN_W, SCREEN_H, COL_BLACK);
    if (page()) {
        vdp_fill(0, SCREEN_H, SCREEN_W, 256 - SCREEN_H, COL_BLACK);    /* 見えない下の 44 ラインも（輪にして流すので） */
        g_step = ST_ROLL;
        g_end_line = 0;
        g_end_frames = 0;
        g_roll_next = 0;
        bgm_play(BGM_TITLE);
        g_roll_on = 1;                          /* ここから割り込みが 1 フレームに 1 ドット送る（sys/bgmdrv.c の bgm_isr） */
        return;
    }
    txt_id(56, ROW_Y(12), T_END_NEXT, COL_GRAY, COL_BLACK);
}

/* 結末ごとの曲（data/ending.txt の並び: 逮捕・逃亡・見当ちがい・自作自演・事故・本人にだけ・証明できない・ROM のまま） */
static const u8 end_bgm[8] = { BGM_END_HOPE, BGM_END_BITTER, BGM_END_LIGHT, BGM_END_LIGHT,
                               BGM_END_QUIET, BGM_END_QUIET, BGM_END_BITTER, BGM_END_QUIET };

FAR(void, ending_init, (void))
{
    g_end_sec = 0;
    g_end_line = 0;
    g_step = ST_PAGE;
    g_roll_on = 0;
    bgm_play(0);
    if (g_ending < 8) bgm_play(end_bgm[g_ending]);
    ptr_hide(1);
}

FAR(void, ending_draw, (void)) { next_page(); }

/* スタッフロール: VDP の縦スクロール（R#23）を毎フレーム 1 ドット進める（割り込みが送る。g_end_frames がそのまま R#23 の値）。
 * 画面は VRAM のページ 0 の 256 ラインを輪にして見せるので、16 ドット送るごとに、見えている 212 ラインより下の
 * 隠れた所（いまの位置 + 240 = 上へ消えたばかりの 16 ライン）を消して次の 1 行を描く。字を描くのに 10 フレームほどかかるので、
 * 見えてくるまで 28 フレームの余裕がある所に描く。前はメインで 1 ドットずつ送っていて、字を描く間は送りが止まり、
 * 1 行ごとにカクカク止まった（作者の報告。DECISIONS #73）。YMMM で 176 ラインを送る形では 1 ドットに 5 フレームかかった。
 * 212〜255 ラインのスプライトの表（ポインタの絵）も上書きするので、流し終えたら ptr_init で描き直す */
#define ROLL_TAIL 16            /* 最後の行が上へ消えるまでの空き行（(240 + 16) / 16） */
static void roll(void)
{
    u16 text = 0;
    u8 style = 0, y;
    if ((u8)(g_end_frames - g_roll_next) < 0x80) {      /* 次の行を描く位置まで送った（256 で一周する） */
        while (g_end_line < count() && !line(g_end_line, &text, &style)) g_end_line++;
        if (g_end_line >= count() + ROLL_TAIL) {
            g_step = ST_DONE;
            g_roll_on = 0;
            vdp_wreg(23, 0);
            vdp_fill(0, 0, SCREEN_W, 256, COL_BLACK);
            ptr_init();
            txt_id(56, ROW_Y(12), T_END_NEXT, COL_GRAY, COL_BLACK);
            return;
        }
        y = (u8)(g_roll_next + 240);
        g_roll_next += 16;
        vdp_fill(0, y, SCREEN_W, 16, COL_BLACK);
        if (g_end_line < count() && style != LS_BREAK && text)
            txt_id(3, y, text, style == LS_HEAD ? COL_YELLOW : COL_WHITE, COL_BLACK);
        g_end_line++;
    }
}

/* 見た結末を残す（クリア後の記録。タイトルの「音のテスト」が出る）。最終夜は途中で保存しないので、
 * ディスクから最終夜の始めのセーブを読み直し、印と設定だけを足して保存し直す。セーブが無ければ RAM にだけ残す */
static void record(void)
{
    u8 seen = (u8)(g_save.endings_seen | (1 << g_ending)), set = g_save.settings;
    vdp_fill(0, 0, SCREEN_W, SCREEN_H, COL_BLACK);
    txt_id(24, ROW_Y(6), T_END_RECORD, COL_GRAY, COL_BLACK);
    savedisk_boot();
    g_save.endings_seen |= seen;
    g_save.settings = set;
    if (g_save_status == SD_LOADED) savedisk_save(0);
}

FAR(void, ending_update, (void))
{
    u8 p = input_pressed();
    if (g_step == ST_ROLL) { roll(); return; }
    if (!(p & BTN_OK)) return;
    psg_beep(0x80, 3);
    if (g_step == ST_DONE) { bgm_play(0); record(); screen_change(&scr_title); return; }
    next_page();
}

SCREEN(scr_ending, ending_init, ending_update, ending_draw, 0)
