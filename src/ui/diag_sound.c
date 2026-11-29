/* SPDX-License-Identifier: MIT */
/* diag_sound.c — 音の診断: OPLL の全曲と PCM の全素材を試聴する。
 * PCM の後には、窓 A000h の鏡写し（g_bank_dataB）と実際のページ、割り込みが許可に戻ったかを確かめて出す
 * （仕様 §11「PCM 再生の前後でバンクの鏡写しと割り込みの状態が戻っている」）。 */
#include "screen.h"
#include "diag.h"
#include "../far.h"
#include "../ram.h"
#include "../config.h"
#include "../data/screens.h"
#include "../data/bgm_data.h"
#include "../data/pcm_data.h"
#include "../sys/vdp.h"
#include "../sys/text.h"
#include "../sys/input.h"
#include "../sys/psg.h"
#include "../sys/pcm.h"
#include "../sys/bgmdrv.h"
#include "../sys/bios.h"

#define ITEMS (BGM_COUNT + PCM_COUNT + 1)    /* 曲・PCM・「PCM を全部」 */
#define LIST_ROW 1
#define PER_COL 10            /* 10 行 × 4 列（項目が 40 を超えたら並べ方を見直す） */
#define COL_W   15
static const char * const bgm_names[BGM_COUNT] = { BGM_NAMES };
static const char * const pcm_names[PCM_COUNT] = { PCM_NAMES };

/* 割り込みが許可されていれば 1（LD A,I で IFF2 が P/V に出る） */
static u8 ints_on(void) __naked
{
    __asm
        ld  a, i
        ld  a, #0
        ret po
        inc a
        ret
    __endasm;
}

static void item(u8 i)
{
    u8 sel = (u8)(i == g_cursor);
    u8 cx = (u8)(2 + (i / PER_COL) * COL_W), row = (u8)(LIST_ROW + i % PER_COL);
    const char *name = i < BGM_COUNT ? bgm_names[i] + (i + 1 < SFX_FIRST ? 4 : 0) :      /* 曲は BGM_ を省く */
                       i < BGM_COUNT + PCM_COUNT ? pcm_names[i - BGM_COUNT] : "PCM ALL";
    diag_text(cx, row, sel ? ">" : " ", COL_YELLOW);
    diag_text((u8)(cx + 1), row, name, sel ? COL_YELLOW : i < BGM_COUNT ? COL_WHITE : COL_CYAN);   /* FM は白、PCM は水色 */
}

static void result(u8 skipped)
{
    u8 page = *(const volatile u8 *)WIN_DATAB;    /* 窓 A000h に出ているページの見出し */
    u8 ok = (u8)(page == g_bank_dataB && ints_on());
    g_measure[3] = (u16)(ok + 1);              /* 自動試験が読む: 0 = まだ, 1 = NG, 2 = OK */
    vdp_fill(0, ROW_Y(11), SCREEN_W, ROW_H, DIAG_BG);
    diag_text(2, 11, ok ? "PCM OK" : "PCM NG", ok ? COL_GREEN : COL_RED);
    diag_text(10, 11, "win", COL_GRAY); diag_hex(14, 11, page, 2, COL_WHITE);
    diag_text(17, 11, "mirror", COL_GRAY); diag_hex(24, 11, g_bank_dataB, 2, COL_WHITE);
    diag_text(27, 11, ints_on() ? "EI" : "DI", COL_WHITE);
    diag_text(31, 11, "A5h", COL_GRAY); diag_hex(35, 11, pcm_ctrl(), 2, COL_WHITE);
    if (skipped) diag_text(39, 11, "SKIPPED", COL_ORANGE);
}

static void play(u8 i)
{
    u8 k, skipped = 0;
    g_ui_state = UIS_BUSY;
    if (i < BGM_COUNT) {
        if (i + 1 >= SFX_FIRST) bgm_sfx((u8)(i + 1)); else { bgm_play(0); bgm_play((u8)(i + 1)); }
        return;
    }
    if (i < BGM_COUNT + PCM_COUNT) {
        skipped = pcm_play((u8)(i - BGM_COUNT + 1));
    } else {
        for (k = 1; k <= PCM_COUNT && !skipped; k++) skipped = pcm_play(k);
    }
    result(skipped);
    input_update();
}

FAR(void, dsound_update, (void))
{
    u8 p = input_pressed(), old = g_cursor;
    if (p & BTN_UP)    g_cursor = (u8)((g_cursor + ITEMS - 1) % ITEMS);
    if (p & BTN_DOWN)  g_cursor = (u8)((g_cursor + 1) % ITEMS);
    if (p & BTN_RIGHT) g_cursor = (u8)((g_cursor + PER_COL) % ITEMS);
    if (p & BTN_LEFT)  g_cursor = (u8)((g_cursor + ITEMS - PER_COL) % ITEMS);
    if (old != g_cursor) { item(old); item(g_cursor); }
    if (p & BTN_OK) play(g_cursor);
    if (input_digit() == 0) bgm_play(0);
    if (p & BTN_CANCEL) { bgm_play(0); screen_change(&scr_diag); }
    if ((g_step++ & 15) == 0) { diag_text(50, 11, "tick", COL_GRAY); diag_num(55, 11, g_bgm_ticks, COL_WHITE); diag_text(61, 11, "  ", COL_WHITE); }
}

FAR(void, dsound_draw, (void))
{
    u8 i;
    diag_head("SOUND  OPLL 9ch / 6ch+rhythm, PCM 15.7k / 7.85k");
    for (i = 0; i < ITEMS; i++) item(i);
    diag_foot("CURSOR:SELECT  SPACE:PLAY/SKIP PCM  0:STOP  ESC:BACK");
}

SCREEN(scr_dsound, 0, dsound_update, dsound_draw, 0)
