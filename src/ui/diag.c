/* SPDX-License-Identifier: MIT */
/* diag.c — 診断画面: メニュー（HIMEM・RAM・CPU）、バンク、入力、セーブと時計。文字と音は diag_text.c / diag_sound.c */
#include "screen.h"
#include "diag.h"
#include "savedisk.h"
#include "../far.h"
#include "../ram.h"
#include "../config.h"
#include "../data/screens.h"
#include "../data/rompages.h"
#include "../sys/vdp.h"
#include "../sys/text.h"
#include "../sys/input.h"
#include "../sys/psg.h"
#include "../sys/bank.h"
#include "../sys/rtc.h"
#include "../sys/disk.h"
#include "../sys/bgmdrv.h"

void diag_head(const char *title)
{
    vdp_fill(0, 0, SCREEN_W, SCREEN_H, DIAG_BG);
    vdp_fill(0, 0, SCREEN_W, ROW_Y(1), COL_GRAY);
    txt_draw(1, ROW_Y(0), title, COL_BLACK, COL_GRAY);
}

void diag_foot(const char *help)
{
    vdp_fill(0, ROW_Y(12), SCREEN_W, SCREEN_H - ROW_Y(12), COL_DGRAY);
    txt_draw(1, ROW_Y(12), help, COL_WHITE, COL_DGRAY);
}

void diag_text(u8 cx, u8 row, const char *s, u8 fg) { txt_draw(cx, ROW_Y(row), s, fg, DIAG_BG); }
void diag_num(u8 cx, u8 row, u32 v, u8 fg) { txt_num(cx, ROW_Y(row), v, fg, DIAG_BG); }
void diag_hex(u8 cx, u8 row, u16 v, u8 digits, u8 fg) { txt_hex(cx, ROW_Y(row), v, digits, fg, DIAG_BG); }

/* ---- メニュー ---- */
#define ITEMS 5
static const char * const items[ITEMS] = { "1 BANK", "2 TEXT 32x13 / SCROLL", "3 INPUT", "4 SAVE / RTC", "5 SOUND (OPLL / PCM)" };
static const Screen * const targets[ITEMS] = { &scr_dbank, &scr_dtext, &scr_dinput, &scr_dsave, &scr_dsound };
static const char * const cpu_names[3] = { "Z80", "R800 ROM", "R800 DRAM" };

static void draw_items(void)
{
    u8 i;
    for (i = 0; i < ITEMS; i++) {
        u8 sel = (u8)(i == g_cursor);
        diag_text(2, (u8)(6 + i), sel ? ">" : " ", COL_YELLOW);
        diag_text(4, (u8)(6 + i), items[i], sel ? COL_YELLOW : COL_WHITE);
    }
}

FAR(void, diag_init, (void)) { g_cursor = g_menu_pos; bgm_play(0); }

FAR(void, diag_update, (void))
{
    u8 p = input_pressed(), d = input_digit();
    if (p & BTN_UP)   { g_cursor = (u8)((g_cursor + ITEMS - 1) % ITEMS); psg_beep(0x100, 2); draw_items(); }
    if (p & BTN_DOWN) { g_cursor = (u8)((g_cursor + 1) % ITEMS); psg_beep(0x100, 2); draw_items(); }
    if (d >= 1 && d <= ITEMS) { g_cursor = (u8)(d - 1); p |= BTN_OK; }
    if (p & BTN_OK)   { psg_beep(0x80, 4); g_menu_pos = g_cursor; screen_change(targets[g_cursor]); }
    if (p & BTN_CANCEL) { g_menu_pos = 0; screen_change(&scr_title); }
}

FAR(void, diag_draw, (void))
{
    u16 himem = SYS_HIMEM;
    u8 cpu = bios_getcpu();
    diag_head("LAST LOGIN  DIAGNOSTICS");
    diag_text(2, 1, "HIMEM", COL_GRAY);        diag_hex(18, 1, himem, 4, COL_WHITE);
    diag_text(2, 2, "STATIC RAM USED", COL_GRAY); diag_num(18, 2, (u32)(ram_end - RAM_BASE), COL_WHITE);
    diag_text(24, 2, "/ 3072  (RAM used / 6144 incl. hot+stack)", COL_DGRAY);
    diag_text(2, 3, "FREE FOR STACK", COL_GRAY); diag_num(18, 3, (u32)(himem - 0xDA00u), COL_WHITE);
    diag_text(2, 4, "CPU", COL_GRAY);          diag_text(18, 4, cpu < 3 ? cpu_names[cpu] : "?", COL_WHITE);
    diag_text(32, 4, "MSXVER", COL_GRAY);      diag_num(40, 4, BIOS_MSXVER, COL_WHITE);
    diag_text(44, 4, "SLOT", COL_GRAY);        diag_hex(50, 4, g_cart_slot, 2, COL_WHITE);
    draw_items();
    diag_foot("UP/DOWN or 1-5: SELECT   SPACE: OK   ESC: TITLE");
}

SCREEN(scr_diag, diag_init, diag_update, diag_draw, 0)

static void back_on_cancel(void)
{
    if (input_pressed() & BTN_CANCEL) screen_change(&scr_diag);
}

/* ---- バンク: 全ページの見出しを 3 つの窓から読む ---- */
FAR(void, dbank_update, (void)) { back_on_cancel(); }

FAR(void, dbank_draw, (void))
{
    u8 w, ng = 0, shown = 0;
    u16 p;
    diag_head("BANK: page header [n,'L','L','P'] via windows 6000h / 8000h / A000h");
    for (w = 0; w < 3; w++) {
        for (p = 1; p < ROM_PAGE_COUNT; p++) {
            if (bank_probe(w, (u8)p)) continue;
            ng++;
            if (shown < 24) { diag_hex((u8)(2 + (shown % 12) * 5), (u8)(6 + shown / 12), (u16)(w * 256 + p), 3, COL_RED); shown++; }
        }
    }
    g_measure[2] = ng;
    diag_text(2, 2, "PAGES", COL_GRAY); diag_num(12, 2, ROM_PAGE_COUNT, COL_WHITE);
    diag_text(2, 3, "NG", COL_GRAY);    diag_num(12, 3, ng, ng ? COL_RED : COL_GREEN);
    diag_text(20, 3, ng ? "BANK NG" : "BANK OK", ng ? COL_RED : COL_GREEN);
    diag_text(2, 4, "MIRROR", COL_GRAY); diag_hex(12, 4, g_bank_code, 2, COL_WHITE);
    diag_hex(15, 4, g_bank_dataA, 2, COL_WHITE); diag_hex(18, 4, g_bank_dataB, 2, COL_WHITE);
    diag_foot("ESC: BACK");
}

SCREEN(scr_dbank, 0, dbank_update, dbank_draw, 0)

/* ---- 入力 ---- */
FAR(void, dinput_update, (void))
{
    u8 d = input_digit();
    diag_hex(14, 3, input_held(), 2, COL_WHITE);
    if (d != NO_DIGIT) diag_num(14, 4, d, COL_WHITE);
    if (input_pressed() & BTN_OK) psg_beep(0x80, 4);
    if ((input_held() & (BTN_CANCEL | BTN_OK)) == (BTN_CANCEL | BTN_OK)) screen_change(&scr_diag);
}

FAR(void, dinput_draw, (void))
{
    diag_head("INPUT");
    diag_text(2, 2, "bits: 01 UP 02 DOWN 04 LEFT 08 RIGHT 10 OK 20 CANCEL", COL_GRAY);
    diag_text(2, 3, "HELD", COL_GRAY);
    diag_text(2, 4, "DIGIT", COL_GRAY);
    diag_foot("SPACE+ESC: BACK");
}

SCREEN(scr_dinput, 0, dinput_update, dinput_draw, 0)

/* ---- セーブと時計 ---- */
static const char * const disk_err[7] = { "OK", "WRITE PROTECT", "NO DISK", "CRC", "ERROR", "NO FDD", "NEW FILE?" };
static const char * const sd_names[5] = { "LOADED", "NEW", "NO ID", "NO DISK", "ERROR" };

static void draw_save(void)
{
    diag_text(2, 2, "BOOT STATUS", COL_GRAY);
    diag_text(16, 2, g_save_status < 5 ? sd_names[g_save_status] : "?", COL_WHITE);
    diag_text(2, 3, "SAVE COUNT", COL_GRAY);   diag_num(16, 3, g_save.save_count, COL_WHITE);
    diag_text(24, 3, "SIZE", COL_GRAY);        diag_num(30, 3, sizeof(SaveData), COL_WHITE);
    diag_text(2, 4, "NEXT SLOT", COL_GRAY);    diag_text(16, 4, g_save_slot ? "B" : "A", COL_WHITE);
}

static void draw_clock(void)
{
    DateTime dt;
    rtc_read(&dt);
    diag_num(16, 7, dt.year, COL_WHITE);
    diag_text(20, 7, "/", COL_GRAY); diag_num(21, 7, dt.mon, COL_WHITE);
    diag_text(23, 7, "/", COL_GRAY); diag_num(24, 7, dt.day, COL_WHITE);
    diag_num(28, 7, dt.hour, COL_WHITE); diag_text(30, 7, ":", COL_GRAY);
    diag_num(31, 7, dt.min, COL_WHITE); diag_text(33, 7, ":", COL_GRAY);
    diag_num(34, 7, dt.sec, COL_WHITE); diag_text(36, 7, " ", COL_GRAY);
}

FAR(void, dsave_update, (void))
{
    u8 p = input_pressed();
    if (p & BTN_OK) {
        u8 e = savedisk_save(1);
        vdp_fill(0, ROW_Y(9), SCREEN_W, ROW_H, DIAG_BG);
        diag_text(2, 9, "SAVE:", COL_GRAY);
        diag_text(8, 9, e < 7 ? disk_err[e] : "?", e ? COL_RED : COL_GREEN);
        draw_save();
    }
    if ((g_step++ & 31) == 0) draw_clock();
    back_on_cancel();
}

FAR(void, dsave_draw, (void))
{
    diag_head("SAVE (LLSAVE.DAT, slots A/B) / RTC");
    draw_save();
    diag_text(2, 7, "RTC", COL_GRAY);
    draw_clock();
    diag_foot("SPACE: SAVE NOW   ESC: BACK");
}

SCREEN(scr_dsave, 0, dsave_update, dsave_draw, 0)
