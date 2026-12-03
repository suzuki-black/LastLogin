/* SPDX-License-Identifier: MIT */
/* vdp.h — SCREEN 7（512x212, 16 色）の初期化・矩形塗り・スクロール・パレット。
 * VRAM の番地は「ページ << 16 | y << 8 | x / 2」。y に 256 を足すとページ 1（裏画面）を指す。 */
#ifndef VDP_H
#define VDP_H
#include "../types.h"

typedef struct {
    u16 sx, sy, dx, dy, nx, ny;
    u8  clr, arg, cmd;
} VdpCmd;

/* vdp_asm.s（RAM で実行） */
void vdp_wreg(u8 reg, u8 val);
void vdp_cmd(const VdpCmd *c);
void vdp_wait_cmd(void);
u8 vdp_busy(void);                          /* コマンドが走っていれば 1（待たない） */
void vdp_palette(const u8 *pal);           /* 16 色 × 2 バイト (0RRR0BBB, 00000GGG) */
void vdp_pal1(u8 index, const u8 *pal);
/* 字を (g_gpage, g_gy, g_gx) へ描く。ページ 0 に描くときは走っている VDP コマンドの終わりを待つ。
 * ページ 1 に描くときは待たない（ページ 1 を触るコマンドが走っていないことは呼ぶ側が保証する） */
void vdp_glyph16(void);                    /* g_kraw（漢字 ROM の 32 バイト）*/
void vdp_glyph8(const u8 *bits);           /* 8x8 の字形を縦 2 倍にして 8x16 */
void vdp_rect(const u8 *src);              /* g_rect_w バイト × g_rect_h 行をそのまま（画像） */

/* vdp.c */
void vdp_init_screen7(void);
void vdp_fill(u16 x, u16 y, u16 w, u16 h, u8 color);       /* x と w は偶数 */
void vdp_scroll_down(u16 y0, u16 y1, u8 n);                /* [y0, y1) を n ドット下へ（画面の幅いっぱい） */
void vdp_scroll_up(u16 y0, u16 y1, u8 n);
void vdp_copy(u16 sy, u16 dy, u16 h);                      /* 幅いっぱいの帯を写す（表と裏の間も） */
void vdp_lmmm_timp(u16 sx, u16 sy, u16 dx, u16 dy, u16 w, u16 h);  /* 色 0 を飛ばして写す（アイコン） */
void vdp_hmmm(u16 sx, u16 sy, u16 dx, u16 dy, u16 w, u16 h); /* 矩形を写す（x と w は偶数。流れる文字） */
void vdp_wait_vsync(void);
u16 vdp_p1(u8 y);                          /* ページ 1 の行 y の番地（256 + y） */

/* 画面の途中で表示を切り替える（vdp_asm.s の split_isr）。[top, bot) の行だけをページ 1・縦スクロール r23 で出す。
 * on と off は中で VBLANK を待ってから切り替える。r23 は動かしている間に g_split_r23 へ書けば、次のフレームから効く */
void vdp_split_install(void);
void vdp_split_on(u8 top, u8 bot, u8 r23);
void vdp_split_off(void);
extern volatile u8 g_split_r23;
extern u8 g_vdp_r8;                        /* R#8 にいま書いてある値（split_isr がログの範囲だけスプライトを止めて戻す） */

#define VDP_PAGE1 256
#endif
