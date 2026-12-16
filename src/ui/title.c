/* SPDX-License-Identifier: MIT */
/* title.c — タイトル。はじめから / つづきから / 音の説明（録音の後に説明を出すか。SCENARIO.md §7.3）/
 * 音のテスト（結末を 1 つでも見た後）。ESC で診断画面。
 * 本体の時計が 23:00〜8:00 なら「テレホタイム」の印を出す（演出だけ。仕様 §3） */
#include "screen.h"
#include "common.h"
#include "savedisk.h"
#include "../core/save.h"
#include "../far.h"
#include "../ram.h"
#include "../config.h"
#include "../data/screens.h"
#include "../data/text_ids.h"
#include "../data/bgm_data.h"
#include "../sys/vdp.h"
#include "../sys/text.h"
#include "../sys/input.h"
#include "../sys/psg.h"
#include "../sys/rtc.h"
#include "../sys/bgmdrv.h"
#include "../sys/bank.h"
#include "../sys/bios.h"
#include "../data/rompages.h"
#include "../data/title_pic.h"

/* 画面の上 TITLE_SPLIT ラインは絵（SCREEN 11 = YJK＋YAE）、下は SCREEN 7 の字の欄（行 8〜12）。DECISIONS #76。
 * 行の割り込み（sys/vdp_asm.s の split_isr、g_split_on = 2）が、境目で R#0・R#25 を SCREEN 7 の値にし、VBLANK で戻す。
 * VDP のコマンドは、そのとき表示しているモードの座標で動くので、絵を出している間は塗りを使わず CPU で書く（字・空白・灯）。
 * モードを切り替える関数は、カーネルに空きが無いのでこのバンクに置く */
#define RG0SAV  (*(volatile u8 *)0xF3DF)
#define RG25SAV (*(volatile u8 *)0xFFFA)
extern volatile u8 g_split_on;
extern volatile u8 g_ms_r0a, g_ms_r25a, g_ms_r0b, g_ms_r25b;
static void modesplit_on(u8 line)
{
    u8 r0 = (u8)(RG0SAV | 0x10), r25 = RG25SAV;
    g_ms_r0a = (u8)(r0 | 0x0E);        /* M5 M4 M3 = 111: GRAPHIC 7 */
    g_ms_r25a = (u8)(r25 | 0x18);      /* YAE・YJK */
    g_ms_r0b = r0;
    g_ms_r25b = (u8)(r25 & ~0x18);
    vdp_wait_vsync();
    vdp_wreg(19, line);
    g_split_on = 2;
    vdp_wreg(25, g_ms_r25a);
    vdp_wreg(0, g_ms_r0a);
}

static void modesplit_off(void)
{
    vdp_wait_vsync();
    g_split_on = 0;
    vdp_wreg(0, RG0SAV);
    vdp_wreg(25, (u8)(RG25SAV & ~0x18));
}

/* 画面を出す / 消す（R#1 の BL） */
static void display(u8 on)
{
    u8 r1 = (u8)(SYS_RG1SAV | 0x02);
    vdp_wreg(1, on ? r1 : (u8)(r1 & ~0x40));
}

#define ITEMS_MAX 4
#define MENU_ROW  8
#define MENU_COL  41
#define MENU_END  61            /* 項目の右端（短い文言に替わったとき、前の文言の残りを空白で消す） */

static u8 can_continue(void)
{
    return (u8)(g_save_status == SD_LOADED && g_save.night > 0);
}

static u8 items(void) { return (u8)(g_save.endings_seen ? ITEMS_MAX : ITEMS_MAX - 1); }

static void blank_to(u8 cx, u8 end, u8 y)
{
    while (cx < end) cx = txt_draw(cx, y, " ", COL_WHITE, COL_BLACK);
}

static void draw_items(void)
{
    u16 ids[ITEMS_MAX] = { T_TITLE_NEW, T_TITLE_CONT, T_TITLE_CAP_OFF, T_TITLE_JUKE };
    u8 i, y, cx;
    if (g_save.settings & SET_CAPTION) ids[2] = T_TITLE_CAP_ON;
    for (i = 0; i < items(); i++) {
        u8 sel = (u8)(i == g_cursor);
        u8 fg = (i == 1 && !can_continue()) ? COL_DGRAY : (sel ? COL_YELLOW : COL_WHITE);
        y = ROW_Y(MENU_ROW + i);
        blank_to(MENU_COL - 3, MENU_COL, y);
        if (sel) ui_row_at((u8)(MENU_ROW + i), MENU_COL - 3, T_TITLE_CURSOR, COL_YELLOW, COL_BLACK);
        cx = txt_id(MENU_COL, y, ids[i], fg, COL_BLACK);
        blank_to(cx, MENU_END, y);
    }
}

FAR(void, title_init, (void))
{
    g_cursor = can_continue() ? 1 : 0;
    bgm_play(BGM_TITLE);
}

/* 絵: 1 ページに TITLE_PIC_PAGE_LINES ライン（1 ライン 256 バイト）。下の残りのラインはバイト 0（黒）のまま */
static void draw_pic(void)
{
    u8 p;
    g_gpage = 0;
    g_gx = 0;
    g_rect_w = 0;                                   /* 0 = 256 バイト（OTIR の B = 0） */
    g_rect_h = TITLE_PIC_PAGE_LINES;
    for (p = 0; p < TITLE_PIC_LINES / TITLE_PIC_PAGE_LINES; p++) {
        bank_dataB((u8)(PAGE_TITLEPIC0 + p));
        g_gy = (u8)(p * TITLE_PIC_PAGE_LINES);
        vdp_rect((const u8 *)(WIN_DATAB + PAGE_HDR_SIZE));
    }
}

/* モデムの灯: 2x2 の点を YAE の A = 1（パレットの色）で書く。下位 3 ビットは元の絵の J・K の一部なので残す */
typedef struct { u8 x, y, low[4]; } Led;
static const Led leds[TITLE_LED_N] = { TITLE_LEDS };
static u8 led_bits = 0x5A;

static void draw_leds(void)
{
    u8 k, i, buf[4];
    g_gpage = 0;
    g_rect_w = 2;
    g_rect_h = 2;
    for (k = 0; k < TITLE_LED_N; k++) {
        u8 c = (!k || (led_bits >> k) & 1) ? COL_GREEN : COL_BLACK;
        for (i = 0; i < 4; i++) buf[i] = (u8)((c << 4) | 0x08 | leds[k].low[i]);
        g_gx = leds[k].x;
        g_gy = leds[k].y;
        vdp_rect(buf);
    }
}

/* 左端は電源（いつも点く）、ほかは回線が通っているようにばらばらに */
static void blink(void)
{
    if (g_step++ & 7) return;
    led_bits = (u8)((led_bits << 1) | (((led_bits >> 7) ^ (led_bits >> 5) ^ (led_bits >> 4) ^ (led_bits >> 3)) & 1));
    draw_leds();
}

/* 隠しコマンド: ↑↑↓↓←→←→ B A（B・A はキーボードの B キー・A キー。ほかのプロジェクトと同じ）で隠しコンフィグへ */
static const u8 konami[10] = { BTN_UP, BTN_UP, BTN_DOWN, BTN_DOWN, BTN_LEFT, BTN_RIGHT, BTN_LEFT, BTN_RIGHT, BTN_KEY_B, BTN_KEY_A };
static u8 konami_n;

FAR(void, title_update, (void))
{
    u8 p = input_pressed(), key = (u8)(p & (BTN_UP | BTN_DOWN | BTN_LEFT | BTN_RIGHT | BTN_KEY_A | BTN_KEY_B));
    blink();
    if (key) {
        if (key == konami[konami_n]) konami_n++;
        else konami_n = (u8)(key == konami[0]);
        if (konami_n == sizeof konami) { konami_n = 0; psg_beep(0x60, 6); screen_change(&scr_config); return; }
    }
    if (p & (BTN_UP | BTN_DOWN)) {
        g_cursor = (u8)((g_cursor + (p & BTN_DOWN ? 1 : items() - 1)) % items());
        psg_beep(0x100, 2);
        draw_items();
    }
    if (p & BTN_OK) {
        if (g_cursor == 1 && !can_continue()) { psg_beep(0x300, 3); return; }
        psg_beep(0x80, 4);
        if (g_cursor == 2) { g_save.settings ^= SET_CAPTION; draw_items(); return; }   /* 次に保存したときにディスクへ */
        if (g_cursor == 3) { screen_change(&scr_juke); return; }
        if (g_cursor == 0) {
            /* 保存の回数と設定は引き継ぐ。回数を 0 に戻すと、ディスクに残っている前のセーブと回数が並び、
             * 読むときに古い方を選んでしまう（ui/savedisk.c の load_best は回数の新しい方を採る） */
            u16 count = g_save.save_count;
            u8 set = g_save.settings, seen = g_save.endings_seen;
            save_new(&g_save);
            g_save.save_count = count;
            g_save.settings = set;
            g_save.endings_seen = seen;                 /* クリア後の記録も引き継ぐ */
            screen_change(&scr_name);
        }
        else screen_change(&scr_night);
    }
    if (p & BTN_CANCEL) screen_change(&scr_diag);
}

FAR(void, title_draw, (void))
{
    DateTime dt;
    display(0);                     /* 絵を写す間、SCREEN 7 として読んだ絵を見せない */
    modesplit_off();
    ui_clear(COL_BLACK);
    draw_pic();
    draw_leds();
    ui_row_at(8, 3, T_TITLE_LOGO, COL_WHITE, COL_BLACK);
    ui_row_at(9, 1, T_TITLE_SUB, COL_GRAY, COL_BLACK);
    draw_items();
    rtc_read(&dt);
    if (dt.hour >= 23 || dt.hour < 8) ui_row_at(10, 3, T_TITLE_TELEHO, COL_CYAN, COL_BLACK);
    ui_row_at(11, 3, T_TITLE_VER, COL_DGRAY, COL_BLACK);
    ui_row_at(12, 1, T_TITLE_HELP, COL_GRAY, COL_BLACK);
    ui_row_at(12, 43, T_TITLE_COPY, COL_DGRAY, COL_BLACK);
    modesplit_on(TITLE_PIC_LINES);
    display(1);
}

FAR(void, title_exit, (void))
{
    modesplit_off();
}

SCREEN(scr_title, title_init, title_update, title_draw, title_exit)

/* ---- 隠しコンフィグ（タイトルで ↑↑↓↓←→←→ B A）: サウンドテスト・ナビゲーションモード ---- */
#define CFG_ROW 4
#define CFG_COL 10
#define CFG_N   2

static void cfg_items(void)
{
    u16 ids[CFG_N] = { T_CFG_JUKE, T_CFG_NAV_OFF };
    u8 i;
    if (g_save.settings & SET_NAV) ids[1] = T_CFG_NAV_ON;
    for (i = 0; i < CFG_N; i++) {
        u8 sel = (u8)(i == g_cursor);
        vdp_fill((CFG_COL - 3) * 8, ROW_Y(CFG_ROW + i * 2), 48 * 8, ROW_H, COL_BLACK);
        if (sel) ui_row_at((u8)(CFG_ROW + i * 2), CFG_COL - 3, T_TITLE_CURSOR, COL_YELLOW, COL_BLACK);
        ui_row_at((u8)(CFG_ROW + i * 2), CFG_COL, ids[i], sel ? COL_YELLOW : COL_WHITE, COL_BLACK);
    }
    ui_row_at(CFG_ROW + 3, CFG_COL, T_CFG_NAV_NOTE, COL_GRAY, COL_BLACK);
}

FAR(void, config_init, (void)) { g_cursor = 0; }

FAR(void, config_update, (void))
{
    u8 p = input_pressed();
    if (p & (BTN_UP | BTN_DOWN)) { g_cursor ^= 1; psg_beep(0x100, 2); cfg_items(); }
    if (p & BTN_OK) {
        psg_beep(0x80, 4);
        if (g_cursor == 0) { screen_change(&scr_juke); return; }
        g_save.settings ^= SET_NAV;                     /* 次に保存したときにディスクへ */
        cfg_items();
    }
    if (p & BTN_CANCEL) screen_change(&scr_title);
}

FAR(void, config_draw, (void))
{
    ui_clear(COL_BLACK);
    ui_row_at(1, 4, T_CFG_TITLE, COL_YELLOW, COL_BLACK);
    cfg_items();
    ui_row_at(12, 1, T_CFG_HELP, COL_GRAY, COL_BLACK);
}

SCREEN(scr_config, config_init, config_update, config_draw, 0)
