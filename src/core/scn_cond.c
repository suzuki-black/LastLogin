/* SPDX-License-Identifier: MIT */
/* scn_cond.c — シナリオと文書の条件の評価（逆ポーランドの小さなスタック機械。tools/build_scn.py の cond）。
 * 実行器（バンク）と文書（カーネル）の両方から呼ぶので、カーネルに置く */
#include "save.h"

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
        case C_TRUST: st[sp++] = g_save.trust[(u8)(*p++ - 1)]; break;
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

