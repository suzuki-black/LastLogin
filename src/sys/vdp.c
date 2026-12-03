/* SPDX-License-Identifier: MIT */
/* vdp.c — SCREEN 7 の初期化と VDP コマンド（塗り・縦送り・帯の複写）。I/O は vdp_asm.s だけが触る */
#include "vdp.h"
#include "bios.h"
#include "../ram.h"
#include "../config.h"

/* 0RRR0BBB, 00000GGG。並びは config.h の COL_* */
static const u8 palette[32] = {
    0x00, 0x00,   /* 0 黒 */
    0x13, 0x01,   /* 1 紺（題字の帯） */
    0x33, 0x03,   /* 2 濃い灰 */
    0x55, 0x05,   /* 3 灰（窓の枠） */
    0x77, 0x07,   /* 4 白 */
    0x71, 0x01,   /* 5 赤 */
    0x41, 0x02,   /* 6 茶 */
    0x70, 0x04,   /* 7 橙 */
    0x61, 0x06,   /* 8 黄 */
    0x12, 0x06,   /* 9 緑 */
    0x04, 0x04,   /* 10 青緑（デスクトップの壁紙） */
    0x16, 0x05,   /* 11 水色 */
    0x17, 0x02,   /* 12 青 */
    0x46, 0x01,   /* 13 紫 */
    0x74, 0x02,   /* 14 桃 */
    0x75, 0x07,   /* 15 生成り（ページの地） */
};

void vdp_init_screen7(void)
{
    bios_chgmod(7);
    vdp_wreg(7, 0);                   /* 周辺色 = 0 */
    g_vdp_r8 = SYS_RG8SAV | 0x22;
    vdp_wreg(8, g_vdp_r8);   /* TP: 色 0 を不透明に / SPD: スプライト非表示（ポインタを出すときだけ sys/pointer.c が出す） */
    vdp_wreg(1, SYS_RG1SAV | 0x02);   /* スプライトは 16x16 */
    vdp_wreg(9, SYS_RG9SAV | 0x80);   /* 212 ライン */
    vdp_palette(palette);
    vdp_fill(0, 0, SCREEN_W, SCREEN_H, COL_BLACK);
}

static void run(u8 cmd, u8 arg)
{
    g_vdpcmd.arg = arg;
    g_vdpcmd.cmd = cmd;
    vdp_cmd(&g_vdpcmd);
}

void vdp_fill(u16 x, u16 y, u16 w, u16 h, u8 color)
{
    VdpCmd *c = &g_vdpcmd;
    c->dx = x; c->dy = y;
    c->nx = w; c->ny = h;
    c->clr = (u8)((color << 4) | color);
    run(0xC0, 0);                      /* HMMV */
}

/* YMMM は DX から画面の端までを縦に動かす。重なるので、下へ送るときは下の行から写す（DIY = 1） */
void vdp_scroll_down(u16 y0, u16 y1, u8 n)
{
    VdpCmd *c = &g_vdpcmd;
    c->sy = (u16)(y1 - n - 1);
    c->dx = 0; c->dy = (u16)(y1 - 1);
    c->ny = (u16)(y1 - y0 - n);
    run(0xE0, 0x08);
}

void vdp_scroll_up(u16 y0, u16 y1, u8 n)
{
    VdpCmd *c = &g_vdpcmd;
    c->sy = (u16)(y0 + n);
    c->dx = 0; c->dy = y0;
    c->ny = (u16)(y1 - y0 - n);
    run(0xE0, 0);
}

void vdp_copy(u16 sy, u16 dy, u16 h)
{
    VdpCmd *c = &g_vdpcmd;
    c->sy = sy;
    c->dx = 0; c->dy = dy;
    c->ny = h;
    run(0xE0, 0);
}

void vdp_hmmm(u16 sx, u16 sy, u16 dx, u16 dy, u16 w, u16 h)
{
    VdpCmd *c = &g_vdpcmd;
    c->sx = sx; c->sy = sy;
    c->dx = dx; c->dy = dy;
    c->nx = w; c->ny = h;
    run(0xD0, 0);                      /* HMMM */
}

void vdp_lmmm_timp(u16 sx, u16 sy, u16 dx, u16 dy, u16 w, u16 h)
{
    VdpCmd *c = &g_vdpcmd;
    c->sx = sx; c->sy = sy;
    c->dx = dx; c->dy = dy;
    c->nx = w; c->ny = h;
    run(0x98, 0);                      /* LMMM, TIMP: 色 0 を飛ばす */
}

/* ★`VDP_PAGE1 + y`（y は u8）と書くと、SDCC 4.x は上位バイトを 0 と決めつけて `ld l,a / inc h` にすることがあり、
 *   H に残っていた値で範囲外の行を指した（塗りが黙って消えた）。上位バイトを決め打ちにする */
u16 vdp_p1(u8 y)
{
    u16 v = y;
    v |= VDP_PAGE1;
    return v;
}

void vdp_wait_vsync(void)
{
    u16 j = SYS_JIFFY;
    while (SYS_JIFFY == j) { }
}

/* ---- 画面の途中の表示の切り替え（走査線割り込み）---- */
#define H_KEYI ((volatile u8 *)0xFD9A)
#define RG0SAV (*(volatile u8 *)0xF3DF)
#define IE1    0x10                    /* R#0: 走査線割り込みを出す */
extern u8 split_isr[], split_old[];
extern volatile u8 g_split_on, g_split_top, g_split_bot, g_split_stage;

/* H.KEYI を split_isr へつなぐ。元のフックは split_isr の終わり（split_old）に写して、そこから続ける */
void vdp_split_install(void)
{
    u16 isr = (u16)split_isr;
    u8 i;
    __asm__("di");
    g_split_on = 0;
    for (i = 0; i < 5; i++) split_old[i] = H_KEYI[i];
    H_KEYI[0] = 0xC3; H_KEYI[1] = (u8)isr; H_KEYI[2] = (u8)(isr >> 8);
    __asm__("ei");
}

/* R#19 の行は、割り込みが来てから書き換えが効くまでの遅れを見込んで前にする（split_isr は帰線を待ってから書く）。
 * 上は 3 行、下は 4 行前で、境目の外（入室者の行・状態の行）が乱れない（openMSX, FS-A1ST で測った。vdp_asm.s の hblank） */
#define SPLIT_LEAD_TOP 3
#define SPLIT_LEAD_BOT 4
void vdp_split_on(u8 top, u8 bot, u8 r23)
{
    vdp_wait_vsync();
    g_split_top = (u8)(top - SPLIT_LEAD_TOP);
    g_split_bot = (u8)(bot - SPLIT_LEAD_BOT);
    g_split_r23 = r23;
    g_split_stage = 0;
    vdp_wreg(19, g_split_top);
    g_split_on = 1;
    vdp_wreg(0, (u8)(RG0SAV | IE1));
}

void vdp_split_off(void)
{
    vdp_wait_vsync();                  /* VBLANK の割り込みがページ 0・R#23 = 0 に戻した後 */
    vdp_wreg(0, RG0SAV);
    g_split_on = 0;
    vdp_wreg(23, 0);
    vdp_wreg(2, 0x1F);
}
