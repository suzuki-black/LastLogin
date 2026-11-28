/* SPDX-License-Identifier: MIT */
/* scn_rom.c — シナリオの夜のバイトコードを窓 8000h に載せる（core/scn_vm.h の scn_night の MSX 版）。
 * 目次は SCN0 ページの中身の先頭: [夜の数][{ページ, 位置 u16} × 夜]。1 夜はページをまたがない */
#include "bank.h"
#include "../config.h"
#include "../core/scn_vm.h"
#include "../data/rompages.h"

const u8 *scn_night(u8 night)
{
    const u8 *dir;
    u8 page;
    u16 off;
    bank_dataA(PAGE_SCN0);
    dir = (const u8 *)(WIN_DATAA + PAGE_HDR_SIZE + 1 + (night - 1) * 3);
    page = dir[0];
    off = (u16)(dir[1] | (dir[2] << 8));
    bank_dataA((u8)(PAGE_SCN0 + page));
    return (const u8 *)(WIN_DATAA + PAGE_HDR_SIZE + off);
}
