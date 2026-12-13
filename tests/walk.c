/* SPDX-License-Identifier: MIT */
/* walk.c — 全分岐の探索（仕様 §11, `make walk`）。ROM と同じ core/（実行器・依頼・突きつけ・文書）を PC で回し、
 * 選択肢・依頼・突きつけを乱択で選んで、全部の夜を何度も遊ぶ。乱択は試験の側だけで、ゲームの筋は乱数を使わない。
 *   - どの道も最後の夜の終わりまで着くこと（詰まない）
 *   - どの道でも一度も実行されない出来事・一度も選ばれない選択肢・一度も届かない報告を一覧にする（死んだ文章）
 *   - 最終夜に推理を乱択で提出し（半分は正しい答えに寄せる）、8 つの結末すべてに着く道があること。
 *     40 回に 1 回は第 1 夜を一度も発言せずに過ごし、第 1 夜の終わりで「ROM のまま」の結末になることも数える（DECISIONS #67）。
 *     20 回に 1 回ほどは第 1 夜に 1 回だけ話してあとはほとんど黙り、顔なじみでない人の断りも通る。
 *     結末ごとに、着いた回数と、着いた答えの例を 1 つ出す
 *   - 3 回に 1 回は「用心深い人」として遊ぶ: 頼みごと・突きつけは少なく、チャット（みんなの前）ではしない（メール・ささやきだけ）。
 *     最終夜には正しい答え（MARON / HARU / ACCIDENT / HARU）を出し、持っている強い証拠を選んで添える（託す相手は乱択）。
 *     乱択だけでは、犯人に警戒されず・強い証拠 3 件を添える道（真犯人逮捕・本人にだけ言う）にほとんど届かないため
 * 結果は build/walk_report.txt。引数: 回数（既定 3000） */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "core/scn_vm.h"
#include "core/save.h"
#include "core/doc.h"
#include "core/request.h"
#include "core/ending.h"
#include "core/scn_ops.h"
#include "data/scn_ids.h"

#define MAX_BLOCKS 128
static unsigned fired_count[NIGHT_COUNT + 1][MAX_BLOCKS];
static unsigned chosen_count[NIGHT_COUNT + 1][CHOICE_MAX][8];
static unsigned report_count[REPORT_MAX];
static unsigned runs_done;
static unsigned end_count[16];
static char end_example[16][160];
static unsigned long long rs = 88172645463325252ULL;
static u8 careful;                  /* この回は用心深い人（チャットで頼まない・最終夜は狙って答える） */
static u8 silent;                   /* この回は第 1 夜を一度も発言しない */
static u8 quiet;                    /* この回は第 1 夜に 1 回だけ話し、あとはほとんど黙っている（顔なじみでない人の断り） */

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
            for (via = VIA_CHAT; via <= VIA_WHISPER; via++) {
                if (via == VIA_CHAT && (careful || !(g_vm.members & (1 << (npc - 1))))) continue;
                if (via == VIA_WHISPER && (!(g_vm.members & (1 << (npc - 1))) || !(g_save.opened & (1 << OPEN_WHISPER)))) continue;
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
    g_req_via = (u8)(1 + rnd(3));
    if (careful && g_req_via == VIA_CHAT) g_req_via = VIA_MAIL;
    if (g_req_via == VIA_WHISPER && (!(g_save.opened & (1 << OPEN_WHISPER)) || !(g_vm.members & (1 << (npc - 1))))) g_req_via = VIA_MAIL;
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
    if (rnd(careful ? 40 : 6) == 0) ask();             /* 用心深い人は、頼みごとも少ない（1 夜に 2 回ほど） */
    if (rnd(careful ? 40 : 12) == 0) confront();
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
        if (vm_choice_n() && rnd(4) && !(silent && n == 1) && !(quiet && talk_count() >= 1 && rnd(8))) vm_choose((u8)(1 + rnd(vm_choice_n())));
        act();
        if (g_save.clock >= g_vm.end) break;
        g_save.clock += 2;
    }
    vm_reload();
    for (k = 0; k < g_vm.nblocks && k < MAX_BLOCKS; k++)
        if ((g_save.fired[n - 1][k >> 3] >> (k & 7)) & 1) fired_count[n][k]++;
    for (k = 0; k < CHOICE_MAX; k++) chosen_count[n][k][(g_save.chosen[n - 1][k >> 1] >> ((k & 1) * 4)) & 7]++;
}

/* 人物の番号か、その欄の特別な値（top）を乱択で。半分は want に寄せる */
static u8 pick(u8 want, u8 top)
{
    if (rnd(2)) return want;
    return (u8)rnd(top + 1);
}

/* 最終夜の提出: 答えと証拠を乱択で選んで、結末を数える（5 回に 1 回は、提出せずに落ちた＝答えは 0 のまま） */
static void verdict(void)
{
    u8 i, k, e, have[CLUE_BYTES * 8], nh = 0, ev[EV_MAX];
    for (i = 0; i < CLUE_BYTES * 8; i++) if (has(i)) have[nh++] = i;
    if (careful) {                                      /* 狙って答える: 正しい答えと、持っている強い証拠（重ならないように） */
        g_save.counters[N_V1] = NPC_MARON;
        g_save.counters[N_V2] = NPC_HARU;
        g_save.counters[N_V3] = V_ACCIDENT;
        g_save.counters[N_V4] = NPC_HARU;
        g_save.counters[N_VTO] = (u8)(rnd(3) ? 1 + rnd(V_TO_NOONE) : V_TO_ONLY);
        if (g_save.counters[N_VTO] <= NPC_COUNT && g_save.gone_night[g_save.counters[N_VTO] - 1]) g_save.counters[N_VTO] = V_TO_ALL;
        for (k = 0, e = 0; k < nh && e < EV_MAX; k++) if (ending_strong(have[k])) ev[e++] = (u8)(have[k] + 1);
        while (e < EV_MAX) ev[e++] = nh ? (u8)(have[rnd(nh)] + 1) : 0;
        for (k = 0; k < EV_MAX; k++) g_save.counters[N_VE1 + k] = ev[k];
    } else if (rnd(5)) {
        g_save.counters[N_V1] = pick(NPC_MARON, V_OUTSIDER);
        g_save.counters[N_V2] = pick(NPC_HARU, V_OUTSIDER);
        g_save.counters[N_V3] = pick(V_ACCIDENT, V_STAGED);
        g_save.counters[N_V4] = pick(NPC_HARU, V_OUTSIDER);
        g_save.counters[N_VTO] = (u8)(rnd(3) ? 1 + rnd(V_TO_NOONE) : V_TO_ONLY);
        if (g_save.counters[N_VTO] <= NPC_COUNT && g_save.gone_night[g_save.counters[N_VTO] - 1]) g_save.counters[N_VTO] = V_TO_ALL;
        for (k = 0; k < EV_MAX; k++) {
            ev[k] = 0;
            if (!nh || rnd(4) == 0) continue;
            for (i = 0; i < 8; i++) {                   /* 半分は強い証拠を狙う（持っていれば） */
                u8 c = have[rnd(nh)];
                ev[k] = (u8)(c + 1);
                if (!rnd(2) || ending_strong(c)) break;
            }
        }
        for (k = 0; k < EV_MAX; k++) g_save.counters[N_VE1 + k] = ev[k];
    }
    e = ending_eval();
    if (e >= 16) return;
    if (!end_count[e]++)
        snprintf(end_example[e], sizeof end_example[e], "(1)%u (2)%u (3)%u (4)%u 証拠 強%u/計%u 託す%u",
                 g_save.counters[N_V1], g_save.counters[N_V2], g_save.counters[N_V3], g_save.counters[N_V4],
                 g_save.counters[N_VSTRONG], g_save.counters[N_VEV], g_save.counters[N_VTO]);
}

/* 過去ログを一度で歩く log_rows / log_find_clue が、1 行ずつ頭から歩く log_replay / log_clue と同じ答えを出すか
 * （ナビの写す行と、過去ログを開いたときの行の数。DECISIONS #71） */
static unsigned scan_bad;
static void check_scan(void)
{
    LogRow r;
    u8 n, c, first[256];
    u16 k, rows;
    for (n = 1; n <= NIGHT_COUNT && n <= g_save.night; n++) {
        memset(first, 0, sizeof first);
        for (rows = 0; log_replay(n, rows, &r); rows++) ;
        if (log_rows(n) != rows) { if (!scan_bad++) printf("walk: 第 %u 夜の過去ログの行の数が合わない（%u と %u）\n", n, log_rows(n), rows); }
        for (k = 0; k < rows; k++) {                    /* 発言のまとまり（1 行目と続きの行）が、行の種類と合う */
            LogRow u[UNIT_MAX];
            u8 un, j;
            u16 h = log_unit(n, k, &un, u);
            int bad = h > k || k >= h + un || un > UNIT_MAX;
            for (j = 0; !bad && j < un; j++) {
                bad = !log_replay(n, (u16)(h + j), &r) || (j == 0) != (r.kind != LR_CONT) || r.text != u[j].text;
            }
            if (!bad && h + un < rows) bad = !log_replay(n, (u16)(h + un), &r) || r.kind == LR_CONT;
            if (bad && !scan_bad++) printf("walk: 第 %u 夜の %u 行目の発言のまとまりが合わない（%u から %u 行）\n", n, k, h, un);
        }
        for (k = 0; k < rows; k++) {
            c = log_clue(n, k);
            if (c == 0xFF || first[c]) continue;
            first[c] = 1;
            if (log_find_clue(n, c) != k && !scan_bad++) printf("walk: 第 %u 夜の手がかり %u の行が合わない（%u と %u）\n", n, c, log_find_clue(n, c), k);
        }
    }
}

static void run_once(void)
{
    u8 n, r;
    save_new(&g_save);
    careful = (u8)(rnd(3) == 0);
    silent = (u8)(rnd(40) == 0);
    quiet = (u8)(!silent && rnd(20) == 0);
    for (n = 1; n <= NIGHT_COUNT; n++) {
        play_night(n);
        if (n == 1 && ending_lurk()) {                  /* 第 1 夜に一度も発言しなかった: そこで結末（ui/popup.c と同じ） */
            u8 e = ending_eval();
            if (e < 16 && !end_count[e]++) snprintf(end_example[e], sizeof end_example[e], "第 1 夜を黙って過ごした");
            runs_done++;
            return;
        }
    }
    if (runs_done % 100 == 0) check_scan();
    verdict();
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

static const char *ending_name(u8 k)
{
    static char names[16][24];
    static int loaded;
    if (!loaded) {
        FILE *f = fopen("build/ending_names.txt", "r");
        char line[64];
        unsigned i;
        while (f && fgets(line, sizeof line, f)) {
            char *tab = strchr(line, '\t');
            if (!tab || sscanf(line, "%u", &i) != 1 || i >= 16) continue;
            snprintf(names[i], sizeof names[i], "%s", tab + 1);
            names[i][strcspn(names[i], "\n")] = 0;
        }
        if (f) fclose(f);
        loaded = 1;
    }
    return k < 16 && names[k][0] ? names[k] : "?";
}

static void report(FILE *f)
{
    u8 n, k, o;
    unsigned dead = 0, never_rep = 0, never_end = 0;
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
    fprintf(f, "[結末]\n");
    for (k = 0; k < ending_count(); k++) {
        if (end_count[k]) fprintf(f, "  %-9s %6u 回  例: %s\n", ending_name(k), end_count[k], end_example[k]);
        else { fprintf(f, "  %-9s 着かない\n", ending_name(k)); never_end++; }
    }
    fprintf(f, "\n出来事 %u 個・報告 %u 通が、どの道でも出なかった。結末 %u 個に着かなかった\n", dead, never_rep, never_end);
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
    if (scan_bad) { printf("walk: 過去ログの一度歩きが %u 回食い違った\n", scan_bad); return 1; }
    for (i = 0; i < ending_count(); i++) if (!end_count[i]) return 1;   /* 着かない結末があれば失敗 */
    return 0;
}
