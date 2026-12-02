/* SPDX-License-Identifier: MIT */
/* main.c — 起動後の初期化と画面ループ。crt0 の boot_main から呼ばれ、戻らない */
#include "ram.h"
#include "config.h"
#include "data/rompages.h"
#include "sys/bank.h"
#include "sys/vdp.h"
#include "sys/bgmdrv.h"
#include "sys/psg.h"
#include "sys/pointer.h"
#include "ui/screen.h"
#include "ui/savedisk.h"
#include "core/doc.h"
#include "data/screens.h"

/* ページ HOTCODE を RAM の HOT_ADDR へ写す（MEMORY_MAP の hot: 行, 前作 DECISIONS #72）。窓 A だけを使う */
static void hot_load(void)
{
    const u8 *src = (const u8 *)0x8010;
    u8 *dst = (u8 *)HOT_ADDR;
    u16 i;
    bank_dataA(PAGE_HOTCODE);
    for (i = 0; i < HOT_CAP; i++) dst[i] = src[i];
}

void main(void)
{
    hot_load();              /* RAM で実行するコード（VDP・文字・PCM）を写す（★それらを使う何よりも先に） */
    g_glut_fg = 0xFF;        /* 文字の色の表はまだ作っていない */
    vdp_init_screen7();
    vdp_split_install();     /* H.KEYI（走査線割り込み。チャットのログの滑らかな送り） */
    ptr_init();
    bgm_install();
    psg_init();
    scn_doc_init();
    savedisk_boot();
    screen_change(&scr_title);
    g_boot_magic = BOOT_MAGIC;
    screen_run();
}
