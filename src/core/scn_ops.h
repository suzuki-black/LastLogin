/* SPDX-License-Identifier: MIT */
/* scn_ops.h — シナリオのバイトコードの命令の番号（tools/build_scn.py の OP / COND / OPEN と揃える） */
#ifndef CORE_SCN_OPS_H
#define CORE_SCN_OPS_H
#define OP_SAY 1
#define OP_CONT 2
#define OP_SYS 3
#define OP_SET 4
#define OP_CLR 5
#define OP_CLUE 6
#define OP_TRUST 7
#define OP_COUNT 8
#define OP_ENTER 9
#define OP_LEAVE 10
#define OP_BGM 11
#define OP_PCM 12
#define OP_HOST 13
#define OP_CHOICE 14
#define OP_OPEN 15
#define OP_ENTERBY 16       /* なりすましの入室（人物, 実際に入った人） */
#define OP_GONE 17          /* 消える（人物） */
#define OP_PANIC 18         /* 動揺（人物, 増やす数） */
#define C_GONE 15           /* 条件: 消えたか（人物） */
#define C_TALKED 16         /* 条件: 主人公が発言した回数（全部の夜。顔なじみの度合い。DECISIONS #67） */
#define OP_END 0xFF
#define OPEN_MAIL 1
#define OPEN_BBS 2
#define OPEN_WEB 3
#define OPEN_LOG 4
#define OPEN_MEMO 5
#define OPEN_PEOPLE 6
#define OPEN_WHISPER 7         /* ささやき（第 10 夜から） */
#define OPEN_VERDICT 0         /* 推理の提出（第 12 夜） */
#define SPK_WHISPER 0x40       /* OP_SAY の話者に足す: プレイヤーへのささやき */
#define NIGHT_HDR_SIZE 9
#endif
