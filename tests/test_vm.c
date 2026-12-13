/* SPDX-License-Identifier: MIT */
/* test_vm.c — シナリオの実行器（core/scn_vm.c）を本物の第 1 夜（build/scn0.bin）で回す。
 * 同じ選び方なら同じ結果（憲法 2）、選択肢の効果、黙っていたとき、手がかり、夜の終わりまで落ちないこと。
 * 過去ログの再生（core/replay.c）と文書（core/doc.c）も本物のデータで確かめる */
#include <string.h>
#include "check.h"
#include "core/scn_vm.h"
#include "core/save.h"
#include "core/doc.h"
#include "core/scn_ops.h"
#include "core/request.h"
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

static void test_replay(unsigned rows)
{
    LogRow r;
    unsigned k = 0;
    while (log_replay(1, (u16)k, &r)) k++;
    CHECK(k == rows);                                  /* チャットに出た行と同じ数（自分の発言と返事も） */
    CHECK(log_replay(1, 0, &r) && r.kind == LR_SYS && r.time == 23 * 60);   /* 最初は 23:00 の「入室しました」 */
    CHECK(log_replay(1, 1, &r) && r.kind == LR_SAY && r.spk == NPC_MUGI);   /* 次にムギ */
    {                                                  /* 発言に付いた手がかり: シオンの「Mac が爆弾」の発言は C_SHION_MAC */
        unsigned found = 0, none = 0, heads = 0;
        for (k = 0; k < rows; k++) {                   /* 手がかりは発言ごと（折り返した続きの行にも同じ手がかり）。数えるのは 1 行目 */
            u8 c = log_clue(1, (u16)k);
            CHECK(log_replay(1, (u16)k, &r));
            if (r.kind == LR_CONT) continue;
            heads++;
            if (c == C_SHION_MAC) { found++; CHECK(r.spk == NPC_SHION); }
            if (c == 0xFF) none++;
        }
        CHECK(found == 1 && none > heads - 10);
    }
}

static void test_night2(void)
{
    g_save.night = 2;
    vm_start(2);
    g_save.clock = 23 * 60;
    vm_reload();
    CHECK(g_vm.log_n >= 2);
    CHECK((g_save.opened & (1 << OPEN_MAIL)) && (g_save.opened & (1 << OPEN_BBS)) && (g_save.opened & (1 << OPEN_WEB)));
    CHECK(g_save.sites & (1 << (NPC_SHION - 1)));
}

static void test_docs(void)
{
    u8 list[64], n, i, top;
    u32 c2;
    u16 k;
    DocRow r;
    scn_doc_init();
    CHECK(g_doc_count > 40);
    save_new(&g_save);
    g_save.night = 2;                                  /* 第 2 夜の始め: ページは見え、夜の途中に届くメールはまだ */
    g_save.clock = 23 * 60;
    top = doc_page(NPC_SHION, 0);
    CHECK(top != DOC_NONE && doc_byte(top, DH_KIND) == DK_PAGE);
    n = doc_list(DK_MAIL, 0xFF, list, 64);
    g_save.clock = 26 * 60;
    CHECK(doc_list(DK_MAIL, 0xFF, list, 64) > n);
    n = doc_list(DK_POST, 0, list, 64);                /* 部屋の掲示板は新しい順 */
    CHECK(n >= 5);
    for (i = 1; i < n; i++) CHECK(doc_byte(list[i - 1], DH_NO) > doc_byte(list[i], DH_NO));
    c2 = doc_counter(top);                             /* カウンタは夜ごとに増え、自分が開くと 1 増える */
    g_save.night = 4;
    top = doc_page(NPC_SHION, 0);
    CHECK(doc_counter(top) >= c2);
    c2 = doc_counter(top);
    g_save.visits[NPC_SHION - 1]++;
    CHECK(doc_counter(top) == c2 + 1);
    memset(g_save.clues, 0, sizeof g_save.clues);    /* 手がかりの行を出すと得る（推奨環境 = C_SHION_MAC） */
    for (i = 0; i < g_doc_count; i++) {
        if (doc_byte(i, DH_KIND) != DK_PAGE || doc_byte(i, DH_GROUP) != NPC_SHION) continue;
        for (k = 0; k < doc_rows(i); k++) doc_row(i, k, &r);
    }
    CHECK(has_clue(C_SHION_MAC));
    for (i = 0; i < g_doc_count; i++) {                /* 元の 1 行のまとまり: k 行目を含み、メモ帳の 1 画面（出典 + 10 行）に収まる */
        u8 un;
        u16 h;
        for (k = 0; k < doc_rows(i); k++) {
            h = doc_unit(i, k, &un);
            CHECK(h <= k && k < h + un && un >= 1 && un <= 10);
        }
    }
}

/* 依頼: メールで頼むと次の夜の始めに報告が届く。同じ人に同じ依頼は 1 回だけ。表に無い組み合わせは断りがすぐ届く */
static unsigned reports(void)
{
    unsigned n = 0, i;
    for (i = 0; i < REPORT_MAX; i++) if (g_save.rpt_night[i]) n++;
    return n;
}

static void test_requests(void)
{
    u8 t, npc, made = 0, nt;
    unsigned before;
    save_new(&g_save);
    g_save.met = 0xFF;
    g_save.night = 5;
    vm_start(5);
    g_save.clock = 23 * 60;
    vm_reload();
    nt = req_types();
    CHECK(nt >= 12);
    before = reports();
    for (t = 0; t < nt && !made; t++)
        for (npc = 1; npc <= NPC_COUNT && !made; npc++)
            if (req_avail(t, npc)) {
                g_req_via = VIA_MAIL;
                req_make(t, npc);
                CHECK(!req_avail(t, npc));            /* 2 回目は並ばない */
                made = 1;
            }
    CHECK(made);
    g_save.clock = 25 * 60;
    vm_reload();
    CHECK(reports() == before);                        /* メールの返事はこの夜には来ない */
    g_save.night = 6;
    vm_start(6);
    g_save.clock = 23 * 60;
    vm_reload();
    CHECK(reports() == before + 1);                    /* 次の夜の始め（接続した時点）に届く */
}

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
    CHECK(g_save.trust[NPC_SHION - 1] == 3 + 1 + 2);  /* 初期値 3（data/npc.csv）＋「それより、シオンさんは？」+1、「わかります」+2 */
    CHECK(g_save.trust[NPC_KEIBU - 1] == 2 + 1);       /* 初期値 2 ＋「すごいですね」+1 */
    CHECK(g_vm.members == (1 << (NPC_MUGI - 1)));      /* 最後はムギだけが残る */
    CHECK(g_save.chosen[0][0] == (1 | (1 << 4)));      /* 1 番目と 2 番目の選択肢で 1 を選んだ */
    CHECK(g_save.chosen[0][1] == (1 | (3 << 4)));
    test_replay(rows);
    a = g_save;
    play(first, &rows2);                               /* 同じ選び方なら同じ結果 */
    CHECK(rows == rows2 && memcmp(&a, &g_save, sizeof a) == 0);
    play(silent, &rows2);                              /* 黙っていると、黙っていたときの効果が出る */
    CHECK(has_flag(F_N1_SILENT) && !has_flag(F_N1_POLITE));
    CHECK(g_save.trust[NPC_SHION - 1] == 3 && g_save.chosen[0][0] == 0);
    test_replay(rows2);
    play(second, &rows2);                              /* 警部を疑うと信頼が下がる。23:31 の自己紹介は質問しなければ出る */
    CHECK(has_flag(F_N1_DOUBT_KEIBU) && g_save.trust[NPC_KEIBU - 1] == 2 - 1);
    CHECK(has_clue(C_SHION_CLAIM));
    CHECK(g_save.trust[NPC_SHION - 1] == 3 + 1 - 1);
    test_night2();
    test_docs();
    test_requests();
    CHECK_DONE("vm");
    return 0;
}
