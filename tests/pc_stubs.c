/* SPDX-License-Identifier: MIT */
/* pc_stubs.c — core/ を PC で動かすための sys/ の代わり。ディスクは g_pc_disk（2DD のイメージ）に読み書きする */
#include <string.h>
#include "core/save.h"
#include "core/fat12.h"
#include "sys/disk.h"

SaveData g_save;
FatInfo g_fat;
u8 g_sector[512];
u8 *g_pc_disk;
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
