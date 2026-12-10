/* SPDX-License-Identifier: MIT */
/* request.c — 依頼と突きつけの解決（tools/build_req.py の表）。頼んだ時に表を上から見て最初に合った行を選び、
 * 報告が届く時刻を決めて g_save.req に積む。届いた時に報告のメールを「届いた」にし、効果を出す。
 * チャットで頼むと部屋の全員に見え（表の via = chat の行で、犯人の警戒などを表す）、メールで頼むと
 * 相手にしか見えないが、返事は早くても次の夜の始め（仕様 §7.2）。表に無い組み合わせは、その人の断りのメールが
 * すぐ届く（3 種のどれかは依頼の種類で決まる）。突きつけが外れたら、その人の信頼度が 1 下がり「流す」メールが届く */
#include "request.h"
#include "save.h"
#include "scn_vm.h"
#include "scn_ops.h"
#include "../far.h"

u8 scn_cond(const u8 *p);

#define DK_NOW 0
#define DK_MIN 1
#define DK_NIGHT 2
#define ROW_SIZE 11             /* 結果の行（build_req.py: 種類・人物・経路・条件・遅れ・報告・効果） */
#define CONTRA_SIZE 7
#define NEXT_NIGHT_MIN NIGHT_START_MIN   /* 次の夜の始め: 接続した時点で届く */

static u16 rd16(const u8 *p) { return (u16)(p[0] | (p[1] << 8)); }

/* 表の区切りを歩いて、各部分の先頭を求める */
static const u8 *rows_at(const u8 *t) { return t + 1 + t[0] * 6; }
static const u8 *contra_at(const u8 *t) { const u8 *r = rows_at(t); return r + 1 + r[0] * ROW_SIZE; }
static const u8 *reports_at(const u8 *t) { const u8 *c = contra_at(t); return c + 1 + c[0] * CONTRA_SIZE; }

FAR(u8, req_types, (void)) { return scn_req()[0]; }
FAR(u16, req_label, (u8 t)) { return rd16(scn_req() + 1 + t * 6); }
FAR(u16, req_ask, (u8 t)) { return rd16(scn_req() + 3 + t * 6); }

FAR(u8, req_avail, (u8 t, u8 npc))
{
    const u8 *b = scn_req();
    u16 c = rd16(b + 5 + t * 6);
    if (t >= REQ_TYPE_MAX || (g_save.asked[t] & (1 << (npc - 1)))) return 0;
    g_req_target = npc;
    return (u8)(!c || scn_cond(b + c));
}

/* 表の経路の欄に合うか（0 = 何でも。ささやきは、相手にしか見えないのでメールの行にも合う） */
static u8 via_ok(u8 v) { return (u8)(!v || v == g_req_via || (g_req_via == VIA_WHISPER && v == VIA_MAIL)); }

static void push(u8 kind, u8 idx, u8 npc, u8 night, u16 at)
{
    u8 i;
    for (i = 0; i < REQ_PENDING_MAX; i++) {
        PendingReq *q = &g_save.req[i];
        if (q->kind) continue;
        q->kind = kind; q->idx = idx; q->npc = npc; q->night = night; q->at = at;
        return;
    }
}

/* 届く時刻。メールで頼んだら、早くても次の夜の始め */
static void due(u8 dk, u16 dv, u8 *night, u16 *at)
{
    *night = g_save.night;
    *at = g_save.clock;
    if (dk == DK_MIN) *at += dv;
    if (dk == DK_NIGHT) { *night += (u8)dv; *at = NEXT_NIGHT_MIN; }
    if (g_req_via == VIA_MAIL && *night == g_save.night) { (*night)++; *at = NEXT_NIGHT_MIN; }
}

static void refuse(u8 kind, u8 npc, u8 k)
{
    const u8 *b = scn_req(), *r = reports_at(b);
    u8 rep = kind ? r[1 + r[0] + NPC_MAX * 3 + npc - 1] : r[1 + r[0] + (npc - 1) * 3 + k % 3];
    u8 night;
    u16 at;
    due(DK_NOW, 0, &night, &at);
    if (rep != REQ_NONE) push(PK_REPORT, rep, npc, night, at);
}

FAR(void, req_make, (u8 t, u8 npc))
{
    const u8 *b = scn_req(), *r = rows_at(b);
    u8 i, n = r[0];
    g_save.asked[t] |= (u8)(1 << (npc - 1));
    g_req_target = npc;
    for (i = 0, r++; i < n; i++, r += ROW_SIZE) {
        u16 c = rd16(r + 3);
        u8 night;
        u16 at;
        if ((r[0] != t && r[0] != 0xFF) || (r[1] && r[1] != npc) || !via_ok(r[2])) continue;   /* FFh = どの依頼でも */
        if (c && !scn_cond(b + c)) continue;
        due(r[5], rd16(r + 6), &night, &at);
        push(PK_RESULT, i, npc, night, at);
        if (r[0] == 0xFF) g_save.asked[t] &= (u8)~(1 << (npc - 1));   /* 「まだよく知らない」で断られたのは、顔なじみになってから頼み直せる */
        return;
    }
    refuse(0, npc, t);
}

FAR(void, contra_make, (u8 a, u8 c))
{
    const u8 *b = scn_req(), *r = contra_at(b);
    u8 i, n = r[0], npc = g_req_target, night;
    u16 at;
    for (i = 0, r++; i < n; i++, r += CONTRA_SIZE) {
        if (!((r[0] == a && r[1] == c) || (r[0] == c && r[1] == a))) continue;
        if ((r[2] && r[2] != npc) || !via_ok(r[3])) continue;
        due(DK_NOW, 0, &night, &at);
        push(PK_CONTRA, i, npc, night, at);
        return;
    }
    if (g_save.trust[npc - 1]) g_save.trust[npc - 1]--;    /* 外れた: 流される（仕様 §8.2） */
    refuse(1, npc, 0);
}

/* 報告のメールを「届いた」にする */
static void deliver(u8 rep, u8 night, u16 at)
{
    if (rep == REQ_NONE || rep >= REPORT_MAX) return;
    g_save.rpt_night[rep] = night;
    g_save.rpt_min[rep] = at;
}

static void resolve(const PendingReq *q)
{
    const u8 *b = scn_req();
    const u8 *r;
    g_req_target = q->npc;
    if (q->kind == PK_REPORT) { deliver(q->idx, g_save.night, g_save.clock); return; }
    if (q->kind == PK_RESULT) {
        r = rows_at(b) + 1 + q->idx * ROW_SIZE;
        deliver(r[8], g_save.night, g_save.clock);
        if (rd16(r + 9)) vm_exec(b + rd16(r + 9), g_save.clock);
        return;
    }
    r = contra_at(b) + 1 + q->idx * CONTRA_SIZE;
    deliver(r[4], g_save.night, g_save.clock);
    if (rd16(r + 5)) vm_exec(b + rd16(r + 5), g_save.clock);
}

void req_tick(void)
{
    u8 i;
    for (i = 0; i < REQ_PENDING_MAX; i++) {
        PendingReq *q = &g_save.req[i];
        if (!q->kind || q->night > g_save.night || (q->night == g_save.night && q->at > g_save.clock)) continue;
        resolve(q);
        q->kind = 0;
    }
}

u8 req_report_of(u8 doc)
{
    const u8 *r = reports_at(scn_req());
    u8 i;
    for (i = 0; i < r[0]; i++) if (r[1 + i] == doc) return i;
    return REQ_NONE;
}
