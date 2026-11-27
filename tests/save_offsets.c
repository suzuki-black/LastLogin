/* SPDX-License-Identifier: MIT */
/* save_offsets.c — 自動試験（openmsx の Tcl）が読む SaveData の欄の位置を出す。
 * SDCC は構造体を詰めて並べるので、gcc でも -fpack-struct=1 で同じ並びにして offsetof を取る（前作 DECISIONS #48） */
#include <stdio.h>
#include <stddef.h>
#include "core/save.h"

int main(void)
{
    printf("set ::O(save_count) %u\n", (unsigned)offsetof(SaveData, save_count));
    printf("set ::O(night) %u\n", (unsigned)offsetof(SaveData, night));
    printf("set ::O(size) %u\n", (unsigned)sizeof(SaveData));
    return 0;
}
