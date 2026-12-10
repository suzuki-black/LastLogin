/* SPDX-License-Identifier: MIT */
/* save_offsets.c — 自動試験（openmsx の Tcl）が読む SaveData の欄の位置を出す。
 * SDCC は構造体を詰めて並べるので、gcc でも -fpack-struct=1 で同じ並びにして offsetof を取る（前作 DECISIONS #48） */
#include <stdio.h>
#include <stddef.h>
#include "core/save.h"
#include "core/scn_vm.h"

int main(void)
{
    printf("set ::O(save_count) %u\n", (unsigned)offsetof(SaveData, save_count));
    printf("set ::O(night) %u\n", (unsigned)offsetof(SaveData, night));
    printf("set ::O(clock) %u\n", (unsigned)offsetof(SaveData, clock));
    printf("set ::O(clues) %u\n", (unsigned)offsetof(SaveData, clues));
    printf("set ::O(chosen) %u\n", (unsigned)offsetof(SaveData, chosen));
    printf("set ::O(memo) %u\n", (unsigned)offsetof(SaveData, memo));
    printf("set ::O(sites) %u\n", (unsigned)offsetof(SaveData, sites));
    printf("set ::O(req) %u\n", (unsigned)offsetof(SaveData, req));
    printf("set ::O(rpt_night) %u\n", (unsigned)offsetof(SaveData, rpt_night));
    printf("set ::O(opened) %u\n", (unsigned)offsetof(SaveData, opened));
    printf("set ::O(endings_seen) %u\n", (unsigned)offsetof(SaveData, endings_seen));
    printf("set ::O(settings) %u\n", (unsigned)offsetof(SaveData, settings));
    printf("set ::O(flags) %u\n", (unsigned)offsetof(SaveData, flags));
    printf("set ::O(counters) %u\n", (unsigned)offsetof(SaveData, counters));
    printf("set ::O(trust) %u\n", (unsigned)offsetof(SaveData, trust));
    printf("set ::O(vm_end) %u\n", (unsigned)offsetof(ScnVm, end));
    printf("set ::O(size) %u\n", (unsigned)sizeof(SaveData));
    return 0;
}
