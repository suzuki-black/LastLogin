/* SPDX-License-Identifier: MIT */
/* ring.c — 行の並ぶ範囲（チャットのログ・読む画面の本文）を、縦スクロール（R#23）で滑らかに 1 行送る（DECISIONS #65）。
 * 範囲だけを走査線割り込みでページ 1 に切り替え（sys/vdp_asm.s の split_isr）、ページ 1 の 256 行を、範囲の窓が回る
 * 「輪」として使う（窓の上端は 16 の倍数）。送るときは、窓のすぐ外に新しい行を描き、R#23 を 2 ドットずつ 16 ドット
 * 動かす。その間に表（ページ 0）を VDP の写しで送り終えた形にしておき、最後に表示をページ 0 に戻す。
 *
 * 使い方: g_ringq_y0・g_ringq_rows に範囲を入れ、ring_begin(down, 地の色) が返す輪の行 y に、g_gpage = 1 で
 * 新しい行を描いて、ring_end(down)。down = 1 は中身が上へ動き、下に 1 行出る（古い方へ・下へ読み進める）。
 * 輪はページ 1 のほかの使い道（選択の箱の退避・帯の下書き・アイコン）が書いたら作り直す（g_ring_ok = 0）。
 * 表の範囲の行を描き直したら g_ring_dirty の行のビットを立てる（次に送るとき、その行だけ輪へ写す） */
#include "ring.h"
#include "../far.h"
#include "../ram.h"
#include "../config.h"
#include "../sys/vdp.h"

#define STEP 2                  /* 1 フレームに動くドット（16 / 2 = 8 フレームで 1 行。表を写し終えるのとほぼ同じ） */

static u8 q_sy[4], q_dy[4], q_h[4], q_n, q_i;   /* 表へ写す帯の順番待ち */

static u8 ring_h(void) { return (u8)(g_ring_rows * ROW_H); }
static u8 ring_top(void) { return (u8)(g_ring_y0 + g_ring_b); }

/* 輪の行 rl から h 行を、表の行 dy へ写す帯を並べる（輪の 255 行目を越えるところで 2 つに分ける） */
static void to_front(u8 rl, u8 dy, u8 h)
{
    u16 first = (u16)(256 - rl);
    if (h > first) {
        q_sy[q_n] = rl; q_dy[q_n] = dy; q_h[q_n++] = (u8)first;
        dy = (u8)(dy + first); h = (u8)(h - first); rl = 0;
    }
    q_sy[q_n] = rl; q_dy[q_n] = dy; q_h[q_n++] = h;
}

/* VDP が空いていれば、並べた帯を 1 本渡す（待たない） */
static void pump(void)
{
    if (q_i < q_n && !vdp_busy()) { vdp_copy(vdp_p1(q_sy[q_i]), q_dy[q_i], q_h[q_i]); q_i++; }
}

FAR(u8, ring_begin, (u8 down, u8 bg))
{
    u8 top, i;
    if (!g_ring_ok || g_ring_y0 != g_ringq_y0 || g_ring_rows != g_ringq_rows) {
        g_ring_y0 = g_ringq_y0;                      /* 表の範囲を輪へ（窓の上端を 16 の倍数にする） */
        g_ring_rows = g_ringq_rows;
        g_ring_b = (u8)(32 - g_ring_y0);             /* 窓の上端を輪の 32 行目に */
        vdp_copy(g_ring_y0, vdp_p1(32), ring_h());
        g_ring_ok = 1;
        g_ring_dirty = 0;
    }
    top = ring_top();
    for (i = 0; g_ring_dirty; i++, g_ring_dirty >>= 1)            /* 表で描き直した行を輪へ */
        if (g_ring_dirty & 1) vdp_copy((u16)(g_ring_y0 + i * ROW_H), vdp_p1((u8)(top + i * ROW_H)), ROW_H);
    i = down ? (u8)(top + ring_h()) : (u8)(top - ROW_H);
    vdp_fill(0, vdp_p1(i), SCREEN_W, ROW_H, bg);    /* 新しい行の場所（窓のすぐ外。まだ見えない） */
    vdp_wait_cmd();                                  /* ★呼んだ側は、この行にページ 1 の字を描く（VDP を待たずに書く） */
    return i;
}

FAR(void, ring_end, (u8 down))
{
    u8 top = ring_top(), h = ring_h(), y1 = (u8)(g_ring_y0 + h), k;
    u8 slot = down ? (u8)(top + h) : (u8)(top - ROW_H);
    q_n = q_i = 0;
    to_front(slot, down ? (u8)(y1 - ROW_H) : g_ring_y0, ROW_H);
    if (down) to_front((u8)(top + ROW_H), g_ring_y0, (u8)(h - ROW_H));
    else to_front(top, (u8)(g_ring_y0 + ROW_H), (u8)(h - ROW_H));
    /* ★表示を切り替えている間、VDP に触るのは VBLANK の直後だけにする。VDP を読む・書く間は割り込みを止めるので
     *   （R800 は VDP の I/O ごとに待たされ、1 回で行の何分の 1 にもなる）、境目の割り込みが遅れて 1 行ずれる */
    vdp_split_on(g_ring_y0, y1, g_ring_b);           /* 範囲は輪を見せる（表はこの後、裏で送る） */
    for (k = STEP; k <= ROW_H; k += STEP) {
        pump();
        vdp_wait_vsync();
        g_split_r23 = (u8)(down ? g_ring_b + k : g_ring_b - k);
    }
    g_ring_b = g_split_r23;
    for (;;) {                                       /* 表が送り終わってから、表示を表に戻す */
        pump();
        if (q_i >= q_n && !vdp_busy()) break;
        vdp_wait_vsync();
    }
    vdp_split_off();
}

/* 輪が使っていない、ページ 1 の 16 行（流れる文字の下書きに使う）。窓と、その上下の新しい行の場所を避ける */
FAR(u8, ring_free_y, (void))
{
    if (!g_ring_ok) return 0;
    return (u8)(ring_top() + ring_h() + ROW_H);
}
