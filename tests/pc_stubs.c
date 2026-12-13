/* SPDX-License-Identifier: MIT */
/* pc_stubs.c — core/ を PC で動かすための sys/ の代わり。ディスクは g_pc_disk（2DD のイメージ）に読み書きする */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "core/scn_vm.h"
#include "core/doc.h"
#include "core/request.h"
#include "core/save.h"
#include "core/fat12.h"
#include "sys/disk.h"

SaveData g_save;
FatInfo g_fat;
u8 g_sector[512];
u8 *g_pc_disk;
ScnVm g_vm;
u8 g_doc_count;
u8 g_doclist[DOCLIST_MAX];
LogRow g_log[LOG_MAX];
LogRow g_logrow;
LogRow g_unit[4];

/* シナリオの PC 版: build/scn0.bin（ROM の SCN ページと同じもの）を読む。夜は 1 ページに収まっている前提 */
static unsigned char scn_pages[6][8192];
static void scn_load(void)
{
    static int loaded;
    if (!loaded) {
        int i;
        for (i = 0; i < 6; i++) {
            char path[64];
            FILE *f;
            snprintf(path, sizeof path, "build/scn%d.bin", i);
            f = fopen(path, "rb");
            if (!f) break;
            if (fread(scn_pages[i], 1, sizeof scn_pages[i], f) == 0) { fclose(f); break; }
            fclose(f);
        }
        if (i == 0) { fprintf(stderr, "pc_stubs: build/scn0.bin が無い（make を先に）\n"); exit(2); }
        loaded = 1;
    }
}

const u8 *scn_night(u8 night)
{
    const u8 *dir;
    scn_load();
    dir = scn_pages[0] + 1 + (night - 1) * 3;
    return scn_pages[dir[0]] + (dir[1] | (dir[2] << 8));
}

static const u8 *doc_dir(void)
{
    scn_load();
    return scn_pages[0] + 1 + scn_pages[0][0] * 3;
}

void scn_doc_init(void) { g_doc_count = doc_dir()[0]; }

static const u8 *table(int k)
{
    const u8 *d = doc_dir();
    const u8 *e = d + 2 + (d[0] | (d[1] << 8)) * 3 + k * 3;
    return scn_pages[e[0]] + (e[1] | (e[2] << 8));
}
const u8 *scn_req(void) { return table(0); }
const u8 *scn_end(void) { return table(1); }
u8 g_req_target, g_req_via;

const u8 *scn_doc(u8 i)
{
    const u8 *dir = doc_dir() + 2 + i * 3;
    return scn_pages[dir[0]] + (dir[1] | (dir[2] << 8));
}
u16 g_pc_disk_secs;

u8 disk_read(u16 sector, u8 count, u8 *buf)
{
    if (!g_pc_disk) return DISK_NODISK;
    if (sector + count > g_pc_disk_secs) return DISK_ERROR;
    memcpy(buf, g_pc_disk + (size_t)sector * 512, (size_t)count * 512);
    return DISK_OK;
}

u8 disk_write(u16 sector, u8 count, u8 *buf)
{
    if (!g_pc_disk) return DISK_NODISK;
    if (sector + count > g_pc_disk_secs) return DISK_ERROR;
    memcpy(g_pc_disk + (size_t)sector * 512, buf, (size_t)count * 512);
    return DISK_OK;
}
