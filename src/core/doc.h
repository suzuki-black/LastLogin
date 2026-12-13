/* SPDX-License-Identifier: MIT */
/* doc.h — 文書（メール・掲示板の書き込み・ホームページ。tools/build_doc.py）と、過去ログの再生。
 * ハード非依存: 文書の中身は scn_doc() で受け取る。画面はここから 1 行ずつ取り出して描く */
#ifndef CORE_DOC_H
#define CORE_DOC_H
#include "../types.h"
#include "scn_vm.h"

#define DK_MAIL 1
#define DK_POST 2
#define DK_PAGE 3
#define DA_SOUND  1         /* 録音の添付（arg = PCM_*）。arg = 0 は直前の録音の説明（音の説明の設定が入のとき、再生の後に出す） */
#define DA_IMAGE  2         /* 画像の 1 段（text = 何段目、arg = 画像、col = 左端の桁） */
#define DA_LINK   4         /* ページへのリンク（arg = ページ） */
#define DA_CLUE   8         /* 出したら手がかり（arg） */
#define DA_GUEST  16        /* そのサイトのゲストブックへ */
#define DA_SITE   32        /* 別のサイトへ（arg = 人物） */
#define DA_HEADER 64        /* メールのヘッダ（ヘッダを出すときだけ） */
#define DA_MARQUEE 128      /* 右から左へ流れる文字 */
#define DOC_NONE  0xFF
#define DOC_REPORT 0xFE     /* 見え始める夜がこれなら依頼の報告（DH_MIN = 報告の番号） */

/* 文書の見出し（build_doc.py の並びのとおり） */
#define DH_KIND 0
#define DH_WHO 1
#define DH_GROUP 2
#define DH_NO 3
#define DH_NIGHT 4
#define DH_MIN 5
#define DH_COND 7
#define DH_TITLE 9
#define DH_META 11
#define DH_META2 13
#define DH_COUNTER 15
#define DH_CINC 19
#define DH_BGM 20
#define DH_BG 21
#define DH_STATUS 22        /* ステータスバーに流す文（0 = 無し） */
#define DH_NROWS 24
#define DH_SIZE 26

#define DC_CONT 0x80        /* 行の桁の欄のビット 7: 前の行の続き（元の 1 行を折り返した 2 行目から） */
typedef struct { u16 text; u8 color, col, attr, arg; } DocRow;   /* col は桁だけ（DC_CONT は外してある） */

const u8 *scn_doc(u8 i);        /* 文書の先頭（MSX: 窓 8000h に載せる / PC: ファイル） */
extern u8 g_doc_count;          /* 文書の数（起動時に SCN0 の目次から。scn_doc_init） */
void scn_doc_init(void);
u8   doc_visible(u8 i);         /* いまの夜と時計で見えるか（条件も見る） */
u8   doc_list(u8 kind, u8 group, u8 *out, u8 max);   /* 見える文書を新しい順に。group = 0xFF なら組を問わない */
u8   doc_page(u8 site, u8 page);                     /* そのページの、いま見える最後の版（無ければ DOC_NONE） */
#define DOCLIST_MAX 40
extern u8 g_doclist[DOCLIST_MAX];
u8   doc_list_tmp(u8 kind, u8 group);                /* doc_list の結果を g_doclist に（別のバンクから呼ぶ入口） */
u16  doc_rows(u8 i);
u16  doc_when(u8 i);                                 /* 届いた日時（夜 × 2048 + 分） */
void doc_row(u8 i, u16 k, DocRow *r);                /* k 行目。手がかりの行なら手がかりを得る */
u16  doc_unit(u8 i, u16 k, u8 *n);                   /* k 行目を含む元の 1 行の、最初の行（*n = 行の数）。手がかりは得ない */
u16  doc_word(u8 i, u8 at);                          /* 見出しの 16bit の欄 */
u8   doc_byte(u8 i, u8 at);
u32  doc_counter(u8 i);                              /* アクセスカウンタ（夜ごとの増え方と、自分が開いた回数を足す） */

/* 過去ログ: その夜にチャットに出た k 行目（実行した出来事と選んだ発言から再生する）。無ければ 0 */
u8   log_replay(u8 night, u16 k, LogRow *out);
u16  log_rows(u8 night);
u8   log_clue(u8 night, u16 k);
u16  log_find_clue(u8 night, u8 clue);                       /* 手がかり clue の付いた発言の 1 行目（無ければ 0xFFFF） */
#define UNIT_MAX 4          /* チャットの 1 発言の行の数の上限（tools/build_scn.py の wrap の max_rows） */
u16  log_unit(u8 night, u16 k, u8 *n, LogRow *rows);         /* k 行目を含む発言の 1 行目（*n = 行の数。rows に行を入れる） */
u8   log_get(u16 night, u16 k);                      /* 別のバンクから: k 行目を g_logrow に */
u8   log_clue_far(u16 night, u16 k);                      /* その行を含む発言に付いている手がかり（無ければ 0xFF） */
u16  log_rows_far(u16 night);
u16  log_unit_far(u16 night, u16 k);                      /* 発言の行を g_unit に。1 行目 | (行の数 - 1) << 14 */
#define UNIT_HEAD(v) ((v) & 0x3FFF)
#define UNIT_N(v)    ((u8)(((v) >> 14) + 1))
#endif
