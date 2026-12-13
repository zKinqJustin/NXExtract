/*
 * romfs.h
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

#ifndef __ROMFS_H__
#define __ROMFS_H__

#include "nca_storage.h"

#ifdef __cplusplus
extern "C" {
#endif

#define ROMFS_OLD_HEADER_SIZE       0x28
#define ROMFS_HEADER_SIZE           0x50

#define ROMFS_VOID_ENTRY            UINT32_MAX

#define ROMFS_TABLE_ENTRY_ALIGNMENT 0x4

typedef struct {
    u32 header_size;
    u32 directory_bucket_offset;
    u32 directory_bucket_size;
    u32 directory_entry_offset;
    u32 directory_entry_size;
    u32 file_bucket_offset;
    u32 file_bucket_size;
    u32 file_entry_offset;
    u32 file_entry_size;
    u32 body_offset;
} RomFileSystemInformationOld;

NXDT_ASSERT(RomFileSystemInformationOld, ROMFS_OLD_HEADER_SIZE);

typedef struct {
    u64 header_size;
    u64 directory_bucket_offset;
    u64 directory_bucket_size;
    u64 directory_entry_offset;
    u64 directory_entry_size;
    u64 file_bucket_offset;
    u64 file_bucket_size;
    u64 file_entry_offset;
    u64 file_entry_size;
    u64 body_offset;
} RomFileSystemInformation;

NXDT_ASSERT(RomFileSystemInformation, ROMFS_HEADER_SIZE);

typedef struct {
    union {
        struct {
            RomFileSystemInformationOld old_format;
            u8 padding[ROMFS_OLD_HEADER_SIZE];
        };
        RomFileSystemInformation cur_format;
    };
} RomFileSystemHeader;

NXDT_ASSERT(RomFileSystemHeader, ROMFS_HEADER_SIZE);

typedef struct {
    u32 parent_offset;
    u32 next_offset;
    u32 directory_offset;
    u32 file_offset;
    u32 bucket_offset;
    u32 name_length;
    char name[];
} RomFileSystemDirectoryEntry;

NXDT_ASSERT(RomFileSystemDirectoryEntry, 0x18);

typedef struct {
    u32 parent_offset;
    u32 next_offset;
    u64 offset;
    u64 size;
    u32 bucket_offset;
    u32 name_length;
    char name[];
} RomFileSystemFileEntry;

NXDT_ASSERT(RomFileSystemFileEntry, 0x20);

typedef struct {
    bool is_patch;
    NcaStorageContext storage_ctx[2];
    NcaStorageContext *default_storage_ctx;
    u64 offset;
    u64 size;
    RomFileSystemHeader header;
    u64 dir_bucket_size;
    u32 *dir_bucket;
    u64 dir_table_size;
    RomFileSystemDirectoryEntry *dir_table;
    u64 file_bucket_size;
    u32 *file_bucket;
    u64 file_table_size;
    RomFileSystemFileEntry *file_table;
    u64 body_offset;
} RomFileSystemContext;

typedef struct {
    bool use_old_format_patch;
    bool written;
    NcaHierarchicalSha256Patch old_format_patch;
    NcaHierarchicalIntegrityPatch cur_format_patch;
} RomFileSystemFileEntryPatch;

typedef enum : u8 {
    RomFileSystemPathIllegalCharReplaceType_None               = 0,
    RomFileSystemPathIllegalCharReplaceType_IllegalFsChars     = 1,
    RomFileSystemPathIllegalCharReplaceType_KeepAsciiCharsOnly = 2,
    RomFileSystemPathIllegalCharReplaceType_Count              = 3
} RomFileSystemPathIllegalCharReplaceType;

bool romfsInitializeContext(RomFileSystemContext *out, NcaFsSectionContext *base_nca_fs_ctx, NcaFsSectionContext *patch_nca_fs_ctx);

bool romfsReadFileSystemData(RomFileSystemContext *ctx, void *out, u64 read_size, u64 offset);

bool romfsReadFileEntryData(RomFileSystemContext *ctx, const RomFileSystemFileEntry *file_entry, void *out, u64 read_size, u64 offset);

bool romfsGetTotalDataSize(RomFileSystemContext *ctx, bool only_updated, u64 *out_size);

bool romfsGetDirectoryDataSize(const RomFileSystemContext *ctx, const RomFileSystemDirectoryEntry *dir_entry, u64 *out_size);

const RomFileSystemDirectoryEntry *romfsGetDirectoryEntryByPath(const RomFileSystemContext *ctx, const char *path);

const RomFileSystemFileEntry *romfsGetFileEntryByPath(const RomFileSystemContext *ctx, const char *path);

bool romfsGeneratePathFromDirectoryEntry(const RomFileSystemContext *ctx, const RomFileSystemDirectoryEntry *dir_entry, char *out_path, size_t out_path_size, RomFileSystemPathIllegalCharReplaceType illegal_char_replace_type);

bool romfsGeneratePathFromFileEntry(const RomFileSystemContext *ctx, const RomFileSystemFileEntry *file_entry, char *out_path, size_t out_path_size, RomFileSystemPathIllegalCharReplaceType illegal_char_replace_type);

bool romfsIsFileEntryUpdated(RomFileSystemContext *ctx, const RomFileSystemFileEntry *file_entry, bool *out);

bool romfsGenerateFileEntryPatch(RomFileSystemContext *ctx, const RomFileSystemFileEntry *file_entry, const void *data, u64 data_size, u64 data_offset, RomFileSystemFileEntryPatch *out);

NX_INLINE void romfsFreeContext(RomFileSystemContext *ctx)
{
    if (!ctx) return;
    ncaStorageFreeContext(&(ctx->storage_ctx[0]));
    ncaStorageFreeContext(&(ctx->storage_ctx[1]));
    if (ctx->dir_bucket) free(ctx->dir_bucket);
    if (ctx->dir_table) free(ctx->dir_table);
    if (ctx->file_bucket) free(ctx->file_bucket);
    if (ctx->file_table) free(ctx->file_table);
    memset(ctx, 0, sizeof(RomFileSystemContext));
}

NX_INLINE bool romfsIsValidContext(const RomFileSystemContext *ctx)
{
    return (ctx && ncaStorageIsValidContext(ctx->default_storage_ctx) && ctx->size && ctx->dir_bucket_size && ctx->dir_bucket && ctx->dir_table_size && ctx->dir_table && \
            ctx->file_bucket_size && ctx->file_bucket && ctx->file_table_size && ctx->file_table && ctx->body_offset >= ctx->header.old_format.header_size && \
            ctx->body_offset < ctx->size);
}

NX_INLINE const void *romfsGetEntryByOffset(const RomFileSystemContext *ctx, void *entry_table, u64 entry_table_size, u64 entry_size, u64 entry_offset)
{
    if (!romfsIsValidContext(ctx) || !entry_table || !entry_table_size || !entry_size || (entry_offset + entry_size) > entry_table_size) return NULL;
    return ((const u8*)entry_table + entry_offset);
}

NX_INLINE const RomFileSystemDirectoryEntry *romfsGetDirectoryEntryByOffset(const RomFileSystemContext *ctx, u64 dir_entry_offset)
{
    return (ctx ? (const RomFileSystemDirectoryEntry*)romfsGetEntryByOffset(ctx, ctx->dir_table, ctx->dir_table_size, sizeof(RomFileSystemDirectoryEntry), dir_entry_offset) : NULL);
}

NX_INLINE const RomFileSystemFileEntry *romfsGetFileEntryByOffset(const RomFileSystemContext *ctx, u64 file_entry_offset)
{
    return (ctx ? (const RomFileSystemFileEntry*)romfsGetEntryByOffset(ctx, ctx->file_table, ctx->file_table_size, sizeof(RomFileSystemFileEntry), file_entry_offset) : NULL);
}

NX_INLINE void romfsWriteFileEntryPatchToMemoryBuffer(RomFileSystemContext *ctx, RomFileSystemFileEntryPatch *patch, void *buf, u64 buf_size, u64 buf_offset)
{
    if (!romfsIsValidContext(ctx) || ctx->is_patch || ctx->default_storage_ctx->base_storage_type != NcaStorageBaseStorageType_Regular || !patch || \
        (!patch->use_old_format_patch && ctx->default_storage_ctx->nca_fs_ctx->section_type != NcaFsSectionType_RomFs) || \
        (patch->use_old_format_patch && ctx->default_storage_ctx->nca_fs_ctx->section_type != NcaFsSectionType_Nca0RomFs)) return;

    NcaContext *nca_ctx = ctx->default_storage_ctx->nca_fs_ctx->nca_ctx;

    if (patch->use_old_format_patch)
    {
        ncaWriteHierarchicalSha256PatchToMemoryBuffer(nca_ctx, &(patch->old_format_patch), buf, buf_size, buf_offset);
        patch->written = patch->old_format_patch.written;
    } else {
        ncaWriteHierarchicalIntegrityPatchToMemoryBuffer(nca_ctx, &(patch->cur_format_patch), buf, buf_size, buf_offset);
        patch->written = patch->cur_format_patch.written;
    }
}

NX_INLINE void romfsFreeFileEntryPatch(RomFileSystemFileEntryPatch *patch)
{
    if (!patch) return;
    ncaFreeHierarchicalSha256Patch(&(patch->old_format_patch));
    ncaFreeHierarchicalIntegrityPatch(&(patch->cur_format_patch));
    memset(patch, 0, sizeof(RomFileSystemFileEntryPatch));
}

#ifdef __cplusplus
}
#endif

#endif
