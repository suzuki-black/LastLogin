/* SPDX-License-Identifier: MIT */
/* pointer.c — マウスのポインタの演出。スプライト 2 枚（0 = 紺の輪郭、1 = 白の中身。番号の小さい方が上）。
 * SCREEN 7 のスプライトは横が 2 倍に見える（スプライトの x は 0〜255）ので、矢印は細く描く。
 * スプライトの表は SCREEN 7 の既定の場所: 絵 F000h（y 240）、色 F800h（y 248）、位置 FA00h（y 250）。
 * どれも画面に出ない 212 ライン目より下にある。色 0 はスプライトでは透明なので、輪郭は紺（1）にする */
#include "pointer.h"
#include "vdp.h"
#include "pcm.h"
#include "psg.h"
#include "bios.h"
#include "../ram.h"
#include "../config.h"
#include "../data/pcm_data.h"

#define PAT_Y 240
#define COL_Y 248
#define SAT_Y 250
#define HIDE_Y 216              /* この y のスプライトから後ろは出さない */

/* 16x16 の絵は 左 8 列 × 16 行、右 8 列 × 16 行 の 32 バイト。右半分は使わない */
static const u8 arrow[2][16] = {
    { 0x80, 0xC0, 0xA0, 0x90, 0x88, 0x84, 0x9E, 0xA0, 0xC0, 0x80 },   /* 輪郭 */
    { 0x00, 0x00, 0x40, 0x60, 0x70, 0x78, 0x60, 0x40, 0x00, 0x00 },   /* 中身 */
};

/* x も w もバイト（1 バイト = 2 ドット） */
static void put(u8 y, u8 x, const u8 *src, u8 w)
{
    g_gpage = 0;
    g_gy = y;
    g_gx = x;
    g_rect_w = w;
    g_rect_h = 1;
    vdp_rect(src);
}

void ptr_init(void)
{
    static const u8 zero[16] = { 0 };
    u8 colors[16], i;
    put(PAT_Y, 0, arrow[0], 16);     /* 絵 0: F000h〜（右半分の 16 バイトは 0） */
    put(PAT_Y, 16, zero, 16);
    put(PAT_Y, 32, arrow[1], 16);    /* 絵 4: F020h〜 */
    put(PAT_Y, 48, zero, 16);
    for (i = 0; i < 16; i++) colors[i] = COL_NAVY;
    put(COL_Y, 0, colors, 16);       /* スプライト 0 の色: F800h〜 */
    for (i = 0; i < 16; i++) colors[i] = COL_WHITE;
    put(COL_Y, 16, colors, 16);      /* スプライト 1 の色: F810h〜 */
    g_ptr_x = g_ptr_tx = 128;
    g_ptr_y = g_ptr_ty = 100;
    g_ptr_hide = 1;
    g_ptr_moved = 1;
}

void ptr_to(u16 x, u8 y)
{
    if (g_ptr_hide) g_ptr_moved = 1;
    g_ptr_tx = (u8)(x >> 1);
    g_ptr_ty = y;
    g_ptr_hide = 0;
}

void ptr_hide(u8 hide) { g_ptr_hide = hide; g_ptr_moved = 1; }

static u8 approach(u8 now, u8 to)
{
    u8 d = now < to ? (u8)(to - now) : (u8)(now - to);
    u8 step = (u8)((d + 2) / 3);              /* 残りの 1/3 ずつ。最後は 1 ドットずつ */
    return now < to ? (u8)(now + step) : (u8)(now - step);
}

void ptr_tick(void)
{
    u8 sat[9];
    if (g_ptr_x != g_ptr_tx || g_ptr_y != g_ptr_ty) {
        g_ptr_x = approach(g_ptr_x, g_ptr_tx);
        g_ptr_y = approach(g_ptr_y, g_ptr_ty);
        g_ptr_moved = 1;
    }
    if (!g_ptr_moved) return;
    g_ptr_moved = 0;
    /* 隠している間はスプライトを止める（R#8 の SPD。VDP のコマンドが速くなる） */
    g_vdp_r8 = (u8)((SYS_RG8SAV | 0x20) & ~0x02 | (g_ptr_hide ? 0x02 : 0));
    vdp_wreg(8, g_vdp_r8);
    sat[0] = g_ptr_hide ? HIDE_Y : (u8)(g_ptr_y - 1);
    sat[1] = g_ptr_x; sat[2] = 0; sat[3] = 0;
    sat[4] = sat[0]; sat[5] = g_ptr_x; sat[6] = 4; sat[7] = 0;   /* 絵の番号は 4 刻み（16x16） */
    sat[8] = HIDE_Y;
    put(SAT_Y, 0, sat, 9);
}

/* クリックは、ポインタが選んでいる項目に着いてから鳴らす（着く前に鳴ると、別の所を押したように見える）。
 * 着くまで画面の更新だけを回す（毎フレーム残りの 1/3 ずつなので、遠くても 8 フレームほど）。隠しているときは待たない。
 * 押した後の処理（描き直し・読み直し）の間はポインタは動かないので、押した所に留まって見える */
static void arrive(void)
{
    u8 n;
    for (n = 0; n < 16 && !g_ptr_hide && (g_ptr_x != g_ptr_tx || g_ptr_y != g_ptr_ty); n++) {
        vdp_wait_vsync();
        psg_tick();
        ptr_tick();
    }
}

void ui_click(void) { arrive(); pcm_play(PCM_CLICK); }
void ui_dclick(void) { arrive(); pcm_play(PCM_DCLICK); }
