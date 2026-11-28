/* SPDX-License-Identifier: MIT */
/* replay.c — 過去ログの再生。その夜に実行した出来事（g_save.fired）と選んだ発言（g_save.chosen）から、
 * チャットに出た行を古い順に 1 行ずつ作る。文章は持たず、毎回バイトコードを頭から歩く（1 夜 128 出来事まで）。
 * 自分の発言と返事は、選択肢が出た出来事の行の後ろに置く（実際は次のリロードで出たので、時刻はその出来事のもの） */
#include "doc.h"
#include "save.h"
#include "scn_ops.h"

static u16 rd16(const u8 *p) { return (u16)(p[0] | (p[1] << 8)); }

typedef struct { u16 want, row; u16 time; u8 last; LogRow *out; } Walk;

/* 1 行を数える。欲しい行なら out に入れて 1 */
static u8 emit(Walk *w, u16 text, u8 spk, u8 kind)
{
    if (kind == LR_SAY) w->last = spk;
    if (w->row++ != w->want) return 0;
    w->out->text = text;
    w->out->spk = kind == LR_CONT ? w->last : spk;
    w->out->kind = kind;
    w->out->time = w->time;
    return 1;
}

/* 本文を歩く。選択肢に会ったら *choice にその位置を返す（本文の後で、選んだ発言と返事を出す） */
static u8 walk(Walk *w, const u8 *b, u16 off, u16 *choice)
{
    const u8 *p = b + off;
    u8 op;
    while ((op = *p++) != OP_END) {
        switch (op) {
        case OP_SAY:  if (emit(w, rd16(p + 1), p[0], LR_SAY)) return 1; p += 3; break;
        case OP_CONT: if (emit(w, rd16(p), 0, LR_CONT)) return 1; p += 2; break;
        case OP_SYS:  if (emit(w, rd16(p), SPK_SYS, LR_SYS)) return 1; p += 2; break;
        case OP_ENTER: if (!(*p & 0x80) && emit(w, 0, *p, LR_ENTER)) return 1; p++; break;
        case OP_LEAVE: if (emit(w, 0, *p, LR_LEAVE)) return 1; p++; break;
        case OP_TRUST: case OP_COUNT: case OP_OPEN: p += 2; break;
        case OP_CHOICE:
            if (choice) *choice = (u16)(p - 1 - b);
            p += 3 + p[2] * 4 + 2;
            break;
        default: p++; break;          /* SET CLR CLUE BGM PCM HOST: 引数 1 バイト */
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

u8 log_replay(u8 night, u16 k, LogRow *out)
{
    const u8 *b = scn_night(night);
    const u8 *fired = g_save.fired[night - 1], *chosen = g_save.chosen[night - 1];
    u8 pos, nch = 0;
    Walk w;
    w.want = k; w.row = 0; w.out = out; w.last = 0;
    for (pos = 0; pos < b[0]; pos++) {
        const u8 *e = b + NIGHT_HDR_SIZE + pos * 6;
        u16 choice = 0;
        if (!(fired[pos >> 3] & (1 << (pos & 7)))) continue;
        w.time = rd16(e);
        if (walk(&w, b, rd16(e + 4), &choice)) return 1;
        if (choice) {
            u8 sel = (u8)(nch < CHOICE_MAX ? (chosen[nch >> 1] >> ((nch & 1) * 4)) & 15 : 0);
            nch++;
            if (after_choice(&w, b, choice, sel)) return 1;
        }
    }
    return 0;
}

/* その夜のチャットの行の数（過去ログの終わり） */
u16 log_rows(u8 night)
{
    LogRow r;
    u16 k = 0;
    while (log_replay(night, k, &r)) k++;
    return k;
}
