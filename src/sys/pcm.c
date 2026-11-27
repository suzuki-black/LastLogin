/* SPDX-License-Identifier: MIT */
/* pcm.c — PCM 再生の入口。長い音は BGM を黙らせてから流し、短い音（打鍵・クリック）は BGM を止めない
 * （割り込みを落としたぶんのテンポは bgmdrv.c が時計で追いつく）。流す本体は pcm_asm.s（RAM で実行）。 */
#include "pcm.h"
#include "bgmdrv.h"
#include "../ram.h"
#include "../config.h"
#include "../data/rompages.h"
#include "../data/pcm_data.h"

__sfr __at 0xA5 pcm_ctrl_port;

u8 pcm_run(void);

#define SHORT_TICKS 4800u       /* 約 0.3 秒（15.7kHz のカウンタで数えた長さ）。これ以下は BGM を止めない */

typedef struct { u8 page; u16 ofs; u16 len; u8 rate; } PcmEntry;   /* ofs はページの中身の先頭から */
static const PcmEntry pcm_table[PCM_COUNT] = { PCM_TABLE };

static u8 run(u8 page, u16 ofs, u16 length, u8 rate)
{
    g_pcm_page = page;
    g_pcm_ptr = (u16)(WIN_DATAB + PAGE_HDR_SIZE + ofs);
    g_pcm_len = length;
    g_pcm_rate = rate;
    return pcm_run();
}

u8 pcm_play_raw(u8 first_page, u16 length, u8 rate)
{
    return run(first_page, 0, length, rate);
}

u8 pcm_play(u8 id)
{
    const PcmEntry *e;
    u8 hold, r;
    if (!id || id > PCM_COUNT || g_pcm_off) return 0;
    e = &pcm_table[id - 1];
    hold = (u8)(e->len > SHORT_TICKS / e->rate);
    if (hold) bgm_hold();
    r = run((u8)(PAGE_PCM0 + e->page), e->ofs, e->len, e->rate);
    if (hold) bgm_release();
    return r;
}

u8 pcm_ctrl(void) { return pcm_ctrl_port; }
