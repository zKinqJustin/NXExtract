/*
 * hfs.h
 *
 * Copyright (c) 2020-2026, DarkMatterCore <pabloacurielz@gmail.com>.
 *
 * This file is part of nxdumptool (https://github.com/DarkMatterCore/nxdumptool).
 *
 * nxdumptool is free software: you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or
 * (at your option) any later version.
 *
 * nxdumptool is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 * GNU General Public License for more details.
 *
 * You should have received a copy of the GNU General Public License
 * along with this program.  If not, see <https://www.gnu.org/licenses/>.
 */

#pragma once

#ifndef __HFS_H__
#define __HFS_H__

#ifdef __cplusplus
extern "C" {
#endif

#define HFS0_MAGIC  0x48465330

typedef struct {
    u32 magic;
    u32 entry_count;
    u32 name_table_size;
    u8 reserved[0x4];
} HashFileSystemHeader;

NXDT_ASSERT(HashFileSystemHeader, 0x10);

typedef struct {
    u64 offset;
    u64 size;
    u32 name_offset;
    u32 hash_target_size;
    u64 hash_target_offset;
    u8 hash[SHA256_HASH_SIZE];
} HashFileSystemEntry;

NXDT_ASSERT(HashFileSystemEntry, 0x40);

typedef enum : u8 {
    HashFileSystemPartitionType_None   = 0,
    HashFileSystemPartitionType_Root   = 1,
    HashFileSystemPartitionType_Update = 2,
    HashFileSystemPartitionType_Logo   = 3,
    HashFileSystemPartitionType_Normal = 4,
    HashFileSystemPartitionType_Secure = 5,
    HashFileSystemPartitionType_Count  = 6
} HashFileSystemPartitionType;

typedef struct {
    HashFileSystemPartitionType type;
    char *name;
    u64 offset;
    u64 size;
    u64 header_size;
    u8 *header;
} HashFileSystemContext;

bool hfsReadPartitionData(HashFileSystemContext *ctx, void *out, u64 read_size, u64 offset);

bool hfsReadEntryData(HashFileSystemContext *ctx, const HashFileSystemEntry *fs_entry, void *out, u64 read_size, u64 offset);

bool hfsGetEntryIndexByName(const HashFileSystemContext *ctx, const char *name, u32 *out_idx);

bool hfsGetTotalDataSize(const HashFileSystemContext *ctx, u64 *out_size);

const char *hfsGetPartitionNameString(HashFileSystemPartitionType hfs_partition_type);

NX_INLINE void hfsFreeContext(HashFileSystemContext *ctx)
{
    if (!ctx) return;
    if (ctx->name) free(ctx->name);
    if (ctx->header) free(ctx->header);
    memset(ctx, 0, sizeof(HashFileSystemContext));
}

NX_INLINE bool hfsIsValidContext(const HashFileSystemContext *ctx)
{
    return (ctx && ctx->type > HashFileSystemPartitionType_None && ctx->type < HashFileSystemPartitionType_Count && ctx->name && ctx->size && ctx->header_size && ctx->header);
}

NX_INLINE u32 hfsGetEntryCount(const HashFileSystemContext *ctx)
{
    return (hfsIsValidContext(ctx) ? ((const HashFileSystemHeader*)ctx->header)->entry_count : 0);
}

NX_INLINE const HashFileSystemEntry *hfsGetEntryByIndex(const HashFileSystemContext *ctx, u32 idx)
{
    return (idx < hfsGetEntryCount(ctx) ? (const HashFileSystemEntry*)(ctx->header + sizeof(HashFileSystemHeader) + (idx * sizeof(HashFileSystemEntry))) : NULL);
}

NX_INLINE const char *hfsGetNameTable(const HashFileSystemContext *ctx)
{
    u32 entry_count = hfsGetEntryCount(ctx);
    return (entry_count ? (const char*)(ctx->header + sizeof(HashFileSystemHeader) + (entry_count * sizeof(HashFileSystemEntry))) : NULL);
}

NX_INLINE u32 hfsGetNameTableSize(const HashFileSystemContext *ctx)
{
    return (hfsIsValidContext(ctx) ? ((const HashFileSystemHeader*)ctx->header)->name_table_size : 0);
}

NX_INLINE const char *hfsGetEntryName(const HashFileSystemContext *ctx, const HashFileSystemEntry *fs_entry)
{
    const char *name_table = hfsGetNameTable(ctx);
    if (!name_table || !fs_entry || fs_entry->name_offset >= hfsGetNameTableSize(ctx) || !name_table[fs_entry->name_offset]) return NULL;
    return (name_table + fs_entry->name_offset);
}

NX_INLINE const char *hfsGetEntryNameByIndex(const HashFileSystemContext *ctx, u32 idx)
{
    const HashFileSystemEntry *fs_entry = hfsGetEntryByIndex(ctx, idx);
    const char *name_table = hfsGetNameTable(ctx);
    return ((fs_entry && name_table) ? (name_table + fs_entry->name_offset) : NULL);
}

NX_INLINE const HashFileSystemEntry *hfsGetEntryByName(const HashFileSystemContext *ctx, const char *name)
{
    u32 idx = 0;
    return (hfsGetEntryIndexByName(ctx, name, &idx) ? hfsGetEntryByIndex(ctx, idx) : NULL);
}

#ifdef __cplusplus
}
#endif

#endif
