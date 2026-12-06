/* SPDX-License-Identifier: MIT */
/* screen.c — 画面遷移とメインループ */
#include "screen.h"
#include "../ram.h"
#include "../config.h"
#include "../sys/vdp.h"
#include "../sys/input.h"
#include "../sys/psg.h"
#include "../sys/pointer.h"
#include "../core/save.h"
#include "nav.h"

#define cur      g_screen_cur
#define next_scr g_screen_next

void screen_change(const Screen *next) { next_scr = next; }

static void apply_change(void)
{
    if (cur && cur->exit) cur->exit();
    cur = next_scr;
    next_scr = 0;
    g_cursor = 0;
    g_step = 0;
    g_ui_state = UIS_BUSY;
    ptr_hide(1);                 /* 新しい画面が選んでいる項目を描くときに、また出す */
    if (cur->init) cur->init();
    g_dirty = 1;
}

void screen_run(void)
{
    for (;;) {
        vdp_wait_vsync();
        input_update();
        psg_tick();
        ptr_tick();
        if (next_scr) apply_change();
        g_ui_state = UIS_IDLE;
        cur->update();
        if (g_save.settings & SET_NAV) nav_screen();       /* ナビゲーションモード（隠しコンフィグ） */
        else nav_off();
        if (g_dirty && !next_scr) {
            g_dirty = 0;
            g_ui_state = UIS_BUSY;
            cur->draw();
        }
    }
}
