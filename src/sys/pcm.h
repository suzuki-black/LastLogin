/* SPDX-License-Identifier: MIT */
/* pcm.h — turboR の PCM 再生。素材の表は tools/gen_pcm.py が src/data/pcm_data.h に出す */
#ifndef SYS_PCM_H
#define SYS_PCM_H
#include "../types.h"
u8 pcm_play_raw(u8 first_page, u16 length, u8 rate);   /* キーで打ち切ったら 1。再生中は割り込みも BGM も止まる */
u8 pcm_play(u8 id);                                    /* PCM_*（src/data/pcm_data.h）。長い音は BGM を止めて流す */
u8 pcm_ctrl(void);                                     /* A5h の値（診断用） */
#endif
