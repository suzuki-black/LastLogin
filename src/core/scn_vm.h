/* SPDX-License-Identifier: MIT */
/* scn_vm.h — シナリオの実行器（仕様 §6.2）。ハード非依存: sys/ を呼ばず、夜のバイトコードは scn_night() で受け取る。
 * 文章は RAM に展開しない。チャットの 1 行は文字列の id と話者と時刻だけを g_log に持つ。 */
#ifndef CORE_SCN_VM_H
#define CORE_SCN_VM_H
#include "../types.h"
#include "../config.h"

#define LOG_MAX   64        /* その夜のチャットの行（古いものから落とす） */
#define SPK_PLAYER 0
#define SPK_SYS   0xFE
#define LR_SAY    0         /* 発言の 1 行目 */
#define LR_CONT   1         /* 発言の続きの行 */
#define LR_SYS    2         /* システムの行 */
#define LR_ENTER  3         /* 〜さんが入室しました */
#define LR_LEAVE  4         /* 〜さんが退室しました */
#define LR_ASK    5         /* 自分の依頼・突きつけ（text = 頼む文、spk = 相手） */
#define LR_WHISPER 6        /* 人物からプレイヤーへのささやきの 1 行目 */
#define LR_ASKW   7         /* 自分のささやき（依頼・突きつけ・推理。spk = 相手） */
/* 入室の行の text: 下位 8 ビット = ホストを出す人物（なりすましなら実際に入った人）、ENTER_HOST = ホストを出す */
#define ENTER_HOST 0x100
typedef struct { u16 text; u8 spk; u8 kind; u16 time; } LogRow;

typedef struct {
    u8  night, nblocks, pos;     /* 夜・出来事の数・次に見る出来事 */
    u16 end;                     /* 切断の時刻（延長すると延びる） */
    u8  dial, bgm, year, mon, day, wday;
    u8  members;                 /* 入室者（ビット k = NPC k） */
    u8  host;                    /* リモートホストを出す */
    u16 choice;                  /* 答えを待っている選択肢の命令の位置（0 = なし） */
    u8  choice_no, choices;      /* その選択肢がこの夜の何番目か / ここまでに出た数 */
    u16 say_body;                /* 選んだ発言の返事（次のリロードで実行。0 = なし） */
    u16 say_text, say_time;
    u8  req_bgm, req_pcm;        /* 画面へのお願い（0xFF = なし。bgm 0 = 止める） */
    u8  log_n, log_new;          /* g_log の行数 / まだ画面に出していない行数 */
    u8  last_spk;
    u8  skip;                    /* 消えた人物の発言の続きの行を飛ばしている */
} ScnVm;

extern ScnVm g_vm;
extern LogRow g_log[LOG_MAX];

const u8 *scn_night(u8 night);  /* 夜のバイトコードの先頭（MSX: 窓 8000h に載せる / PC: ファイル） */

void vm_start(u8 night);        /* 夜の始め（g_save.night の夜） */
void vm_reload(void);           /* 自分の発言を流し、g_save.clock までの出来事を出す */
u8   vm_choice_n(void);         /* 答えを待っている選択肢の数（0 = なし） */
u16  vm_choice_text(u8 k);      /* k = 1..n の本文の id */
void vm_choose(u8 k);           /* 選んだ（次の vm_reload で自分の行と返事が出る） */
void vm_exec(const u8 *p, u16 time);   /* 効果の命令の列を実行する（依頼の報告が届いたとき） */
void vm_log_ask(u16 text, u16 npc);    /* 自分の依頼・突きつけの発言を足す（LR_ASK） */
u8   vm_gone(u8 npc, u8 night, u16 time); /* その時刻にはもう消えているか */
u8   talk_count(void);          /* 主人公が発言した回数（core/scn_cond.c。顔なじみの度合い） */
#endif
