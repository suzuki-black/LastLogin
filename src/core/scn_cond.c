/* SPDX-License-Identifier: MIT */
/* scn_cond.c — シナリオと文書の条件の評価（逆ポーランドの小さなスタック機械。tools/build_scn.py の cond）。
 * 実行器（バンク 5）と文書・過去ログ（バンク 8）の両方から呼ぶので、カーネルに置く。消えた人物の判定も同じ理由でここ */
#include "save.h"
#include "scn_ops.h"
#include "request.h"

/* 条件の命令（build_scn.py の COND と揃える） */
#define C_FLAG 1
#define C_NOT 2
#define C_AND 3
#define C_OR 4
#define C_COUNT 5
#define C_CONST 6
#define C_CLUE 7
#define C_TRUST 8
#define C_GE 9
#define C_LT 10
#define C_EQ 11
#define C_NE 12
#define C_GT 13
#define C_LE 14

static u8 bit(const u8 *bits, u8 n) { return (u8)((bits[n >> 3] >> (n & 7)) & 1); }

/* 主人公が発言した回数（全部の夜で選んだ発言の数）。顔なじみの度合い（DECISIONS #67）。依頼の表の talked と、第 1 夜に
 * 一度も発言しなかったときの結末（core/ending.c の ending_lurk）が使う */
u8 talk_count(void)
{
    u8 n = 0, i, k, v;
    for (i = 0; i < NIGHT_MAX; i++)
        for (k = 0; k < CHOICE_MAX / 2; k++) {
            v = g_save.chosen[i][k];
            if (v & 0x0F) n++;
            if (v & 0xF0) n++;
        }
    return n;
}

static u8 cmp(u8 op, u8 a, u8 b)
{
    switch (op) {
    case C_GE: return (u8)(a >= b);
    case C_LT: return (u8)(a < b);
    case C_EQ: return (u8)(a == b);
    case C_NE: return (u8)(a != b);
    case C_GT: return (u8)(a > b);
    default:   return (u8)(a <= b);
    }
}

u8 scn_cond(const u8 *p)
{
    u8 st[8], sp = 0, op;
    while ((op = *p++) != 0xFF && sp < 8) {
        switch (op) {
        case C_FLAG:  st[sp++] = bit(g_save.flags, *p++); break;
        case C_CLUE:  st[sp++] = bit(g_save.clues, *p++); break;
        case C_COUNT: st[sp++] = g_save.counters[*p++]; break;
        case C_TRUST: st[sp++] = g_save.trust[(u8)((*p ? *p : g_req_target) - 1)]; p++; break;   /* 0 = 依頼の相手 */
        case C_GONE:  st[sp++] = (u8)(g_save.gone_night[(u8)(*p++ - 1)] != 0); break;
        case C_TALKED: st[sp++] = talk_count(); break;
        case C_CONST: st[sp++] = *p++; break;
        case C_NOT:   st[sp - 1] = (u8)!st[sp - 1]; break;
        default:
            if (sp < 2) return 0;
            sp--;
            st[sp - 1] = op == C_AND ? (u8)(st[sp - 1] && st[sp]) : op == C_OR ? (u8)(st[sp - 1] || st[sp])
                                                                 : cmp(op, st[sp - 1], st[sp]);
        }
    }
    return (u8)(sp && st[sp - 1]);
}


/* その時刻にはもう消えているか（消えた夜のその分から先） */
u8 vm_gone(u8 npc, u8 night, u16 time)
{
    u8 n = g_save.gone_night[npc - 1];
    return (u8)(n && (night > n || (night == n && time >= g_save.gone_min[npc - 1])));
}
