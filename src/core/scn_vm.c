/* SPDX-License-Identifier: MIT */
/* scn_vm.c — シナリオの実行器。夜は「出来事」の列で、出来事は時刻と条件と本文を持つ（tools/build_scn.py）。
 * リロードのたびに、時刻を過ぎた出来事を前から順に条件を見て実行する。実行した出来事は g_save.fired に、
 * 選んだ発言は g_save.chosen に残す（過去ログはこの 2 つから再生できる）。乱数は使わない（憲法 2）。 */
#include "scn_vm.h"
#include "save.h"
#include "../far.h"

#include "scn_ops.h"
#include "request.h"

u8 scn_cond(const u8 *p);       /* scn_cond.c（カーネル。文書の条件にも使う） */

#define HDR_SIZE NIGHT_HDR_SIZE
#define TRUST_MAX 9

static u16 rd16(const u8 *p) { return (u16)(p[0] | (p[1] << 8)); }
static void bit_set(u8 *bits, u8 n, u8 on)
{
    if (on) bits[n >> 3] |= (u8)(1 << (n & 7));
    else bits[n >> 3] &= (u8)~(1 << (n & 7));
}

/* ---- 行 ---- */
static void drop_oldest(void)
{
    u8 n = 1, i;
    while (n < g_vm.log_n && g_log[n].kind == LR_CONT) n++;
    for (i = 0; i + n < g_vm.log_n; i++) g_log[i] = g_log[i + n];
    g_vm.log_n -= n;
    if (g_vm.log_new > g_vm.log_n) g_vm.log_new = g_vm.log_n;
}

static void log_add(u16 text, u8 spk, u8 kind, u16 time)
{
    LogRow *r;
    if (g_vm.log_n == LOG_MAX) drop_oldest();
    r = &g_log[g_vm.log_n++];
    r->text = text; r->spk = spk; r->kind = kind; r->time = time;
    if (g_vm.log_new < g_vm.log_n) g_vm.log_new++;
}

/* ---- 本文 ---- */
static void add_trust(u8 npc, s8 d)
{
    s8 v = (s8)(g_save.trust[npc - 1] + d);
    g_save.trust[npc - 1] = (u8)(v < 0 ? 0 : v > TRUST_MAX ? TRUST_MAX : v);
}

static void add_count(u8 c, s8 d)
{
    s16 v = (s16)(g_save.counters[c] + d);
    g_save.counters[c] = (u8)(v < 0 ? 0 : v > 255 ? 255 : v);
}

static void expire_choice(const u8 *b, u16 now);

/* 選択肢は待ちに入れて読み飛ばす（前の選択肢が残っていれば黙っていたことにする） */
static const u8 *choice_op(const u8 *b, const u8 *p, u16 now)
{
    if (g_vm.choice) expire_choice(b, now);
    g_vm.choice = (u16)(p - 1 - b);
    g_vm.choice_no = g_vm.choices++;
    return p + 3 + p[2] * 4 + 2;
}

static void enter(u8 who, u8 host, u16 time)
{
    if (vm_gone(who, g_vm.night, time)) return;
    g_vm.members |= (u8)(1 << (who - 1));
    g_save.met |= (u8)(1 << (who - 1));
    if (host) log_add((u16)(host | (g_vm.host ? ENTER_HOST : 0)), who, LR_ENTER, time);
}

static void gone(u8 who, u16 time)
{
    g_save.gone_night[who - 1] = g_vm.night;
    g_save.gone_min[who - 1] = time;
    g_save.gone |= (u8)(1 << (who - 1));
    g_vm.members &= (u8)~(1 << (who - 1));
}

static void say(u8 who, u16 text, u16 time)
{
    u8 kind = who & SPK_WHISPER ? LR_WHISPER : LR_SAY;
    who &= (u8)~SPK_WHISPER;
    g_vm.skip = vm_gone(who, g_vm.night, time);       /* 消えた人は発言しない（続きの行も） */
    g_vm.last_spk = who;
    if (!g_vm.skip) log_add(text, who, kind, time);
}

static void ops_p(const u8 *b, const u8 *p, u16 time)
{
    u8 op, a;
    while ((op = *p++) != OP_END) {
        switch (op) {
        case OP_SAY:   say(p[0], rd16(p + 1), time); p += 3; break;
        case OP_CONT:  if (!g_vm.skip) log_add(rd16(p), g_vm.last_spk, LR_CONT, time); p += 2; break;
        case OP_SYS:   log_add(rd16(p), SPK_SYS, LR_SYS, time); p += 2; break;
        case OP_SET:   bit_set(g_save.flags, *p++, 1); break;
        case OP_CLR:   bit_set(g_save.flags, *p++, 0); break;
        case OP_CLUE:  bit_set(g_save.clues, *p++, 1); break;
        case OP_TRUST: add_trust(p[0], (s8)p[1]); p += 2; break;
        case OP_COUNT: add_count(p[0], (s8)p[1]); p += 2; break;
        case OP_PANIC: a = (u8)(g_save.shaken[p[0] - 1] + p[1]); g_save.shaken[p[0] - 1] = a > 9 ? 9 : a; p += 2; break;
        case OP_ENTER: a = *p++; enter((u8)(a & 0x7F), (u8)(a & 0x80 ? 0 : a), time); break;
        case OP_ENTERBY: enter(p[0], p[1], time); p += 2; break;
        case OP_LEAVE:
            a = *p++;
            if (vm_gone(a, g_vm.night, time)) break;
            g_vm.members &= (u8)~(1 << (a - 1));
            log_add(0, a, LR_LEAVE, time);
            break;
        case OP_GONE:  gone(*p++, time); break;
        case OP_BGM:   g_vm.req_bgm = *p++; break;
        case OP_PCM:   g_vm.req_pcm = *p++; break;
        case OP_HOST:  g_vm.host = *p++; break;
        case OP_CHOICE: if (!b) return; p = choice_op(b, p, time); break;
        case OP_OPEN:
            g_save.opened |= (u8)(1 << p[0]);
            if (p[0] == OPEN_WEB) g_save.sites |= (u8)(1 << (p[1] - 1));
            p += 2;
            break;
        default: return;                         /* 壊れたバイトコード: そこで止める */
        }
    }
}

static void ops(const u8 *b, u16 off, u16 time) { ops_p(b, b + off, time); }

void vm_exec(const u8 *p, u16 time) { ops_p(0, p, time); }

/* 自分の依頼・突きつけの発言をチャットのログに足す（相手は npc。描くときに 03h が相手の名前になる） */
/* npc に SPK_WHISPER を足すと、ささやき（自分と相手にしか見えない） */
FAR(void, vm_log_ask, (u16 text, u16 npc)) { log_add(text, (u8)(npc & 0x3F), npc & SPK_WHISPER ? LR_ASKW : LR_ASK, g_save.clock); }

/* 選択肢の命令: [op][until u16][n]{[本文 u16][返事 u16]}×n [黙っていたとき u16] */
static void expire_choice(const u8 *b, u16 now)
{
    const u8 *c = b + g_vm.choice;
    u16 body = rd16(c + 4 + c[3] * 4);
    g_vm.choice = 0;
    ops(b, body, now);
}

static void night_chosen(u8 k)
{
    u8 *ch = g_save.chosen[g_vm.night - 1];
    u8 i = g_vm.choice_no;
    if (i >= CHOICE_MAX) return;
    ch[i >> 1] = (u8)((i & 1) ? (ch[i >> 1] & 0x0F) | (k << 4) : (ch[i >> 1] & 0xF0) | k);
}

FAR(void, vm_start, (u8 night))
{
    const u8 *b = scn_night(night);
    u8 *p = (u8 *)&g_vm;
    u16 i;
    for (i = 0; i < sizeof g_vm; i++) p[i] = 0;
    g_vm.night = night;
    g_vm.nblocks = b[0];
    g_vm.end = rd16(b + 1);
    g_vm.dial = b[3]; g_vm.bgm = b[4];
    g_vm.year = b[5]; g_vm.mon = b[6]; g_vm.day = b[7]; g_vm.wday = b[8];
    g_vm.req_bgm = g_vm.req_pcm = 0xFF;
    for (i = 0; i < NIGHT_FIRED_BYTES; i++) g_save.fired[night - 1][i] = 0;
    for (i = 0; i < CHOICE_MAX / 2; i++) g_save.chosen[night - 1][i] = 0;
}

FAR(void, vm_reload, (void))
{
    const u8 *b;
    u16 now = g_save.clock;
    req_tick();                                  /* 届く時刻になった依頼の報告（効果も） */
    b = scn_night(g_vm.night);
    if (g_vm.say_text) {
        log_add(g_vm.say_text, SPK_PLAYER, LR_SAY, g_vm.say_time);
        g_vm.say_text = 0;
        ops(b, g_vm.say_body, g_vm.say_time);
    }
    while (g_vm.pos < g_vm.nblocks) {
        const u8 *e = b + HDR_SIZE + g_vm.pos * 6;
        u16 t = rd16(e), c = rd16(e + 2);
        if (t > now) break;
        if (g_vm.choice && rd16(b + g_vm.choice + 1) <= t) expire_choice(b, t);
        if (!c || scn_cond(b + c)) {
            bit_set(g_save.fired[g_vm.night - 1], g_vm.pos, 1);
            ops(b, rd16(e + 4), t);
        }
        g_vm.pos++;
    }
    if (g_vm.choice && rd16(b + g_vm.choice + 1) <= now) expire_choice(b, now);
}

FAR(u8, vm_choice_n, (void))
{
    if (!g_vm.choice || g_vm.say_text) return 0;
    return scn_night(g_vm.night)[g_vm.choice + 3];
}

FAR(u16, vm_choice_text, (u8 k))
{
    return rd16(scn_night(g_vm.night) + g_vm.choice + 4 + (k - 1) * 4);
}

FAR(void, vm_choose, (u8 k))
{
    const u8 *c = scn_night(g_vm.night) + g_vm.choice;
    if (!g_vm.choice || k < 1 || k > c[3]) return;
    g_vm.say_text = rd16(c + 4 + (k - 1) * 4);
    g_vm.say_body = rd16(c + 6 + (k - 1) * 4);
    g_vm.say_time = g_save.clock;
    night_chosen(k);
    g_vm.choice = 0;
}
