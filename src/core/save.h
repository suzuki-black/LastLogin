/* SPDX-License-Identifier: MIT */
/* save.h — セーブデータ（仕様 §10）。CRC と版の判定はハード非依存（PC の単体テストでも同じコード）。
 * ★上位互換の決まり（前作 DECISIONS #78）: 公開した後は、欄は必ず末尾に足し、SAVE_VERSION を 1 上げ、
 *   save.c の save_size[] にその版の大きさを足す。古い版は「その版の大きさ」で検査して読み、
 *   あとから足した欄は 0 で始まる。 */
#ifndef CORE_SAVE_H
#define CORE_SAVE_H
#include "../types.h"
#include "../config.h"

#define SAVE_MAGIC    0x4C4C5356UL   /* "VSLL" */
#define SAVE_VERSION  1

/* 届くのを待っている依頼の結果・突きつけ・断り（kind = 0 は空き。core/request.c） */
typedef struct { u8 kind, idx, npc, night; u16 at; } PendingReq;
typedef struct { u8 stream; u8 night; u16 line; } MemoRef;              /* 写した行（stream = 0 は空き） */
typedef struct { u8 sex, age, job, same_as, trust; } PersonNote;        /* 人物メモ: プレイヤーのいまの考え（0 = 未記入） */

typedef struct {
    u32 magic; u16 version; u16 crc;
    char handle[HANDLE_MAX + 1];
    u8  night;                       /* 1 から。0 = まだ始めていない */
    u16 clock;                       /* ゲーム内の時計（その夜の 0:00 からの分。23:00 = 1380） */
    u8  extended;                    /* その夜に延長した */
    u8  flags[FLAG_BYTES];
    u8  counters[COUNTER_MAX];
    u8  clues[CLUE_BYTES];
    u16 readpos[STREAM_MAX];         /* ストリームごとの既読位置 */
    u8  trust[NPC_MAX];              /* 主人公への信頼度（0〜9） */
    u8  shaken[NPC_MAX];             /* 動揺 */
    u8  gone;                        /* 消えた・去った人物のビット */
    PendingReq req[REQ_PENDING_MAX];
    MemoRef memo[MEMO_MAX];
    PersonNote people[NPC_MAX];
    u8  settings;                    /* SET_* */
    u32 rng;                         /* 演出の乱数（筋には使わない） */
    u16 save_count;                  /* 保存した回数。A/B の交互と動作確認の目安 */
    u8  game_ver[3];
    u8  endings_seen;                /* 見た結末のビット（クリア後の記録） */
    u8  fired[NIGHT_MAX][NIGHT_FIRED_BYTES];   /* 夜ごとに、実行した出来事（過去ログの再生に使う） */
    u8  chosen[NIGHT_MAX][CHOICE_MAX / 2];     /* 夜ごとに、選んだ発言（4 ビットずつ。0 = 黙っていた） */
    u8  opened;                      /* 開いた情報源（ビット = core/scn_ops.h の OPEN_*） */
    u8  sites;                       /* ブックマークに入ったホームページ（ビット k = 人物 k+1） */
    u8  met;                         /* 一度でも部屋で会った人物（人物メモに並べる） */
    u8  visits[NPC_MAX];             /* 自分がその人のページを開いた回数（カウンタに足す） */
    u8  doc_seen[32];                /* 読んだ文書（メールの未読の印。文書 255 個まで） */
    u8  rpt_night[REPORT_MAX];       /* 報告のメールが届いた夜（0 = まだ） */
    u16 rpt_min[REPORT_MAX];         /* その夜の分 */
    u8  asked[REQ_TYPE_MAX];         /* 依頼の種類ごとに、もう頼んだ人物のビット */
    u8  gone_night[NPC_MAX];         /* 消えた夜（0 = 消えていない）。その時刻から発言も入室もしない */
    u16 gone_min[NPC_MAX];
} SaveData;

#define SET_AUTO_RELOAD 0x01
#define SET_BGM_OFF     0x02
#define SET_PCM_OFF     0x04
#define SET_NAV         0x10        /* ナビゲーションモード: 最短クリアの次の行動を色違いのポインタで指す（隠しコンフィグ。ui/nav.c） */
#define SET_CAPTION     0x08        /* 録音を再生した後に、音の説明を 1 行出す（タイトルで切り替える。SCENARIO.md §7.3） */

extern SaveData g_save;    /* 実体は ram.c（MSX）/ tests/pc_stubs.c（PC） */

u16 save_crc(const SaveData *s);
void save_seal(SaveData *s);
u8  save_valid(const SaveData *s);
void save_new(SaveData *s);
#endif
