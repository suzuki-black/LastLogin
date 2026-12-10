/* SPDX-License-Identifier: MIT */
/* ending.h — 推理の提出と結末の判定（仕様 §9, docs/ENDING_FORMAT.md）。提出の答えはカウンタ N_V* に入れ、
 * 結末の表（tools/build_end.py）を上から見て最初に合った結末を選ぶ。ハード非依存 */
#ifndef CORE_ENDING_H
#define CORE_ENDING_H
#include "../types.h"
/* 答えの値（tools/build_end.py の VALUES と揃える）。①②④ は人物の番号（NPC_SHION = シオン本人）か次の値 */
#define V_OUTSIDER 9            /* ①②: 外部の誰か / ④: 誰もいない */
#define V_EVENT 1               /* ③ 事件 */
#define V_ACCIDENT 2            /* ③ 事故 */
#define V_VANISH 3              /* ③ 自分から消えた */
#define V_STAGED 4              /* ③ 自作自演 */
#define V_TO_ALL 9              /* ⑥ 部屋の全員の前で言う（1〜8 = その人に警察へ行ってもらう） */
#define V_TO_ONLY 10            /* ⑥ 本人にだけ言う（ささやき） */
#define V_TO_NOONE 11           /* ⑥ 誰にも言わない */
#define EV_MAX 3                /* 添える証拠（メモ）の数 */
#define END_NONE 0xFF
u8   ending_lurk(void);          /* 第 1 夜を一度も発言しないまま終えたか（そうなら印を立てる） */
#define LS_TEXT 0               /* 行の形 */
#define LS_HEAD 1
#define LS_BREAK 2

const u8 *scn_end(void);        /* 結末の表の先頭（MSX: 窓 8000h に載せる / PC: ファイル） */
u8   ending_count(void);
u8   ending_strong(u8 clue);    /* 強い証拠の手がかりか */
u8   ending_eval(void);         /* N_VE1〜3（手がかり + 1）から N_VSTRONG・N_VEV を数え、結末の番号を返す */
u16  ending_lines(u8 which);    /* 行の列の位置（which = 結末の番号 / 0xFE = 結末の後 / 0xFD = スタッフロール） */
#endif
