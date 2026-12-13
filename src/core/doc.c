/* SPDX-License-Identifier: MIT */
/* doc.c — 文書の見え方の判定と行の取り出し。文書は種類ごとに日時の順に並んでいる（build_doc.py）。
 * 見えるのは「見え始める夜と時刻を過ぎた」かつ「条件を満たす」もの */
#include "doc.h"
#include "save.h"

u8 scn_cond(const u8 *p);       /* scn_vm.c の条件の評価（同じ式の形） */

static u16 rd16(const u8 *p) { return (u16)(p[0] | (p[1] << 8)); }

u16 doc_word(u8 i, u8 at) { return rd16(scn_doc(i) + at); }
u8 doc_byte(u8 i, u8 at) { return scn_doc(i)[at]; }
u16 doc_rows(u8 i) { return doc_word(i, DH_NROWS); }

u8 doc_visible(u8 i)
{
    const u8 *d = scn_doc(i);
    u8 n = d[DH_NIGHT];
    u16 c;
    if (n == DOC_REPORT) return (u8)(g_save.rpt_night[d[DH_MIN]] != 0);   /* 依頼の報告: 届いたら見える */
    if (n > g_save.night || (n == g_save.night && rd16(d + DH_MIN) > g_save.clock)) return 0;
    c = rd16(d + DH_COND);
    return (u8)(!c || scn_cond(d + c));
}

/* 届いた日時（夜と分を 1 つの数に）。依頼の報告は、実際に届いた時刻 */
u16 doc_when(u8 i)
{
    const u8 *d = scn_doc(i);
    if (d[DH_NIGHT] == DOC_REPORT) return (u16)(g_save.rpt_night[d[DH_MIN]] * 2048u + g_save.rpt_min[d[DH_MIN]]);
    return (u16)(d[DH_NIGHT] * 2048u + rd16(d + DH_MIN));
}

u8 doc_list(u8 kind, u8 group, u8 *out, u8 max)
{
    u8 i = g_doc_count, n = 0, k;
    while (i-- && n < max) {
        const u8 *d = scn_doc(i);
        if (d[DH_KIND] != kind || (group != 0xFF && d[DH_GROUP] != group)) continue;
        if (!doc_visible(i)) continue;
        out[n] = i;                                 /* 新しい順に差し込む（報告は届いた時刻で並ぶ） */
        for (k = n++; k && doc_when(out[k - 1]) < doc_when(out[k]); k--) {
            u8 t = out[k]; out[k] = out[k - 1]; out[k - 1] = t;
        }
    }
    return n;
}

u8 doc_page(u8 site, u8 page)
{
    u8 i = g_doc_count;
    while (i--) {
        const u8 *d = scn_doc(i);
        if (d[DH_KIND] == DK_PAGE && d[DH_GROUP] == site && d[DH_NO] == page && doc_visible(i)) return i;
    }
    return DOC_NONE;
}

void doc_row(u8 i, u16 k, DocRow *r)
{
    const u8 *p = scn_doc(i) + DH_SIZE + k * 6;
    r->text = rd16(p);
    r->color = p[2]; r->col = (u8)(p[3] & ~DC_CONT); r->attr = p[4]; r->arg = p[5];
    if (r->attr & DA_CLUE) g_save.clues[r->arg >> 3] |= (u8)(1 << (r->arg & 7));
}

/* 元の 1 行（折り返した行のまとまり）。メモ帳へ写すのも、手がかりを見るのも、このまとまりごと（DECISIONS #72） */
u16 doc_unit(u8 i, u16 k, u8 *n)
{
    const u8 *c = scn_doc(i) + DH_SIZE + 3;        /* 各行の桁の欄 */
    u16 rows = doc_rows(i), e;
    while (k && (c[k * 6] & DC_CONT)) k--;
    for (e = (u16)(k + 1); e < rows && (c[e * 6] & DC_CONT); e++) ;
    *n = (u8)(e - k);
    return k;
}

u32 doc_counter(u8 i)
{
    const u8 *d = scn_doc(i);
    u32 v = (u32)rd16(d + DH_COUNTER) | ((u32)rd16(d + DH_COUNTER + 2) << 16);
    u8 site = d[DH_GROUP];
    v += (u32)d[DH_CINC] * (u8)(g_save.night - d[DH_NIGHT]);
    if (site >= 1 && site <= NPC_MAX) v += g_save.visits[site - 1];
    return v;
}

/* 結果を g_doclist に入れる入口（一覧の画面が使う） */
u8 doc_list_tmp(u8 kind, u8 group)
{
    return doc_list(kind, group, g_doclist, DOCLIST_MAX);
}
