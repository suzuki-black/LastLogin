/* SPDX-License-Identifier: MIT */
/* test_save.c — セーブの封と検査（core/save.c）: 封をすれば通る・1 ビットでも変われば落ちる・版の範囲 */
#include "check.h"
#include "core/save.h"

int main(void)
{
    SaveData s;
    unsigned i;
    save_new(&s);
    CHECK(s.clock == NIGHT_START_MIN && s.night == 0);
    s.night = 3;
    s.handle[0] = 'K';
    save_seal(&s);
    CHECK(save_valid(&s));
    CHECK(s.game_ver[0] == GAME_VER_MAJOR && s.game_ver[1] == GAME_VER_MINOR && s.game_ver[2] == GAME_VER_PATCH);
    /* crc 以外のどのバイトの 1 ビットが変わっても落ちる */
    for (i = 0; i < sizeof s; i++) {
        unsigned char *p = (unsigned char *)&s;
        if (p + i == (unsigned char *)&s.crc || p + i == (unsigned char *)&s.crc + 1) continue;
        p[i] ^= 0x10;
        CHECK(!save_valid(&s));
        p[i] ^= 0x10;
    }
    CHECK(save_valid(&s));
    /* 封をし直しても同じ CRC（crc の欄を 0 とみなして計算する） */
    {
        u16 c = s.crc;
        save_seal(&s);
        CHECK(s.crc == c);
    }
    /* 知らない版は読まない */
    s.version = SAVE_VERSION + 1;
    s.crc = save_crc(&s);
    CHECK(!save_valid(&s));
    s.version = 0;
    CHECK(!save_valid(&s));
    /* ハンドル名の終わりが壊れていたら読まない（文字列として使う前に止める） */
    save_new(&s);
    save_seal(&s);
    s.handle[HANDLE_MAX] = 'X';
    s.crc = save_crc(&s);
    CHECK(!save_valid(&s));
    CHECK(sizeof(SaveData) <= 3 * 512);       /* スロット 1 つは 3 セクタ（ui/savedisk.c） */
    CHECK_DONE("save");
    return 0;
}
