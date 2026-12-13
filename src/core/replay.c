/* SPDX-License-Identifier: MIT */
/* replay.c — 過去ログの再生。その夜に実行した出来事（g_save.fired）と選んだ発言（g_save.chosen）から、
 * チャットに出た行を古い順に 1 行ずつ作る。文章は持たず、毎回バイトコードを頭から歩く（1 夜 128 出来事まで）。
 * 自分の発言と返事は、選択肢が出た出来事の行の後ろに置く（実際は次のリロードで出たので、時刻はその出来事のもの） */
#include "doc.h"
#include "../far.h"
#include "../ram.h"
#include "save.h"
#include "scn_ops.h"

static u16 rd16(const u8 *p) { return (u16)(p[0] | (p[1] << 8)); }

/* scan = 欲しい行を見つけた後、その発言の終わり（次の発言の行）までに clue の命令があるか見ている（log_clue）。
 * find = 行は数えるだけ。1: 手がかり target の付いた発言を探す（log_scan。一度で全部を歩く）/
 *        2: want 行目を含む発言の 1 行目と行の数を求める（log_unit）。
 * 「発言」= 話した 1 行目と、折り返した続きの行（LR_CONT）。メモ帳へ写すのも、手がかりも、発言ごと（DECISIONS #72） */
#define F_CLUE 1
#define F_UNIT 2
typedef struct { u16 want, row; u16 time; u8 last, night, host, skip, want_clue, scan, clue; LogRow *out;
                 u8 find, target, n; u16 ev_row0, hit, head; LogRow *unit; } Walk;

/* 1 行を数える。欲しい行なら out に入れて 1 */
static u8 emit(Walk *w, u16 text, u8 spk, u8 kind)
{
    if (w->find) {
        if (kind != LR_CONT) {                   /* 発言の 1 行目 */
            if (w->find == F_UNIT && w->row > w->want) return 1;   /* 次の発言が来た */
            w->head = w->row;
            w->n = 0;
        }
        if (w->unit && w->n < UNIT_MAX) {        /* 発言の行を取っておく（log_unit） */
            LogRow *o = &w->unit[w->n];
            o->text = text; o->spk = kind == LR_CONT ? w->last : spk; o->kind = kind; o->time = w->time;
        }
        w->n++;
        w->row++;
        return 0;
    }
    if (w->row++ != w->want) return w->scan && kind != LR_CONT;   /* 手がかりを探している間に次の発言が来たら、そこまで */
    w->out->text = text;
    w->out->spk = kind == LR_CONT ? w->last : spk;
    w->out->kind = kind;
    w->out->time = w->time;
    if (w->want_clue) { w->scan = 1; return 0; }
    return 1;
}

/* 本文を歩く。選択肢に会ったら *choice にその位置を返す（本文の後で、選んだ発言と返事を出す） */
/* 消えた人は、消えた時刻から先の行を出さない（実行器と同じ） */
static u8 gone(const Walk *w, u8 npc) { return vm_gone(npc, w->night, w->time); }

static u8 enter_row(Walk *w, u8 who, u8 host)
{
    if (gone(w, who)) return 0;
    return emit(w, (u16)(host | (w->host ? ENTER_HOST : 0)), who, LR_ENTER);
}

static u8 walk(Walk *w, const u8 *b, u16 off, u16 *choice)
{
    const u8 *p = b + off;
    u8 op;
    /* ★選択肢の位置は、ここで 0 にする。呼ぶ側のループの中で `u16 choice = 0;` と書くと、SDCC 4.6.0 はその初期化を
     * ループの外へ 1 回だけに移した（一度選択肢が出た後、過去ログのすべての出来事に「黙っていたときの返事」が付いた。
     * PC の gcc では起きない。DECISIONS #71） */
    if (choice) *choice = 0;
    while ((op = *p++) != OP_END) {
        switch (op) {
        case OP_SAY:
            w->skip = gone(w, (u8)(p[0] & 0x3F));
            w->last = (u8)(p[0] & 0x3F);
            if (!w->skip && emit(w, rd16(p + 1), w->last, p[0] & SPK_WHISPER ? LR_WHISPER : LR_SAY)) return 1;
            p += 3;
            break;
        case OP_CONT: if (!w->skip && emit(w, rd16(p), 0, LR_CONT)) return 1; p += 2; break;
        case OP_SYS:  if (emit(w, rd16(p), SPK_SYS, LR_SYS)) return 1; p += 2; break;
        case OP_ENTER: if (!(*p & 0x80) && enter_row(w, *p, *p)) return 1; p++; break;
        case OP_ENTERBY: if (enter_row(w, p[0], p[1])) return 1; p += 2; break;
        case OP_LEAVE: if (!gone(w, *p) && emit(w, 0, *p, LR_LEAVE)) return 1; p++; break;
        case OP_HOST: w->host = *p++; break;
        case OP_CLUE:
            if (w->scan) w->clue = *p;
            if (w->find == F_CLUE && *p == w->target && w->row > w->ev_row0) { w->hit = w->head; return 1; }   /* 同じ出来事の中の、直前の発言 */
            p++;
            break;
        case OP_TRUST: case OP_COUNT: case OP_OPEN: case OP_PANIC: p += 2; break;
        case OP_CHOICE:
            if (choice) *choice = (u16)(p - 1 - b);
            p += 3 + p[2] * 4 + 2;
            break;
        default: p++; break;          /* SET CLR CLUE BGM PCM GONE: 引数 1 バイト */
        }
    }
    return 0;
}

/* 選択肢の後: 選んだ発言（自分の行）と、その返事（黙っていたなら黙っていたときの返事） */
static u8 after_choice(Walk *w, const u8 *b, u16 c, u8 sel)
{
    const u8 *op = b + c;
    u8 n = op[3];
    if (sel && sel <= n) {
        if (emit(w, rd16(op + 4 + (sel - 1) * 4), SPK_PLAYER, LR_SAY)) return 1;
        return walk(w, b, rd16(op + 6 + (sel - 1) * 4), 0);
    }
    return walk(w, b, rd16(op + 4 + n * 4), 0);
}

static u8 replay(u8 night, u16 k, LogRow *out, u8 want_clue, u8 *clue)
{
    const u8 *b = scn_night(night);
    const u8 *fired = g_save.fired[night - 1], *chosen = g_save.chosen[night - 1];
    u8 pos, nch = 0, found;
    Walk w;
    w.want = k; w.row = 0; w.out = out; w.last = 0; w.night = night; w.host = 0; w.skip = 0;
    w.want_clue = want_clue; w.scan = 0; w.clue = 0xFF; w.find = 0;
    for (pos = 0; pos < b[0]; pos++) {
        const u8 *e = b + NIGHT_HDR_SIZE + pos * 6;
        u16 choice;
        if (!(fired[pos >> 3] & (1 << (pos & 7)))) continue;
        w.time = rd16(e);
        found = walk(&w, b, rd16(e + 4), &choice);
        if (!found && choice && !w.scan) {
            u8 sel = (u8)(nch < CHOICE_MAX ? (chosen[nch >> 1] >> ((nch & 1) * 4)) & 15 : 0);
            nch++;
            found = after_choice(&w, b, choice, sel);
        } else if (choice) {
            nch++;
        }
        if (found || w.scan) { *clue = w.clue; return 1; }   /* 手がかりは同じ出来事の中だけを見る */
    }
    return 0;
}

u8 log_replay(u8 night, u16 k, LogRow *out)
{
    u8 c;
    return replay(night, k, out, 0, &c);
}

/* 過去ログの k 行目を含む発言に付いている手がかり（その行の後ろ、次の発言までにある clue。無ければ 0xFF） */
u8 log_clue(u8 night, u16 k)
{
    LogRow r;
    u8 c = 0xFF;
    if (!replay(night, k, &r, 1, &c)) return 0xFF;
    return c;
}

/* 一度で全部を歩く（find の形で）。前は k 行目ごとに頭から歩き直していて、長い夜（第 1 夜）の過去ログを開くと
 * 数秒止まった（DECISIONS #71） */
static void run(Walk *w, u8 night, u8 find, u16 want, u8 target, LogRow *unit)
{
    const u8 *b = scn_night(night);
    const u8 *fired = g_save.fired[night - 1], *chosen = g_save.chosen[night - 1];
    u8 pos, nch = 0;
    LogRow r;
    w->want = want; w->row = 0; w->out = &r; w->last = 0; w->night = night; w->host = 0; w->skip = 0;
    w->want_clue = 0; w->scan = 0; w->clue = 0xFF; w->find = find; w->target = target; w->hit = 0xFFFF;
    w->head = 0; w->n = 0; w->unit = unit;
    for (pos = 0; pos < b[0]; pos++) {
        const u8 *e = b + NIGHT_HDR_SIZE + pos * 6;
        u16 choice;
        if (!(fired[pos >> 3] & (1 << (pos & 7)))) continue;
        w->time = rd16(e);
        w->ev_row0 = w->row;
        if (walk(w, b, rd16(e + 4), &choice)) return;
        if (choice) {
            u8 sel = (u8)(nch < CHOICE_MAX ? (chosen[nch >> 1] >> ((nch & 1) * 4)) & 15 : 0);
            nch++;
            if (after_choice(w, b, choice, sel)) return;
        }
    }
}

/* 行の数を *rows に入れ、手がかり target の付いた発言の 1 行目を返す（無ければ 0xFFFF。0xFF なら数えるだけ） */
static u16 log_scan(u8 night, u8 target, u16 *rows)
{
    Walk w;
    run(&w, night, F_CLUE, 0xFFFF, target, 0);
    if (rows) *rows = w.row;
    return w.hit;
}

/* k 行目を含む発言の 1 行目（*n = その発言の行の数）。rows が 0 でなければ、その発言の行を入れる（UNIT_MAX 行まで） */
u16 log_unit(u8 night, u16 k, u8 *n, LogRow *rows)
{
    Walk w;
    run(&w, night, F_UNIT, k, 0xFF, rows);
    *n = w.n ? w.n : 1;
    return w.head;
}

/* 手がかり clue の付いた発言の 1 行目（無ければ 0xFFFF） */
u16 log_find_clue(u8 night, u8 clue) { return clue == 0xFF ? 0xFFFF : log_scan(night, clue, 0); }

/* 別のバンク（メモ帳・推理の提出）から呼ぶ入口。行は g_logrow に入れる */
FAR(u8, log_get, (u16 night, u16 k)) { return log_replay((u8)night, k, &g_logrow); }
FAR(u8, log_clue_far, (u16 night, u16 k)) { return log_clue((u8)night, k); }
FAR(u16, log_find_clue_far, (u16 night, u16 clue)) { return log_find_clue((u8)night, (u8)clue); }
/* 別のバンク（メモ帳）から: 発言の行を g_unit に入れ、1 行目と行の数を 1 つの値で返す
 * （下 14 ビット = 1 行目、上 2 ビット = 行の数 - 1。チャットの発言は 4 行まで） */
FAR(u16, log_unit_far, (u16 night, u16 k)) { u8 n; u16 h = log_unit((u8)night, k, &n, g_unit); return (u16)(h | ((u16)(n - 1) << 14)); }

FAR(u16, log_rows_far, (u16 night)) { return log_rows((u8)night); }

/* その夜のチャットの行の数（過去ログの終わり） */
u16 log_rows(u8 night)
{
    u16 k;
    log_scan(night, 0xFF, &k);
    return k;
}
