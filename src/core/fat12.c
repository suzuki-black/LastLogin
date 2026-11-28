/* SPDX-License-Identifier: MIT */
/* fat12.c — セーブディスクの FAT12（fat12.h）。バッファは g_sector 1 枚だけで、FAT はセクタ単位で読み書きする。
 * 対応するのは 2DD 720KB と 1DD 360KB の標準の形だけ（BPB が完全に一致し、FAT の先頭が「メディア ID, FF, FF」）。
 * それ以外のディスクには書かない（DECISIONS #21）。クラスタの番号は使う前に毎回 2 <= c < クラスタ数 + 2 を確かめる。
 * 前作の fat12.c から、以前の版の形（セクタを直接書いていた頃）を引き継ぐ部分を除き、BPB の確かめを厳しくしたもの。 */
#include "fat12.h"
#include "../far.h"
#include "../sys/disk.h"

#define NO_SEC   0xFFFFu
#define FAT_EOC  0xFFFu
#define ENT_SIZE 32

static const u8 file_name[11] = { 'L', 'L', 'S', 'A', 'V', 'E', ' ', ' ', 'D', 'A', 'T' };

static u16 rd16(const u8 *p) { return (u16)(p[0] | (p[1] << 8)); }
static void wr16(u8 *p, u16 v) { p[0] = (u8)v; p[1] = (u8)(v >> 8); }

static u8 flush(void)
{
    if (!g_fat.dirty) return DISK_OK;
    g_fat.dirty = 0;
    return disk_write(g_fat.cache, 1, g_sector);
}

static u8 load(u16 s)
{
    u8 e;
    if (s == g_fat.cache) return DISK_OK;
    e = flush();
    if (e != DISK_OK) return e;
    g_fat.cache = NO_SEC;
    e = disk_read(s, 1, g_sector);
    if (e == DISK_OK) g_fat.cache = s;
    return e;
}

/* FAT12 の 1 項目は 12 ビット。クラスタ c は c × 1.5 バイト目から（セクタの境目をまたぐことがある） */
static u8 fat_get(u16 c, u16 *v)
{
    u16 off = (u16)(c + (c >> 1));
    u16 s = (u16)(g_fat.fat_start + (off >> 9));
    u16 i = off & 511;
    u8 lo, hi, e;
    if ((e = load(s)) != DISK_OK) return e;
    lo = g_sector[i];
    if (i == 511) {
        if ((e = load((u16)(s + 1))) != DISK_OK) return e;
        hi = g_sector[0];
    } else {
        hi = g_sector[i + 1];
    }
    *v = (u16)(lo | (hi << 8));
    *v = (c & 1) ? (u16)(*v >> 4) : (u16)(*v & 0x0FFF);
    return DISK_OK;
}

static u8 fat_put(u8 copy, u16 c, u16 v)
{
    u16 off = (u16)(c + (c >> 1));
    u16 s = (u16)(g_fat.fat_start + copy * g_fat.spf + (off >> 9));
    u16 i = off & 511;
    u8 e;
    if ((e = load(s)) != DISK_OK) return e;
    g_sector[i] = (c & 1) ? (u8)((g_sector[i] & 0x0F) | (v << 4)) : (u8)v;
    g_fat.dirty = 1;
    if (i == 511) {
        if ((e = load((u16)(s + 1))) != DISK_OK) return e;
        i = 0;
    } else {
        i++;
    }
    g_sector[i] = (c & 1) ? (u8)(v >> 4) : (u8)((g_sector[i] & 0xF0) | ((v >> 8) & 0x0F));
    g_fat.dirty = 1;
    return DISK_OK;
}

static u8 same(const u8 *a, const u8 *b, u8 n)
{
    while (n--) if (*a++ != *b++) return 0;
    return 1;
}

static u16 first_sec(u16 c) { return (u16)(g_fat.data_start + (c - 2) * g_fat.spc); }

/* 受け付けるディスクの形は 2 つだけ（DECISIONS #21）。BPB はただのデータで何でも書けるので、
 * 範囲で確かめて計算するのでなく、下の表と全部一致したときだけ使い、配置もこの表から決める */
typedef struct { u16 total; u8 media; u8 spf; } DiskForm;
static const DiskForm forms[2] = {
    { 1440, 0xF9, 3 },          /* 2DD 720KB: FAT 1〜3・4〜6 / ルート 7〜13 / データ 14〜 */
    { 720,  0xF8, 2 },          /* 1DD 360KB: FAT 1〜2・3〜4 / ルート 5〜11 / データ 12〜 */
};
#define FORM_SPC      2
#define FORM_NFAT     2
#define FORM_ROOT_ENT 112
#define FORM_ROOT_SECS 7        /* 112 項目 × 32 バイト ÷ 512 */

/* 形が合えば g_fat に配置を入れてメディア ID を返す。合わなければ 0 */
static u8 parse_bpb(void)
{
    const u8 *b = g_sector;
    u8 k;
    if (rd16(b + 11) != 512 || b[13] != FORM_SPC || rd16(b + 14) != 1 || b[16] != FORM_NFAT ||
        rd16(b + 17) != FORM_ROOT_ENT) return 0;
    for (k = 0; k < 2; k++) {
        const DiskForm *f = &forms[k];
        if (rd16(b + 19) != f->total || b[21] != f->media || rd16(b + 22) != f->spf) continue;
        g_fat.spc = FORM_SPC;
        g_fat.nfat = FORM_NFAT;
        g_fat.spf = f->spf;
        g_fat.fat_start = 1;
        g_fat.root_start = (u16)(1 + FORM_NFAT * f->spf);
        g_fat.root_secs = FORM_ROOT_SECS;
        g_fat.data_start = (u16)(g_fat.root_start + FORM_ROOT_SECS);
        g_fat.nclus = (u16)((f->total - g_fat.data_start) / FORM_SPC);
        return f->media;
    }
    return 0;
}

/* FAT の先頭が「メディア ID, FF, FF」か（MSX-DOS1 と同じ確かめ。2 枚とも見る） */
static u8 fat_head_ok(u8 media)
{
    u8 k;
    for (k = 0; k < g_fat.nfat; k++) {
        if (load((u16)(g_fat.fat_start + k * g_fat.spf)) != DISK_OK) return 0;
        if (g_sector[0] != media || g_sector[1] != 0xFF || g_sector[2] != 0xFF) return 0;
    }
    return 1;
}

/* ルートで LLSAVE.DAT を探す（見つかれば先頭クラスタ、無ければ 0）。free には最初の空き（無ければ NO_SEC）を返す */
static u8 find_entry(u16 *clus, u16 *free_sec, u8 *free_k)
{
    u16 s;
    u8 k, e;
    *clus = 0;
    *free_sec = NO_SEC;
    for (s = 0; s < g_fat.root_secs; s++) {
        if ((e = load((u16)(g_fat.root_start + s))) != DISK_OK) return e;
        for (k = 0; k < 512 / ENT_SIZE; k++) {
            const u8 *p = g_sector + k * ENT_SIZE;
            if (p[0] == 0x00 || p[0] == 0xE5) {
                if (*free_sec == NO_SEC) { *free_sec = (u16)(g_fat.root_start + s); *free_k = k; }
                if (p[0] == 0x00) return DISK_OK;       /* ここから先は使われていない */
                continue;
            }
            if (p[11] & 0x18) continue;                 /* ボリューム名・ディレクトリ */
            if (same(p, file_name, 11)) { *clus = rd16(p + 26); return DISK_OK; }
        }
    }
    return DISK_OK;
}

FAR(u8, fat_open, (void))
{
    u16 c, fs;
    u8 n, k, fk, e;
    g_fat.state = FS_BAD;
    g_fat.cache = NO_SEC;
    g_fat.dirty = 0;
    if ((e = load(0)) != DISK_OK) return e;
    if (!(k = parse_bpb())) return DISK_OK;
    if (!fat_head_ok(k)) return DISK_OK;
    if ((e = find_entry(&c, &fs, &fk)) != DISK_OK) return e;
    if (!c) {                                           /* ファイルが無い（初回の保存で作る） */
        g_fat.state = FS_NONE;
        return DISK_OK;
    }
    for (n = 0; n < FAT_FILE_SECS; ) {                  /* クラスタの鎖をたどってセクタを並べる */
        if (c < 2 || c >= g_fat.nclus + 2) return DISK_OK;   /* 短すぎる・壊れている */
        for (k = 0; k < g_fat.spc && n < FAT_FILE_SECS; k++) g_fat.sec[n++] = (u16)(first_sec(c) + k);
        if (n < FAT_FILE_SECS && (e = fat_get(c, &c)) != DISK_OK) return e;
    }
    g_fat.state = FS_FILE;
    return DISK_OK;
}

FAR(u8, fat_create, (const DateTime *dt))
{
    u16 clus[FAT_FILE_SECS], ds, c, v;
    u8 need, n, j, k, dk, e;
    u8 *p;
    if (g_fat.state == FS_FILE) return DISK_OK;
    if (g_fat.state == FS_BAD) return DISK_ERROR;
    need = (u8)((FAT_FILE_SECS + g_fat.spc - 1) / g_fat.spc);
    if ((e = find_entry(&c, &ds, &dk)) != DISK_OK) return e;
    if (ds == NO_SEC) return DISK_ERROR;                /* ルートが満杯 */
    n = 0;                                              /* 前から空いているクラスタを */
    for (c = 2; c < g_fat.nclus + 2 && n < need; c++) {
        if ((e = fat_get(c, &v)) != DISK_OK) return e;
        if (!v) clus[n++] = c;
    }
    if (n < need) return DISK_ERROR;                    /* 空きが足りない */
    for (k = 0; k < g_fat.nfat; k++) {                  /* FAT は全部の写しに同じ鎖を書く */
        for (j = 0; j < need; j++) {
            if ((e = fat_put(k, clus[j], j + 1 < need ? clus[j + 1] : FAT_EOC)) != DISK_OK) return e;
        }
    }
    if ((e = load(ds)) != DISK_OK) return e;
    p = g_sector + dk * ENT_SIZE;
    for (j = 0; j < ENT_SIZE; j++) p[j] = 0;
    for (j = 0; j < 11; j++) p[j] = file_name[j];
    p[11] = 0x20;                                       /* アーカイブ */
    wr16(p + 22, (u16)((dt->hour << 11) | (dt->min << 5) | (dt->sec >> 1)));
    wr16(p + 24, (u16)(((dt->year - 1980) << 9) | (dt->mon << 5) | dt->day));
    wr16(p + 26, clus[0]);
    wr16(p + 28, FAT_FILE_SECS * 512);
    g_fat.dirty = 1;
    if ((e = flush()) != DISK_OK) return e;
    for (n = 0, j = 0; j < need; j++) {
        for (k = 0; k < g_fat.spc && n < FAT_FILE_SECS; k++) g_fat.sec[n++] = (u16)(first_sec(clus[j]) + k);
    }
    g_fat.state = FS_FILE;
    return DISK_OK;
}
