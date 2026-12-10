/* SPDX-License-Identifier: MIT */
/* ending.c — 結末の判定（tools/build_end.py の表）。提出の画面（ui/verdict.c）がカウンタ N_V* に答えを入れ、
 * ここで添えた証拠を数えてから、表を上から見て最初に合った結末を選ぶ（乱数は使わない）。
 * 「真実と証明は別」: 正しく推理しても、強い証拠と託す相手が揃わなければ逮捕に届かない（仕様 §9） */
#include "ending.h"
#include "save.h"
#include "../far.h"
#include "../data/scn_ids.h"

u8 scn_cond(const u8 *p);
u8 talk_count(void);

/* 第 1 夜を一度も発言しないまま終えたか（作者の決定 DECISIONS #67）。そうなら F_N1_LURK を立てて 1 を返す。
 * 呼ぶ側（ui/popup.c の disconnect_run）は、次の夜へ進まずに結末へ。結末の表の LURKER（最後の受け皿）に当たる */
FAR(u8, ending_lurk, (void))
{
    if (g_save.night != 1 || talk_count()) return 0;
    g_save.flags[F_N1_LURK >> 3] |= (u8)(1 << (F_N1_LURK & 7));
    return 1;
}

static u16 rd16(const u8 *p) { return (u16)(p[0] | (p[1] << 8)); }
static const u8 *strong_at(const u8 *t) { return t + 1 + t[0] * 4; }

FAR(u8, ending_count, (void)) { return scn_end()[0]; }

FAR(u8, ending_strong, (u8 clue))
{
    const u8 *s = strong_at(scn_end());
    u8 i;
    for (i = 0; i < s[0]; i++) if (s[1 + i] == clue) return 1;
    return 0;
}

FAR(u8, ending_eval, (void))
{
    const u8 *t;
    u8 i, k, c, strong = 0, ev = 0, seen[EV_MAX];
    for (i = 0; i < EV_MAX; i++) {
        c = g_save.counters[N_VE1 + i];
        seen[i] = 0xFF;
        if (!c || c == 0xFF) continue;                 /* 0 = 添えていない / FFh = 手がかりの無い行 */
        c--;
        for (k = 0; k < i; k++) if (seen[k] == c) break;
        if (k < i) continue;                           /* 同じ手がかりを 2 度添えても 1 件 */
        seen[i] = c;
        ev++;
        if (ending_strong(c)) strong++;
    }
    g_save.counters[N_VSTRONG] = strong;
    g_save.counters[N_VEV] = ev;
    t = scn_end();
    for (i = 0; i < t[0]; i++) {
        u16 co = rd16(t + 1 + i * 4);
        t = scn_end();
        if (!co || scn_cond(t + co)) return i;
    }
    return END_NONE;
}

FAR(u16, ending_lines, (u8 which))
{
    const u8 *t = scn_end();
    const u8 *s = strong_at(t);
    if (which == 0xFE) return rd16(s + 1 + s[0]);
    if (which == 0xFD) return rd16(s + 3 + s[0]);
    return rd16(t + 3 + which * 4);
}
