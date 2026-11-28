/* SPDX-License-Identifier: MIT */
/* walk.c — 全分岐の探索（仕様 §11, `make walk`）。ROM と同じ core/（実行器・依頼・突きつけ・文書）を PC で回し、
 * 選択肢・依頼・突きつけを乱択で選んで、全部の夜を何度も遊ぶ。乱択は試験の側だけで、ゲームの筋は乱数を使わない。
 *   - どの道も最後の夜の終わりまで着くこと（詰まない）
 *   - どの道でも一度も実行されない出来事・一度も選ばれない選択肢・一度も届かない報告を一覧にする（死んだ文章）
 * 結果は build/walk_report.txt。引数: 回数（既定 3000） */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "core/scn_vm.h"
#include "core/save.h"
#include "core/doc.h"
#include "core/request.h"
#include "data/scn_ids.h"

#define MAX_BLOCKS 128
static unsigned fired_count[NIGHT_COUNT + 1][MAX_BLOCKS];
static unsigned chosen_count[NIGHT_COUNT + 1][CHOICE_MAX][8];
static unsigned report_count[REPORT_MAX];
static unsigned runs_done;
static unsigned long long rs = 88172645463325252ULL;

static unsigned rnd(unsigned n)
{
    rs ^= rs << 13; rs ^= rs >> 7; rs ^= rs << 17;
    return (unsigned)(rs % n);
}

static u8 has(u8 c) { return (u8)((g_save.clues[c >> 3] >> (c & 7)) & 1); }
static u8 can_mail(u8 npc) { return (u8)((g_save.met & (1 << (npc - 1))) && !g_save.gone_night[npc - 1]); }

/* いまの時刻に、乱択で頼む: いま頼める（種類, 相手, 経路）を全部数えてから 1 つ選ぶ */
static void ask(void)
{
    u8 t, npc, via, nt = req_types(), n = 0, pick;
    u8 cand_t[256], cand_n[256], cand_v[256];
    for (t = 0; t < nt; t++)
        for (npc = 1; npc <= NPC_COUNT; npc++)
            for (via = VIA_CHAT; via <= VIA_MAIL; via++) {
                if (via == VIA_CHAT && !(g_vm.members & (1 << (npc - 1)))) continue;
                if (via == VIA_MAIL && !can_mail(npc)) continue;
                if (!req_avail(t, npc)) continue;
                cand_t[n] = t; cand_n[n] = npc; cand_v[n] = via; n++;
            }
    if (!n) return;
    pick = (u8)rnd(n);
    g_req_via = cand_v[pick];
    req_make(cand_t[pick], cand_n[pick]);
}

/* 突きつけ: 半分は「持っている手がかりで成り立つ組」を狙い（プレイヤーは狙って見せる）、半分は手当たり次第 */
static void confront(void)
{
    const u8 *t = scn_req();
    const u8 *rows = t + 1 + t[0] * 6;
    const u8 *c = rows + 1 + rows[0] * 11;
    u8 k, a, b, npc;
    if (rnd(2) && c[0]) {
        k = (u8)rnd(c[0]);
        a = c[1 + k * 7]; b = c[2 + k * 7]; npc = c[3 + k * 7] ? c[3 + k * 7] : (u8)(1 + rnd(NPC_COUNT));
    } else {
        a = (u8)rnd(CLUE_BYTES * 8); b = (u8)rnd(CLUE_BYTES * 8); npc = (u8)(1 + rnd(NPC_COUNT));
    }
    if (a == b || !has(a) || !has(b) || !can_mail(npc)) return;
    g_req_target = npc;
    g_req_via = (u8)(1 + rnd(2));
    contra_make(a, b);
}

/* 見える文書（メール・掲示板・ページ）を、ときどき読む（行を出すと、その行の手がかりを得る） */
static void read_docs(void)
{
    u8 i;
    u16 k;
    DocRow r;
    for (i = 0; i < g_doc_count; i++) {
        if (!doc_visible(i) || rnd(3)) continue;
        for (k = 0; k < doc_rows(i); k++) doc_row(i, k, &r);
    }
}

static void act(void)
{
    if (rnd(6) == 0) ask();
    if (rnd(12) == 0) confront();
    if (rnd(20) == 0) read_docs();
}

static void play_night(u8 n)
{
    u8 k;
    g_save.night = n;
    g_save.clock = NIGHT_START_MIN;
    g_save.extended = 0;
    vm_start(n);
    for (;;) {
        vm_reload();
        g_vm.log_new = 0;
        if (vm_choice_n() && rnd(4)) vm_choose((u8)(1 + rnd(vm_choice_n())));
        act();
        if (g_save.clock >= g_vm.end) break;
        g_save.clock += 2;
    }
    vm_reload();
    for (k = 0; k < g_vm.nblocks && k < MAX_BLOCKS; k++)
        if ((g_save.fired[n - 1][k >> 3] >> (k & 7)) & 1) fired_count[n][k]++;
    for (k = 0; k < CHOICE_MAX; k++) chosen_count[n][k][(g_save.chosen[n - 1][k >> 1] >> ((k & 1) * 4)) & 7]++;
}

static void run_once(void)
{
    u8 n, r;
    save_new(&g_save);
    for (n = 1; n <= NIGHT_COUNT; n++) play_night(n);
    for (r = 0; r < REPORT_MAX; r++) if (g_save.rpt_night[r]) report_count[r]++;
    runs_done++;
}

static unsigned rd16(const u8 *p) { return (unsigned)(p[0] | (p[1] << 8)); }

/* 報告の名前（build/report_names.txt, tools/build_doc.py が出す） */
static const char *report_name(u8 k)
{
    static char names[REPORT_MAX][48];
    static int loaded;
    if (!loaded) {
        FILE *f = fopen("build/report_names.txt", "r");
        char line[96];
        unsigned i;
        while (f && fgets(line, sizeof line, f)) {
            char *tab = strchr(line, '\t');
            if (!tab || sscanf(line, "%u", &i) != 1 || i >= REPORT_MAX) continue;
            snprintf(names[i], sizeof names[i], "%s", tab + 1);
            names[i][strcspn(names[i], "\n")] = 0;
        }
        if (f) fclose(f);
        loaded = 1;
    }
    return names[k][0] ? names[k] : "?";
}

static void report(FILE *f)
{
    u8 n, k, o;
    unsigned dead = 0, never_rep = 0;
    const u8 *t = scn_req();
    const u8 *rows = t + 1 + t[0] * 6;
    const u8 *contra = rows + 1 + rows[0] * 11;
    const u8 *reps = contra + 1 + contra[0] * 7;
    fprintf(f, "walk: %u 回、全部 %d 夜の終わりまで着いた\n\n", runs_done, NIGHT_COUNT);
    fprintf(f, "[一度も実行されなかった出来事]\n");
    for (n = 1; n <= NIGHT_COUNT; n++) {
        const u8 *b = scn_night(n);
        for (k = 0; k < b[0]; k++) {
            if (fired_count[n][k]) continue;
            fprintf(f, "  第 %d 夜 %02u:%02u（出来事 %d）\n", n, rd16(b + 9 + k * 6) / 60 % 24, rd16(b + 9 + k * 6) % 60, k);
            dead++;
        }
    }
    fprintf(f, "[一度も選ばれなかった選択肢]\n");
    for (n = 1; n <= NIGHT_COUNT; n++)
        for (k = 0; k < CHOICE_MAX; k++) {
            unsigned seen = 0;
            for (o = 0; o < 8; o++) seen += chosen_count[n][k][o];
            if (!seen) continue;
            for (o = 1; o < 5; o++) if (chosen_count[n][k][o] == 0 && chosen_count[n][k][o + 1]) {
                fprintf(f, "  第 %d 夜 選択肢 %d の %d 番\n", n, k, o);
            }
        }
    fprintf(f, "[一度も届かなかった報告]\n");
    for (k = 0; k < reps[0]; k++) if (!report_count[k]) { fprintf(f, "  %s\n", report_name(k)); never_rep++; }
    fprintf(f, "\n出来事 %u 個・報告 %u 通が、どの道でも出なかった\n", dead, never_rep);
}

int main(int argc, char **argv)
{
    unsigned n = argc > 1 ? (unsigned)atoi(argv[1]) : 3000, i;
    FILE *f;
    scn_doc_init();
    for (i = 0; i < n; i++) run_once();
    f = fopen("build/walk_report.txt", "w");
    if (!f) return 1;
    report(f);
    fclose(f);
    report(stdout);
    return 0;
}
