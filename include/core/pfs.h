/*
 * pfs.h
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

#ifndef __PFS_H__
#define __PFS_H__

#include "nca_storage.h"

#ifdef __cplusplus
extern "C" {
#endif

#define PFS0_MAGIC  0x50465330

typedef struct {
    u32 magic;
    u32 entry_count;
    u32 name_table_size;
    u8 reserved[0x4];
} PartitionFileSystemHeader;

NXDT_ASSERT(PartitionFileSystemHeader, 0x10);

typedef struct {
    u64 offset;
    u64 size;
    u32 name_offset;
    u8 reserved[0x4];
} PartitionFileSystemEntry;

NXDT_ASSERT(PartitionFileSystemEntry, 0x18);

typedef struct {
    NcaStorageContext storage_ctx;
    NcaFsSectionContext *nca_fs_ctx;
    u64 offset;
    u64 size;
    bool is_exefs;
    u64 header_size;
    u8 *header;
} PartitionFileSystemContext;

typedef struct {
    PartitionFileSystemHeader header;
    PartitionFileSystemEntry *entries;
    char *name_table;
    u64 fs_size;
} PartitionFileSystemImageContext;

bool pfsInitializeContext(PartitionFileSystemContext *out, NcaFsSectionContext *nca_fs_ctx);

bool pfsReadPartitionData(PartitionFileSystemContext *ctx, void *out, u64 read_size, u64 offset);

bool pfsReadEntryData(PartitionFileSystemContext *ctx, const PartitionFileSystemEntry *fs_entry, void *out, u64 read_size, u64 offset);

bool pfsGetEntryIndexByName(const PartitionFileSystemContext *ctx, const char *name, u32 *out_idx);

bool pfsGetTotalDataSize(const PartitionFileSystemContext *ctx, u64 *out_size);

bool pfsGenerateEntryPatch(PartitionFileSystemContext *ctx, const PartitionFileSystemEntry *fs_entry, const void *data, u64 data_size, u64 data_offset, NcaHierarchicalSha256Patch *out);

bool pfsAddEntryInformationToImageContext(PartitionFileSystemImageContext *ctx, const char *entry_name, u64 entry_size, u32 *out_entry_idx);

bool pfsUpdateEntryNameFromImageContext(PartitionFileSystemImageContext *ctx, u32 entry_idx, const char *new_entry_name);

bool pfsWriteImageContextHeaderToMemoryBuffer(const PartitionFileSystemImageContext *ctx, void *buf, u64 buf_size, u64 *out_header_size);

NX_INLINE void pfsFreeContext(PartitionFileSystemContext *ctx)
{
    if (!ctx) return;
    ncaStorageFreeContext(&(ctx->storage_ctx));
    if (ctx->header) free(ctx->header);
    memset(ctx, 0, sizeof(PartitionFileSystemContext));
}

NX_INLINE bool pfsIsValidContext(const PartitionFileSystemContext *ctx)
{
    return (ctx && ncaStorageIsValidContext(&(ctx->storage_ctx)) && ctx->nca_fs_ctx == ctx->storage_ctx.nca_fs_ctx && \
            ctx->storage_ctx.base_storage_type == NcaStorageBaseStorageType_Regular && ctx->size && ctx->header_size && ctx->header);
}

NX_INLINE u32 pfsGetEntryCount(const PartitionFileSystemContext *ctx)
{
    return (pfsIsValidContext(ctx) ? ((const PartitionFileSystemHeader*)ctx->header)->entry_count : 0);
}

NX_INLINE const PartitionFileSystemEntry *pfsGetEntryByIndex(const PartitionFileSystemContext *ctx, u32 idx)
{
    return (idx < pfsGetEntryCount(ctx) ? (const PartitionFileSystemEntry*)(ctx->header + sizeof(PartitionFileSystemHeader) + (idx * sizeof(PartitionFileSystemEntry))) : NULL);
}

NX_INLINE const char *pfsGetNameTable(const PartitionFileSystemContext *ctx)
{
    u32 entry_count = pfsGetEntryCount(ctx);
    return (entry_count ? (const char*)(ctx->header + sizeof(PartitionFileSystemHeader) + (entry_count * sizeof(PartitionFileSystemEntry))) : NULL);
}

NX_INLINE u32 pfsGetNameTableSize(const PartitionFileSystemContext *ctx)
{
    return (pfsIsValidContext(ctx) ? ((const PartitionFileSystemHeader*)ctx->header)->name_table_size : 0);
}

NX_INLINE const char *pfsGetEntryName(const PartitionFileSystemContext *ctx, const PartitionFileSystemEntry *fs_entry)
{
    const char *name_table = pfsGetNameTable(ctx);
    if (!name_table || !fs_entry || fs_entry->name_offset >= pfsGetNameTableSize(ctx) || !name_table[fs_entry->name_offset]) return NULL;
    return (name_table + fs_entry->name_offset);
}

NX_INLINE const char *pfsGetEntryNameByIndex(const PartitionFileSystemContext *ctx, u32 idx)
{
    const PartitionFileSystemEntry *fs_entry = pfsGetEntryByIndex(ctx, idx);
    const char *name_table = pfsGetNameTable(ctx);
    return ((fs_entry && name_table) ? (name_table + fs_entry->name_offset) : NULL);
}

NX_INLINE const PartitionFileSystemEntry *pfsGetEntryByName(const PartitionFileSystemContext *ctx, const char *name)
{
    u32 idx = 0;
    return (pfsGetEntryIndexByName(ctx, name, &idx) ? pfsGetEntryByIndex(ctx, idx) : NULL);
}

NX_INLINE void pfsWriteEntryPatchToMemoryBuffer(const PartitionFileSystemContext *ctx, NcaHierarchicalSha256Patch *patch, void *buf, u64 buf_size, u64 buf_offset)
{
    if (!pfsIsValidContext(ctx)) return;
    ncaWriteHierarchicalSha256PatchToMemoryBuffer(ctx->nca_fs_ctx->nca_ctx, patch, buf, buf_size, buf_offset);
}

NX_INLINE void pfsFreeEntryPatch(NcaHierarchicalSha256Patch *patch)
{
    ncaFreeHierarchicalSha256Patch(patch);
}

NX_INLINE void pfsFreeImageContext(PartitionFileSystemImageContext *ctx)
{
    if (!ctx) return;
    if (ctx->entries) free(ctx->entries);
    if (ctx->name_table) free(ctx->name_table);
    memset(ctx, 0, sizeof(PartitionFileSystemImageContext));
}

NX_INLINE void pfsInitializeImageContext(PartitionFileSystemImageContext *ctx)
{
    if (!ctx) return;
    pfsFreeImageContext(ctx);
    ctx->header.magic = __builtin_bswap32(PFS0_MAGIC);
}

NX_INLINE u32 pfsGetEntryCountFromImageContext(const PartitionFileSystemImageContext *ctx)
{
    return (ctx ? ctx->header.entry_count : 0);
}

NX_INLINE const PartitionFileSystemEntry *pfsGetEntryByIndexFromImageContext(const PartitionFileSystemImageContext *ctx, u32 idx)
{
    return (idx < pfsGetEntryCountFromImageContext(ctx) ? &(ctx->entries[idx]) : NULL);
}

NX_INLINE const char *pfsGetEntryNameByIndexFromImageContext(const PartitionFileSystemImageContext *ctx, u32 idx)
{
    const PartitionFileSystemEntry *fs_entry = pfsGetEntryByIndexFromImageContext(ctx, idx);
    return ((fs_entry && ctx->name_table) ? (ctx->name_table + fs_entry->name_offset) : NULL);
}

#ifdef __cplusplus
}
#endif

#endif
