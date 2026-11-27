/* SPDX-License-Identifier: MIT */
/* savedisk.h — セーブディスクの識別・A/B スロットの読み書き（仕様 §10） */
#ifndef SAVEDISK_H
#define SAVEDISK_H
#include "../types.h"
#define SD_LOADED   0   /* 読めた */
#define SD_NEW      1   /* 識別はあるがセーブが無い／壊れている */
#define SD_NOID     2   /* セーブディスクではない（初回の保存で作ってよいか聞く） */
#define SD_NODISK   3   /* ディスク無し・FDD 無し */
#define SD_ERROR    4

void savedisk_boot(void);           /* 起動時: 読めれば g_save に入れる。読めなければ save_new */
u8   savedisk_save(u8 allow_new);   /* 戻り値 DISK_*。allow_new = 0 ならファイルを作らず DISK_NEWFILE を返す */
#endif
