/* SPDX-License-Identifier: MIT */
/* save.c — CRC16-CCITT で封をし、読み戻したデータの真偽を判定する。
 * crc の欄は 0 とみなして計算する（封をする前後で同じ値になるように）。 */
#include <stddef.h>
#include "save.h"
#include "../far.h"
#include "../data/scn_ids.h"

/* 版ごとの大きさ（添字 = 版 - 1）。次の版で欄を足したら、その最初の欄の offsetof をここに置く */
static const u16 save_size[] = {
    sizeof(SaveData),                /* v1 */
};

static u16 size_of(u16 version)
{
    if (version < 1 || version > SAVE_VERSION) return 0;
    return save_size[version - 1];
}

static u16 crc_byte(u16 crc, u8 b)
{
    u8 i;
    crc ^= (u16)b << 8;
    for (i = 0; i < 8; i++) {
        crc = (crc & 0x8000) ? (u16)((crc << 1) ^ 0x1021) : (u16)(crc << 1);
    }
    return crc;
}

u16 save_crc(const SaveData *s)
{
    const u8 *p = (const u8 *)s;
    const u8 *crc_at = (const u8 *)&s->crc;
    u16 crc = 0xFFFF;
    u16 i, n = size_of(s->version);
    for (i = 0; i < n; i++) {
        u8 b = (p + i == crc_at || p + i == crc_at + 1) ? 0 : p[i];
        crc = crc_byte(crc, b);
    }
    return crc;
}

void save_seal(SaveData *s)
{
    s->magic = SAVE_MAGIC;
    s->version = SAVE_VERSION;
    s->game_ver[0] = GAME_VER_MAJOR;
    s->game_ver[1] = GAME_VER_MINOR;
    s->game_ver[2] = GAME_VER_PATCH;
    s->crc = save_crc(s);
}

u8 save_valid(const SaveData *s)
{
    /* CRC は改ざんを防がない。添字に使う値はここで範囲を確かめる */
    return (u8)(s->magic == SAVE_MAGIC && size_of(s->version) && s->crc == save_crc(s) &&
                s->handle[HANDLE_MAX] == 0);
}

FAR(void, save_new, (SaveData *s))
{
    u8 *p = (u8 *)s;
    u16 i;
    for (i = 0; i < sizeof(SaveData); i++) p[i] = 0;
    s->magic = SAVE_MAGIC;
    s->version = SAVE_VERSION;
    static const u8 trust0[NPC_COUNT] = { NPC_TRUST0 };
    s->clock = NIGHT_START_MIN;
    s->rng = 0x19981123UL;
    for (i = 0; i < NPC_COUNT; i++) s->trust[i] = trust0[i];
}
