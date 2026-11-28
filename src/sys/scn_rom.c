/* SPDX-License-Identifier: MIT */
/* scn_rom.c — シナリオの夜のバイトコードを窓 8000h に載せる（core/scn_vm.h の scn_night の MSX 版）。
 * 目次は SCN0 ページの中身の先頭: [夜の数][{ページ, 位置 u16} × 夜]。1 夜はページをまたがない */
#include "bank.h"
#include "../config.h"
#include "../core/doc.h"
#include "../core/request.h"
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

/* 文書の目次: 夜の目次の後ろに [文書の数 u16][{ページ, 位置 u16} × 文書]。1 つの文書はページをまたがない */
static const u8 *doc_dir(void)
{
    const u8 *top;
    bank_dataA(PAGE_SCN0);
    top = (const u8 *)(WIN_DATAA + PAGE_HDR_SIZE);
    return top + 1 + top[0] * 3;
}

void scn_doc_init(void)
{
    const u8 *d = doc_dir();
    g_doc_count = d[0];
}

const u8 *scn_doc(u8 i)
{
    const u8 *dir = doc_dir() + 2 + i * 3;
    u8 page = dir[0];
    u16 off = (u16)(dir[1] | (dir[2] << 8));
    bank_dataA((u8)(PAGE_SCN0 + page));
    return (const u8 *)(WIN_DATAA + PAGE_HDR_SIZE + off);
}

/* 依頼の表（k = 0）と結末の表（k = 1）: 文書の目次の後ろの {ページ, 位置}（tools/build_scn.py） */
static const u8 *table(u8 k)
{
    const u8 *d = doc_dir();
    const u8 *e = d + 2 + (d[0] | (d[1] << 8)) * 3 + k * 3;
    u8 page = e[0];
    u16 off = (u16)(e[1] | (e[2] << 8));
    bank_dataA((u8)(PAGE_SCN0 + page));
    return (const u8 *)(WIN_DATAA + PAGE_HDR_SIZE + off);
}

const u8 *scn_req(void) { return table(0); }
const u8 *scn_end(void) { return table(1); }
