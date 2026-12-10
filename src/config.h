/* SPDX-License-Identifier: MIT */
/* config.h — マジックナンバーの集約先（仕様 §13）。「仮」の数値を変えたら DECISIONS に 1 行残す */
#ifndef CONFIG_H
#define CONFIG_H

/* 版 */
#define GAME_VER_MAJOR      0
#define GAME_VER_MINOR      0
#define GAME_VER_PATCH      1

/* 画面（SCREEN 7: 512x212, 16 色。仕様 §2） */
#define SCREEN_W            512
#define SCREEN_H            212
#define TEXT_COLS           64          /* 半角の桁数（全角は 2 桁） */
#define TEXT_ROWS           13          /* 1 行 16 ドット */
#define ROW_H               16
#define ROW_Y(r)            ((u8)((r) * ROW_H + 2))   /* 13 行 = 208 ドット。上下 2 ドットずつ空ける */

/* メモリ */
#define RAM_BASE            0xC000
#define PAGE_SIZE           0x2000
#define PAGE_HDR_SIZE       16
#define WIN_CODE            0x6000
#define WIN_DATAA           0x8000
#define WIN_DATAB           0xA000
#define GLUT_ADDR           0xD9E0      /* 文字の色の表 32 バイト（ホットコードの枠 CC00h〜D9DFh の後ろ, sys/vdp_asm.s） */

/* 色（sys/vdp.c の表と揃える。発言者の名前の色に 5〜14 を使う） */
#define COL_BLACK   0
#define COL_NAVY    1
#define COL_DGRAY   2
#define COL_GRAY    3
#define COL_WHITE   4
#define COL_RED     5
#define COL_BROWN   6
#define COL_ORANGE  7
#define COL_YELLOW  8
#define COL_GREEN   9
#define COL_TEAL    10          /* 青緑（デスクトップの壁紙。ハルの名前の色にも） */
#define COL_CYAN    11
#define COL_BLUE    12
#define COL_PURPLE  13
#define COL_PINK    14
#define COL_CREAM   15

/* 自動テスト用（前作 DECISIONS #28, #48） */
#define BOOT_MAGIC          0x4C4C      /* "LL" */
#define UIS_BUSY            0           /* 描画・演出中 */
#define UIS_IDLE            1           /* 画面の update 待ち */
#define UIS_WAITKEY         2           /* 押下待ち */

/* 時間（仕様 §3。全部仮） */
#define NIGHT_START_MIN     (23 * 60)   /* 各夜は 23:00 に始まる */
#define RELOAD_MIN          2           /* リロード 1 回で進む分 */
#define EXTEND_MIN          30          /* 「延長」で延びる分（1 夜 1 回） */
#define AUTO_RELOAD_FRAMES  300         /* 自動リロードの間隔（5 秒） */
#define STORY_YEAR          1998

/* セーブ（仕様 §10） */
#define HANDLE_MAX          8           /* ハンドル名は半角 8 字まで */
#define FLAG_BYTES          32          /* フラグ 256 個 */
#define COUNTER_MAX         32
#define CLUE_BYTES          16          /* 手がかり 128 個 */
#define NPC_MAX             8
#define REQ_PENDING_MAX     8
#define MEMO_MAX            48
#define STREAM_MAX          48          /* 既読位置を持つストリームの数（仮。メール・掲示板・ページは Phase 2） */
#define NIGHT_MAX           12          /* 夜の数（仮。仕様 §3） */
#define NIGHT_FIRED_BYTES   16          /* 1 夜の出来事は 128 個まで（実行したかのビット） */
#define CHOICE_MAX          16          /* 1 夜の選択肢は 16 個まで（選んだ番号を 4 ビットずつ） */
#define REPORT_MAX          136         /* 依頼の報告のメール（断り・流すも含む。tools/build_req.py が数を確かめる）。顔なじみでない人の断り 7 通で 128 を超えた（DECISIONS #67） */
#define REQ_TYPE_MAX        16          /* 依頼の種類 */
#endif
