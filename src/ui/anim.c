/* SPDX-License-Identifier: MIT */
/* anim.c — ページの飾りの動き。流れる文字は、文字の帯を一度だけ裏（ページ 1）に描き、VDP の矩形の写し（HMMM）で
 * 2 フレームごとに 4 ドットずつ左へずらして表に写す。CPU は毎回数バイトのコマンドを書くだけ。
 * 帯の置き場: ステータスバーの 1 本は表（ページ 0）の見えない 212〜227 行（240 行から下はスプライトの表）。
 * ページの中の 1 本は裏（ページ 1）の、行を滑らかに送る輪（ring.c）が使っていない 16 行（輪が無ければ 0〜15）。
 * 輪が送るときにこの帯を上書きすることがあるが、読む画面は送るたびに流し直す（view.c の rescan）。
 * 画像は ROM のページ ART から 1 段（16 行）ずつ CPU で書く */
#include "anim.h"
#include "../far.h"
#include "../ram.h"
#include "../config.h"
#include "../data/rompages.h"
#include "../sys/vdp.h"
#include "../sys/text.h"
#include "../sys/bank.h"
#include "ring.h"

#define STEP      4             /* 1 回に動くドット（HMMM は 2 ドット単位） */
#define EVERY     2             /* 何フレームに 1 回動くか */
#define FLIP      32            /* 画像の絵を差し替える間隔（フレーム） */
static u16 strip[2];           /* 帯の VDP の y（ページ 1 なら 256 を足してある） */

FAR(void, anim_start, (u8 k))
{
    Marquee *m = &g_mq[k];
    strip[k] = k == MQ_STATUS ? 212 : vdp_p1(ring_free_y());
    vdp_fill(0, strip[k], SCREEN_W, ROW_H, m->bg);
    vdp_fill(0, m->dy, SCREEN_W, ROW_H, m->bg);
    vdp_wait_cmd();
    g_gpage = (u8)(strip[k] >> 8);
    txt_id(0, (u8)strip[k], m->text, m->fg, m->bg);
    g_gpage = 0;
    m->w = (u16)(txt_width(txt_ptr(m->text)) * 8);
    m->pos = SCREEN_W;
    m->on = 1;
}

FAR(void, anim_stop, (void)) { g_mq[0].on = g_mq[1].on = 0; }

/* 1 本を 1 歩: 帯のうち画面に入るところだけを写し、文字の後ろに残った 4 ドットを地の色で消す */
static void step(u8 k)
{
    Marquee *m = &g_mq[k];
    s16 end;
    m->pos -= STEP;
    if (m->pos + (s16)m->w <= 0) m->pos = SCREEN_W;
    if (m->pos >= 0) {
        u16 n = (u16)(SCREEN_W - m->pos);
        if (n > m->w) n = m->w;
        if (n) vdp_hmmm(0, strip[k], (u16)m->pos, m->dy, n, ROW_H);
    } else {
        vdp_hmmm((u16)-m->pos, strip[k], 0, m->dy, (u16)(m->w + m->pos), ROW_H);
    }
    end = (s16)(m->pos + (s16)m->w);
    if (end >= 0 && end < SCREEN_W) vdp_fill((u16)end, m->dy, STEP, ROW_H, m->bg);
}

FAR(u8, anim_tick, (void))
{
    g_anim_frames++;
    if (!(g_anim_frames % EVERY)) {
        if (g_mq[0].on) step(0);
        if (g_mq[1].on) step(1);
    }
    if (g_anim_frames % FLIP) return 0;
    g_anim_phase ^= 1;
    return 1;
}

/* ART0 の先頭: [画像の数][{ページ, 位置 u16, 幅（バイト）, 高さ, 枚数} × 画像]（tools/build_art.py） */
FAR(void, anim_image, (u8 id, u8 slice))
{
    const u8 *e;
    u8 page, wb, h, nf;
    u16 off;
    bank_dataB(PAGE_ART0);
    e = (const u8 *)(WIN_DATAB + PAGE_HDR_SIZE + 1 + id * 6);
    page = e[0]; off = (u16)(e[1] | (e[2] << 8)); wb = e[3]; h = e[4]; nf = e[5];
    if (nf > 1 && g_anim_phase) off += (u16)wb * h;
    off += (u16)slice * ROW_H * wb;
    bank_dataB((u8)(PAGE_ART0 + page));
    g_gx = (u8)(g_gx * 4);
    g_rect_w = wb;
    g_rect_h = ROW_H;
    vdp_rect((const u8 *)(WIN_DATAB + PAGE_HDR_SIZE + off));
}
