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

/* scan = 欲しい行を見つけた後、次の行までに clue の命令があるか見ている（log_clue） */
typedef struct { u16 want, row; u16 time; u8 last, night, host, skip, want_clue, scan, clue; LogRow *out; } Walk;

/* 1 行を数える。欲しい行なら out に入れて 1 */
static u8 emit(Walk *w, u16 text, u8 spk, u8 kind)
{
    if (w->row++ != w->want) return w->scan;     /* 手がかりを探している間に次の行が来たら、そこまで */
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
        case OP_CLUE: if (w->scan) w->clue = *p; p++; break;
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
    w.want_clue = want_clue; w.scan = 0; w.clue = 0xFF;
    for (pos = 0; pos < b[0]; pos++) {
        const u8 *e = b + NIGHT_HDR_SIZE + pos * 6;
        u16 choice = 0;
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

/* 過去ログの k 行目に付いている手がかり（その行の後ろ、次の行までにある clue。無ければ 0xFF） */
u8 log_clue(u8 night, u16 k)
{
    LogRow r;
    u8 c = 0xFF;
    if (!replay(night, k, &r, 1, &c)) return 0xFF;
    return c;
}

/* 別のバンク（メモ帳・推理の提出）から呼ぶ入口。行は g_logrow に入れる */
FAR(u8, log_get, (u16 night, u16 k)) { return log_replay((u8)night, k, &g_logrow); }
FAR(u8, log_clue_far, (u16 night, u16 k)) { return log_clue((u8)night, k); }
FAR(u16, log_rows_far, (u16 night)) { return log_rows((u8)night); }

/* その夜のチャットの行の数（過去ログの終わり） */
u16 log_rows(u8 night)
{
    LogRow r;
    u16 k = 0;
    while (log_replay(night, k, &r)) k++;
    return k;
}
