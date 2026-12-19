/* SPDX-License-Identifier: MIT */
/* splitpic.h — 画面の上を自然画の 1 枚絵（SCREEN 11 = YJK＋YAE）、下を SCREEN 7 の字の欄にする（DECISIONS #76・#77）。
 * タイトル（ui/title.c）と夜の扉（ui/nightcard.c）が使う。
 * 行の割り込み（sys/vdp_asm.s の split_isr、g_split_on = 2）が、境目で R#0・R#25 を SCREEN 7 の値にし、VBLANK で戻す。
 * VDP のコマンドは、そのとき表示しているモードの座標で動くので、絵を出している間は塗りを使わず CPU で書く。
 * カーネルに空きが無い（8KB いっぱい）ので、関数は static にして、使う画面のバンクにそれぞれ置く */
#ifndef UI_SPLITPIC_H
#define UI_SPLITPIC_H
#include "../types.h"
#include "../ram.h"
#include "../sys/vdp.h"
#include "../sys/bank.h"
#include "../sys/bios.h"
#include "../data/rompages.h"

#define RG0SAV  (*(volatile u8 *)0xF3DF)
#define RG25SAV (*(volatile u8 *)0xFFFA)
extern volatile u8 g_split_on;
extern volatile u8 g_ms_r0a, g_ms_r25a, g_ms_r0b, g_ms_r25b;

/* 上 line ラインを SCREEN 11、その下を SCREEN 7 にする */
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

/* 画面全体を SCREEN 7 に戻す。VDP のコマンド（塗りなど）を使う前に呼ぶ */
static void modesplit_off(void)
{
    vdp_wait_vsync();
    g_split_on = 0;
    vdp_wreg(0, RG0SAV);
    vdp_wreg(25, (u8)(RG25SAV & ~0x18));
}

/* 画面を出す / 消す（R#1 の BL）。絵を写す間、SCREEN 7 として読んだ絵を見せない */
static void display(u8 on)
{
    u8 r1 = (u8)(SYS_RG1SAV | 0x02);
    vdp_wreg(1, on ? r1 : (u8)(r1 & ~0x40));
}

/* 絵を写す: ページ page0 から、1 ページに page_lines ライン（1 ライン 256 バイト）ずつ。下の残りのラインはバイト 0（黒）のまま */
static void draw_pic(u8 page0, u8 lines, u8 page_lines)
{
    u8 p;
    g_gpage = 0;
    g_gx = 0;
    g_rect_w = 0;                                   /* 0 = 256 バイト（OTIR の B = 0） */
    g_rect_h = page_lines;
    for (p = 0; p < lines / page_lines; p++) {
        bank_dataB((u8)(page0 + p));
        g_gy = (u8)(p * page_lines);
        vdp_rect((const u8 *)(WIN_DATAB + PAGE_HDR_SIZE));
    }
}
#endif
