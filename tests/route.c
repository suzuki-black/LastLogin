/* SPDX-License-Identifier: MIT */
/* route.c — ナビゲーションモードの道筋を探す（`make route`）。ROM と同じ core/ を PC で回し、
 * 「真犯人逮捕（ARREST）」に着き、かつシオンが助かる（F_HOSPITAL_CALLED）道のうち、行動の少ないものを探す。
 *   1. 乱択で遊ぶ（ハルに警戒させる・KEN-1 を消す道はその場で捨てる）。行動を記録する
 *   2. 着いた道のうち、行動がいちばん少ないものを、1 つずつ外して着くか試して削る
 *   3. 証拠と突きつけに要るメモ（写す行）を決め、道筋を build/route.txt と src/data/route.h へ書く
 * 行動: 発言を選ぶ（選択肢の本文 id）・依頼（種類, 相手, 経路）・突きつけ（手がかり 2 つ, 相手, 経路）・
 *       文書の行を読む（文書, 行）。どれも「何夜の何分の読み直しのときに」で並べる。引数: 試す回数（既定 200000） */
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

enum { A_CHOOSE = 1, A_ASK, A_CONTRA, A_READ };
typedef struct { u8 type, night; u16 clock; u16 a, b; u8 c, d; } Act;   /* CHOOSE: a = 本文 id, c = 番号 / ASK: a = 種類, c = 相手, d = 経路 /
                                                                            CONTRA: a, b = 手がかり, c = 相手, d = 経路 / READ: a = 文書, b = 行 */
#define ACT_MAX 400
static Act acts[ACT_MAX], best[ACT_MAX];
static int nacts, nbest = 1 << 30;
static u8 replaying;                 /* 記録した行動を流している（乱択しない） */
static Act *rp; static int rn, ri;
static unsigned long long rs = 88172645463325252ULL;
static u8 ev_clue[EV_MAX], ev_night[EV_MAX];

static unsigned rnd(unsigned n) { rs ^= rs << 13; rs ^= rs >> 7; rs ^= rs << 17; return (unsigned)(rs % n); }
static u8 has(u8 c) { return (u8)((g_save.clues[c >> 3] >> (c & 7)) & 1); }
static u8 flag(u8 f) { return (u8)((g_save.flags[f >> 3] >> (f & 7)) & 1); }
static u8 can_mail(u8 npc) { return (u8)((g_save.met & (1 << (npc - 1))) && !g_save.gone_night[npc - 1]); }
static u8 here(u8 npc) { return (u8)((g_vm.members >> (npc - 1)) & 1); }
static u8 whisper_ok(u8 npc) { return (u8)(here(npc) && (g_save.opened & (1 << OPEN_WHISPER))); }
static u8 bad(void) { return (u8)(flag(F_HARU_ALERT) || g_save.gone_night[NPC_KEN - 1]); }

static void rec(u8 type, u16 a, u16 b, u8 c, u8 d)
{
    if (replaying || nacts >= ACT_MAX) return;
    acts[nacts].type = type; acts[nacts].night = g_save.night; acts[nacts].clock = g_save.clock;
    acts[nacts].a = a; acts[nacts].b = b; acts[nacts].c = c; acts[nacts].d = d;
    nacts++;
}

/* ---- 行動を実行する（記録からでも乱択からでも同じ）。できなければ 0 ---- */
static u8 do_choose(u16 text)
{
    u8 k, n = vm_choice_n();
    for (k = 1; k <= n; k++) if (vm_choice_text(k) == text) { vm_choose(k); return 1; }
    return 0;
}
static u8 do_ask(u8 t, u8 npc, u8 via)
{
    if (!req_avail(t, npc)) return 0;
    if (via == VIA_MAIL && !can_mail(npc)) return 0;
    if (via == VIA_WHISPER && !whisper_ok(npc)) return 0;
    if (via == VIA_CHAT && !here(npc)) return 0;
    g_req_via = via;
    req_make(t, npc);
    return 1;
}
static u8 do_contra(u8 a, u8 b, u8 npc, u8 via)
{
    if (a == b || !has(a) || !has(b) || !can_mail(npc)) return 0;
    if (via == VIA_WHISPER && !whisper_ok(npc)) return 0;
    if (via == VIA_CHAT && !here(npc)) return 0;
    g_req_target = npc; g_req_via = via;
    contra_make(a, b);
    return 1;
}
static void do_read(u8 doc, u16 row) { DocRow r; if (doc_visible(doc) && row < doc_rows(doc)) doc_row(doc, row, &r); }

/* ---- 乱択の方針 ---- */
static void rand_ask(void)
{
    u8 t, npc, via, nt = req_types(), n = 0, pick;
    static u8 ct[512], cn[512], cv[512];
    for (t = 0; t < nt; t++)
        for (npc = 1; npc <= NPC_COUNT; npc++)
            for (via = VIA_MAIL; via <= VIA_MAIL; via++) {         /* メールだけ（ナビが指せるのはメールの依頼。チャットはハルに警戒される） */
                if (!req_avail(t, npc)) continue;
                if (via == VIA_MAIL && !can_mail(npc)) continue;
                if (via == VIA_WHISPER && !whisper_ok(npc)) continue;
                if (npc == NPC_HARU || npc == NPC_KEN) continue;   /* ハルに頼むと警戒・KEN-1 は暴走しやすい */
                ct[n] = t; cn[n] = npc; cv[n] = via; n++;
            }
    if (!n) return;
    pick = (u8)rnd(n);
    if (do_ask(ct[pick], cn[pick], cv[pick])) rec(A_ASK, ct[pick], 0, cn[pick], cv[pick]);
}
static void rand_contra(void)
{
    const u8 *t = scn_req();
    const u8 *rows = t + 1 + t[0] * 6;
    const u8 *c = rows + 1 + rows[0] * 11;
    u8 k, a, b, npc, via;
    if (!c[0]) return;
    k = (u8)rnd(c[0]);
    a = c[1 + k * 7]; b = c[2 + k * 7]; npc = c[3 + k * 7] ? c[3 + k * 7] : (u8)(1 + rnd(NPC_COUNT));
    if (npc == NPC_HARU || npc == NPC_KEN) return;
    via = (u8)(VIA_MAIL + rnd(2));
    if (do_contra(a, b, npc, via)) rec(A_CONTRA, a, b, npc, via);
}
static void rand_read(void)
{
    u8 i;
    u16 k;
    DocRow r;
    for (i = 0; i < g_doc_count; i++) {
        if (!doc_visible(i) || rnd(4)) continue;
        for (k = 0; k < doc_rows(i); k++) {
            doc_row(i, k, &r);
            if (r.attr & DA_CLUE) rec(A_READ, i, k, 0, 0);
        }
    }
}

/* この読み直しの時刻に記録された行動を流す */
static void replay_now(void)
{
    while (ri < rn && rp[ri].night == g_save.night && rp[ri].clock == g_save.clock) {
        Act *a = &rp[ri++];
        if (a->type == A_CHOOSE) { if (g_vm.choice_no == a->b) do_choose(a->a); }
        else if (a->type == A_ASK) do_ask((u8)a->a, a->c, a->d);
        else if (a->type == A_CONTRA) do_contra((u8)a->a, (u8)a->b, a->c, a->d);
        else if (a->type == A_READ) do_read((u8)a->a, a->b);
    }
}

static u8 play_night(u8 n)
{
    g_save.night = n;
    g_save.clock = NIGHT_START_MIN;
    g_save.extended = 0;
    vm_start(n);
    for (;;) {
        vm_reload();
        g_vm.log_new = 0;
        if (bad()) return 0;
        if (replaying) replay_now();
        else {
            if (vm_choice_n() && rnd(3)) {
                u8 k = (u8)(1 + rnd(vm_choice_n()));
                rec(A_CHOOSE, vm_choice_text(k), g_vm.choice_no, k, 0);
                vm_choose(k);
            }
            if (!rnd(25)) rand_ask();
            if (!rnd(40)) rand_contra();
            if (!rnd(30)) rand_read();
        }
        if (g_save.clock >= g_vm.end) break;
        g_save.clock += 2;
    }
    vm_reload();
    return (u8)!bad();
}

/* 最終夜の終わりに、メモに写せる行から強い証拠を 3 つ選べるか（過去ログ 1〜12 夜と、見える文書） */
static u8 pick_evidence(void)
{
    u8 n = 0, i, k, c, dup;
    u16 r;
    for (i = 1; i <= NIGHT_COUNT && n < EV_MAX; i++)
        for (r = 0; r < log_rows(i) && n < EV_MAX; r++) {
            c = log_clue(i, r);
            if (c == 0xFF || !ending_strong(c)) continue;
            for (dup = 0, k = 0; k < n; k++) if (ev_clue[k] == c) dup = 1;
            if (!dup) { ev_night[n] = i; ev_clue[n++] = c; }
        }
    return n;
}

static int verdict(void)
{
    u8 k;
    if (pick_evidence() < EV_MAX) return -1;
    g_save.counters[N_V1] = NPC_MARON;
    g_save.counters[N_V2] = NPC_HARU;
    g_save.counters[N_V3] = V_ACCIDENT;
    g_save.counters[N_V4] = NPC_HARU;
    g_save.counters[N_VTO] = g_save.trust[NPC_YUKI - 1] >= 6 ? NPC_YUKI : NPC_MARON;
    for (k = 0; k < EV_MAX; k++) g_save.counters[N_VE1 + k] = (u8)(ev_clue[k] + 1);
    return ending_eval();
}

/* 1 回遊ぶ（replaying なら rp の行動だけ）。真犯人逮捕で、シオンが助かったら 1 */
static u8 run(void)
{
    u8 n;
    save_new(&g_save);
    ri = 0;
    for (n = 1; n <= NIGHT_COUNT; n++) {
        if (!play_night(n)) return 0;
        if (n == 1 && ending_lurk()) return 0;          /* 第 1 夜に黙っていたら、そこで終わる（DECISIONS #67） */
    }
    return (u8)(verdict() == 0 && flag(F_HOSPITAL_CALLED));
}

static u8 run_with(Act *list, int n)
{
    u8 ok;
    replaying = 1; rp = list; rn = n;
    ok = run();
    replaying = 0;
    return ok;
}

/* 行動を 1 つずつ外して、それでも着くなら外す（後ろから） */
static void minimize(void)
{
    int i, j;
    static Act tmp[ACT_MAX];
    for (i = nbest - 1; i >= 0; i--) {
        int m = 0;
        for (j = 0; j < nbest; j++) if (j != i) tmp[m++] = best[j];
        if (run_with(tmp, m)) { memcpy(best, tmp, sizeof(Act) * (size_t)m); nbest = m; }
    }
}

/* ---- data/nav/route.csv の道を、ナビ（ui/nav.c）と同じ決まりで遊んで確かめる（make walk から --check）----
 * 済んでいない最初の一歩だけを見て、発言はその選択肢が出たとき、依頼は頼めるようになったとき（メールで）に行う */
static int nsteps;
static u8 st[32][6];                 /* 種類（1..4）, 夜, a, b, c（下, 上） */
static u8 chosen_of(u8 night, u8 no) { u8 v = g_save.chosen[night - 1][no >> 1]; return (u8)((no & 1) ? v >> 4 : v & 15); }
/* 返すのは、済んでいない最初の一歩が先の夜にあるか（ui/nav.c の later: その夜の出来事を全部過ぎていれば回線を切る） */
static u8 nav_act(void)
{
    int i;
    for (i = 0; i < nsteps; i++) {
        u8 *t = st[i];
        if (t[0] == 1) {
            if (t[1] < g_save.night || chosen_of(t[1], t[2])) continue;
            if (t[1] > g_save.night) return 1;
            if (g_vm.choices > t[2] && !(g_vm.choice && g_vm.choice_no == t[2])) continue;
            if (g_vm.choice && g_vm.choice_no == t[2] && vm_choice_n() >= t[3]) {
                vm_choose(t[3]);
                g_save.clock += 1; vm_reload(); g_vm.log_new = 0;   /* ROM と同じ: 打つのに 1 分（ui/chat.c の SAY_MIN）で読み直す */
            }
            return 0;
        }
        if (t[0] == 2) {
            if (g_save.asked[t[2]] & (1 << (t[3] - 1))) continue;
            if (t[1] > g_save.night) return 1;
            if (t[1] == g_save.night && g_save.clock < (u16)(t[4] | (t[5] << 8))) return 0;   /* その時刻を過ぎてから */
            if (req_avail(t[2], t[3])) { g_req_via = VIA_MAIL; req_make(t[2], t[3]); g_save.clock += 5; }   /* メールを書くのに 5 分（ui/lists.c） */
            else if (t[1] < g_save.night) continue;
            return 0;
        }
        return (u8)(t[1] > g_save.night);            /* 写す・伝えるは最終夜の提出で */
    }
    return 0;
}
static int check_csv(void)
{
    char line[256];
    FILE *f = fopen("data/nav/route.csv", "r");
    u8 n, e = 0, to = 0;
    int i;
    if (!f) { printf("route: data/nav/route.csv が無い\n"); return 1; }
    while (fgets(line, sizeof line, f)) {
        char kind[16];
        unsigned v[4];
        if (line[0] == '#' || sscanf(line, "%15[A-Z],%u,%u,%u,%u", kind, &v[0], &v[1], &v[2], &v[3]) != 5) continue;
        st[nsteps][0] = !strcmp(kind, "CHOOSE") ? 1 : !strcmp(kind, "ASK") ? 2 : !strcmp(kind, "COPY") ? 3 : 4;
        for (i = 0; i < 3; i++) st[nsteps][1 + i] = (u8)v[i];
        st[nsteps][4] = (u8)(v[3] & 255); st[nsteps][5] = (u8)(v[3] >> 8);
        nsteps++;
    }
    fclose(f);
    save_new(&g_save);
    for (n = 1; n <= NIGHT_COUNT; n++) {
        g_save.night = n; g_save.clock = NIGHT_START_MIN; g_save.extended = 0;
        vm_start(n);
        for (;;) {
            vm_reload(); g_vm.log_new = 0;
            if (nav_act() && n < NIGHT_COUNT && g_vm.pos >= g_vm.nblocks && !g_vm.choice) break;   /* ナビは回線を切らせる */
            if (g_save.clock >= g_vm.end) break;
            g_save.clock += 2;
        }
        vm_reload();
        if (n == 1 && ending_lurk()) { printf("route: data/nav/route.csv の道は、第 1 夜に一度も発言しないので、そこで終わる\n"); return 1; }
    }
    for (i = 0; i < nsteps; i++) {                   /* 証拠: 写す手がかりが、その夜の過去ログにあるか */
        u16 r;
        u8 found = 0;
        if (st[i][0] == 4) to = st[i][2];
        if (st[i][0] != 3) continue;
        for (r = 0; r < log_rows(st[i][2]); r++) if (log_clue(st[i][2], r) == st[i][3]) found = 1;
        if (!found) { printf("route: 第 %u 夜の過去ログに手がかり %u の行が無い\n", st[i][2], st[i][3]); return 1; }
        if (e < EV_MAX) g_save.counters[N_VE1 + e++] = (u8)(st[i][3] + 1);
    }
    g_save.counters[N_V1] = NPC_MARON; g_save.counters[N_V2] = NPC_HARU;
    g_save.counters[N_V3] = V_ACCIDENT; g_save.counters[N_V4] = NPC_HARU;
    g_save.counters[N_VTO] = to;
    e = ending_eval();
    if (e != 0 || !flag(F_HOSPITAL_CALLED)) {
        printf("route: data/nav/route.csv の道が、真犯人逮捕＋シオンが助かる結末に着かない（結末 %u・病院 %u）。make route で探し直す\n",
               e, flag(F_HOSPITAL_CALLED));
        return 1;
    }
    printf("route: data/nav/route.csv の道（%d 歩）は、ナビの決まりで遊んで真犯人逮捕＋シオンが助かる結末に着く\n", nsteps);
    return 0;
}

static void hhmm(char *s, u16 m) { sprintf(s, "%02u:%02u", (unsigned)(m / 60 % 24), (unsigned)(m % 60)); }

int main(int argc, char **argv)
{
    long tries = argc > 1 ? atol(argv[1]) : 200000, t, found = 0;
    int i;
    FILE *f;
    if (argc > 1 && !strcmp(argv[1], "--check")) return check_csv();
    for (t = 0; t < tries; t++) {
        nacts = 0;
        if (!run()) continue;
        found++;
        if (nacts < nbest) { memcpy(best, acts, sizeof(Act) * (size_t)nacts); nbest = nacts; }
    }
    printf("route: %ld 回中 %ld 回着いた。いちばん少ない行動 %d\n", tries, found, found ? nbest : 0);
    if (!found) return 1;
    if (!run_with(best, nbest)) { printf("route: 記録した行動を流し直すと着かない\n"); return 1; }
    minimize();
    if (!run_with(best, nbest)) { printf("route: 削った後に着かない\n"); return 1; }
    printf("route: 削った後の行動 %d\n", nbest);
    f = fopen("build/route.txt", "w");
    for (i = 0; i < nbest; i++) {
        char tm[8];
        Act *a = &best[i];
        hhmm(tm, a->clock);
        fprintf(f, "%2u %s ", a->night, tm);
        if (a->type == A_CHOOSE) fprintf(f, "選ぶ  その夜の %u 番目の選択肢で、本文 %u（%u 番）\n", a->b, a->a, a->c);
        else if (a->type == A_ASK) fprintf(f, "頼む  種類 %u 相手 %u 経路 %u\n", a->a, a->c, a->d);
        else if (a->type == A_CONTRA) fprintf(f, "突きつけ 手がかり %u と %u 相手 %u 経路 %u\n", a->a, a->b, a->c, a->d);
        else fprintf(f, "読む  文書 %u 行 %u\n", a->a, a->b);
    }
    run_with(best, nbest);
    fprintf(f, "証拠: 第 %u 夜の手がかり %u・第 %u 夜の %u・第 %u 夜の %u / 託す %u（ゆきうさぎの信頼 %u・まろんの信頼 %u）\n",
            ev_night[0], ev_clue[0], ev_night[1], ev_clue[1], ev_night[2], ev_clue[2],
            g_save.counters[N_VTO], g_save.trust[NPC_YUKI - 1], g_save.trust[NPC_MARON - 1]);
    fclose(f);
    /* 道筋の表（data/nav/route.csv。ビルドで tools/build_route.py が src/data/route.h にする）。
     * 種類,夜,a,b,c,d — CHOOSE: その夜の何番目の選択肢か, 選ぶ番号, 本文 id / ASK: 依頼の種類, 相手, 経路 /
     * COPY: 過去ログの夜, 手がかり（最終夜にメモへ写す証拠）/ TELL: 託す相手 */
    fclose(f);
    f = fopen("data/nav/route.csv", "w");
    fprintf(f, "# ナビゲーションモードの道筋（make route が書く。tests/route.c）。真犯人逮捕＋シオンが助かる、行動の少ない道\n");
    fprintf(f, "# 種類,夜,a,b,c — CHOOSE: その夜の何番目の選択肢か,選ぶ番号,本文 id / ASK: 依頼の種類,相手,この時刻（分）を過ぎてからメールで / COPY: 過去ログの夜,手がかり / TELL: 託す相手\n");
    fprintf(f, "# 試した回数 %ld・着いた回数 %ld\n", tries, found);
    for (i = 0; i < nbest; i++) {
        Act *a = &best[i];
        if (a->type == A_CHOOSE) fprintf(f, "CHOOSE,%u,%u,%u,%u\n", a->night, a->b, a->c, a->a);
        else if (a->type == A_ASK) fprintf(f, "ASK,%u,%u,%u,%u\n", a->night, a->a, a->c, a->clock);
        else { printf("route: ナビに無い種類の行動（%u）が残った\n", a->type); return 1; }
    }
    for (i = 0; i < EV_MAX; i++) fprintf(f, "COPY,%u,%u,%u,0\n", NIGHT_COUNT, ev_night[i], ev_clue[i]);
    fprintf(f, "TELL,%u,%u,0,0\n", NIGHT_COUNT, g_save.counters[N_VTO]);
    fclose(f);
    return 0;
}
