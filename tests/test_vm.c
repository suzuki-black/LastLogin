/* SPDX-License-Identifier: MIT */
/* test_vm.c — シナリオの実行器（core/scn_vm.c）を本物の第 1 夜（build/scn0.bin）で回す。
 * 同じ選び方なら同じ結果（憲法 2）、選択肢の効果、黙っていたとき、手がかり、夜の終わりまで落ちないこと */
#include <string.h>
#include "check.h"
#include "core/scn_vm.h"
#include "core/save.h"
#include "data/scn_ids.h"

/* 23:00 から 2 分ずつリロードし、選択肢が出たら pick[i]（0 = 黙る）を選ぶ。行の数を返す */
static int play(const u8 *pick, unsigned *rows)
{
    int choices = 0;
    *rows = 0;
    save_new(&g_save);
    g_save.night = 1;
    vm_start(1);
    for (g_save.clock = 23 * 60; g_save.clock < g_vm.end; g_save.clock += 2) {
        vm_reload();
        *rows += g_vm.log_new;
        g_vm.log_new = 0;
        if (vm_choice_n()) {
            CHECK(vm_choice_text(1) & 0x8000);
            if (pick[choices]) vm_choose(pick[choices]);
            choices++;
        }
    }
    vm_reload();
    return choices;
}

static int has_clue(int c) { return (g_save.clues[c >> 3] >> (c & 7)) & 1; }
static int has_flag(int f) { return (g_save.flags[f >> 3] >> (f & 7)) & 1; }

int main(void)
{
    static const u8 first[16] = { 1, 1, 1, 3, 1, 1 };
    static const u8 silent[16] = { 0 };
    static const u8 second[16] = { 2, 2, 2, 1, 2, 2 };
    unsigned rows, rows2;
    SaveData a;
    int n = play(first, &rows);
    CHECK(n == 6);                                     /* 第 1 夜の選択肢は 6 つ */
    CHECK(rows > 80);
    CHECK(has_clue(C_SHION_MAC) && has_clue(C_HARU_WATCH) && has_clue(C_KEN_PARENTS) && has_clue(C_SHION_CLAIM));
    CHECK(has_flag(F_N1_POLITE) && has_flag(F_N1_ASK_SHION) && has_flag(F_N1_EMPATHY) && !has_flag(F_N1_SILENT));
    CHECK(g_save.trust[NPC_SHION - 1] == 5 + 1 + 2);  /* 「それより、シオンさんは？」+1、「わかります」+2 */
    CHECK(g_save.trust[NPC_KEIBU - 1] == 6);
    CHECK(g_vm.members == (1 << (NPC_MUGI - 1)));      /* 最後はムギだけが残る */
    CHECK(g_save.chosen[0][0] == (1 | (1 << 4)));      /* 1 番目と 2 番目の選択肢で 1 を選んだ */
    CHECK(g_save.chosen[0][1] == (1 | (3 << 4)));
    a = g_save;
    /* 同じ選び方なら同じ結果 */
    play(first, &rows2);
    CHECK(rows == rows2 && memcmp(&a, &g_save, sizeof a) == 0);
    /* 黙っていると、黙っていたときの効果が出る */
    play(silent, &rows2);
    CHECK(has_flag(F_N1_SILENT) && !has_flag(F_N1_POLITE));
    CHECK(g_save.trust[NPC_SHION - 1] == 5 && g_save.chosen[0][0] == 0);
    /* 警部を疑うと信頼が下がり、条件つきの出来事（23:31 のシオンの自己紹介）は質問しなければ出る */
    play(second, &rows2);
    CHECK(has_flag(F_N1_DOUBT_KEIBU) && g_save.trust[NPC_KEIBU - 1] == 4);
    CHECK(has_clue(C_SHION_CLAIM));
    CHECK(g_save.trust[NPC_SHION - 1] == 5 + 1 - 1);
    /* 第 2 夜も始められる */
    g_save.night = 2;
    vm_start(2);
    g_save.clock = 23 * 60;
    vm_reload();
    CHECK(g_vm.log_n >= 2 && g_vm.members == (1 << (NPC_MUGI - 1)));
    CHECK_DONE("vm");
    return 0;
}
