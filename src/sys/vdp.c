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
    vdp_wreg(8, SYS_RG8SAV | 0x22);   /* TP: 色 0 を不透明に / SPD: スプライト非表示（ポインタを出すときだけ sys/pointer.c が出す） */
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

void vdp_wait_vsync(void)
{
    u16 j = SYS_JIFFY;
    while (SYS_JIFFY == j) { }
}
