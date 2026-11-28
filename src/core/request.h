/* SPDX-License-Identifier: MIT */
/* request.h — 依頼と突きつけ（仕様 §7.2, §8.2, docs/REQUEST_FORMAT.md）。結果は表の上から最初に合った行で決まり、
 * 報告は頼んだ人物からのメールで、決まった時刻に届く（乱数は使わない）。ハード非依存 */
#ifndef CORE_REQUEST_H
#define CORE_REQUEST_H
#include "../types.h"
#define VIA_CHAT 1
#define VIA_MAIL 2
#define VIA_WHISPER 3          /* チャットのささやき: すぐ届き、相手にしか見えない（表の mail の行にも合う） */
#define PK_RESULT 1             /* PendingReq.kind: 依頼の結果の行 */
#define PK_CONTRA 2             /* 突きつけの行 */
#define PK_REPORT 3             /* 報告だけ（断り・流す） */
#define REQ_NONE 0xFF

extern u8 g_req_target;         /* 条件の trust>=n の「頼んだ相手」 */
extern u8 g_req_via;            /* いま頼む経路 VIA_* */

const u8 *scn_req(void);        /* 依頼の表の先頭（MSX: 窓 8000h に載せる / PC: ファイル） */
u8   req_types(void);           /* 依頼の種類の数 */
u16  req_label(u8 t);           /* 「何を？」の箱に出す文 */
u16  req_ask(u8 t);             /* 頼むときの発言（{相手} は 03h） */
u8   req_avail(u8 t, u8 npc);   /* いま、その人に頼めるか（並ぶ条件と、まだ頼んでいないか） */
void req_make(u8 t, u8 npc);    /* 頼む（経路は g_req_via） */
void contra_make(u8 a, u8 b);   /* 手がかり a と b を突きつける（相手は g_req_target、経路は g_req_via） */
void req_tick(void);            /* 届く時刻になった報告を届け、効果を出す（vm_reload から） */
u8   req_report_of(u8 doc);     /* その文書が報告なら、報告の番号（無ければ REQ_NONE） */
#endif
