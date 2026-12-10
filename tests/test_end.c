/* SPDX-License-Identifier: MIT */
/* test_end.c — 結末の判定（core/ending.c）を本物の表（data/ending.txt → build/scn0.bin）で確かめる。
 * 証拠の数え方（同じ手がかりは 1 件・手がかりの無い行は数えない）と、代表的な答えがそれぞれの結末に着くこと。
 * 結末の番号は data/ending.txt の並び（SCENARIO.md §5 の順） */
#include <string.h>
#include "check.h"
#include "core/save.h"
#include "core/ending.h"
#include "data/scn_ids.h"

enum { ARREST, ESCAPE, WRONG, STAGED, ACCIDENT, ONLY, UNPROVEN };

static void set_flag(int f) { g_save.flags[f >> 3] |= (u8)(1 << (f & 7)); }

/* 正しい答え（1 人目 まろん・2 人目 ハル・事故・責任はハル）と、託す相手・証拠 3 件 */
static void answer(u8 to, u8 e1, u8 e2, u8 e3)
{
    save_new(&g_save);
    g_save.counters[N_V1] = NPC_MARON;
    g_save.counters[N_V2] = NPC_HARU;
    g_save.counters[N_V3] = V_ACCIDENT;
    g_save.counters[N_V4] = NPC_HARU;
    g_save.counters[N_VTO] = to;
    g_save.counters[N_VE1] = e1;
    g_save.counters[N_VE2] = e2;
    g_save.counters[N_VE3] = e3;
    g_save.trust[NPC_YUKI - 1] = 7;
}

#define S1 (C_FAKE_ADMIN_MAIL + 1)
#define S2 (C_HARU_MAILHOST + 1)
#define S3 (C_HARU_SAYS_HE + 1)
#define WEAK (C_YUKI_TRAIN + 1)

int main(void)
{
    CHECK(ending_count() == 8);                      /* 仕様 §9 の 7 つ＋第 1 夜に黙って去る（DECISIONS #67） */
    CHECK(ending_strong(C_FAKE_ADMIN_MAIL) && !ending_strong(C_YUKI_TRAIN));

    /* 証拠の数え方 */
    answer(NPC_YUKI, S1, S1, 0xFF);
    ending_eval();
    CHECK(g_save.counters[N_VSTRONG] == 1 && g_save.counters[N_VEV] == 1);
    answer(NPC_YUKI, S1, WEAK, 0);
    ending_eval();
    CHECK(g_save.counters[N_VSTRONG] == 1 && g_save.counters[N_VEV] == 2);

    /* 真犯人逮捕: 正しい答え・強い証拠 3 件・信頼できる人に託す・犯人が警戒していない */
    answer(NPC_YUKI, S1, S2, S3);
    CHECK(ending_eval() == ARREST);
    g_save.trust[NPC_YUKI - 1] = 5;                    /* 信頼が足りない → 証明できない */
    CHECK(ending_eval() == UNPROVEN);

    /* 同じ答えでも、犯人が警戒していれば逃げられる */
    answer(NPC_YUKI, S1, S2, S3);
    set_flag(F_HARU_ALERT);
    CHECK(ending_eval() == ESCAPE);
    answer(V_TO_ALL, S1, S2, S3);
    CHECK(ending_eval() == ESCAPE);

    /* 証拠が弱い → 事故として処理される */
    answer(NPC_YUKI, S1, WEAK, 0);
    CHECK(ending_eval() == ACCIDENT);

    /* 本人にだけ言う */
    answer(V_TO_ONLY, 0, 0, 0);
    CHECK(ending_eval() == ONLY);

    /* 誤認逮捕・自作自演 */
    answer(NPC_YUKI, S1, WEAK, 0);
    g_save.counters[N_V4] = NPC_KEIBU;
    CHECK(ending_eval() == WRONG);
    answer(NPC_YUKI, 0, 0, 0);
    g_save.counters[N_V3] = V_STAGED;
    CHECK(ending_eval() == STAGED);

    /* 何も答えずに切断した */
    save_new(&g_save);
    CHECK(ending_eval() == UNPROVEN);

    CHECK_DONE("end");
    return 0;
}
