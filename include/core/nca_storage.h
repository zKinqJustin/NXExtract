/*
 * nca_storage.h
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

#ifndef __NCA_STORAGE_H__
#define __NCA_STORAGE_H__

#include "bktr.h"

#ifdef __cplusplus
extern "C" {
#endif

typedef enum : u8 {
    NcaStorageBaseStorageType_Invalid    = 0,
    NcaStorageBaseStorageType_Regular    = 1,
    NcaStorageBaseStorageType_Sparse     = 2,
    NcaStorageBaseStorageType_Indirect   = 3,
    NcaStorageBaseStorageType_Compressed = 4,
    NcaStorageBaseStorageType_Count      = 5
} NcaStorageBaseStorageType;

typedef struct {
    NcaStorageBaseStorageType base_storage_type;
    NcaFsSectionContext *nca_fs_ctx;
    BucketTreeContext *sparse_storage;
    BucketTreeContext *aes_ctr_ex_storage;
    BucketTreeContext *indirect_storage;
    BucketTreeContext *compressed_storage;
} NcaStorageContext;

bool ncaStorageInitializeContext(NcaStorageContext *out, NcaFsSectionContext *nca_fs_ctx, NcaStorageContext *base_ctx);

bool ncaStorageGetHashTargetExtents(const NcaStorageContext *ctx, u64 *out_offset, u64 *out_size);

bool ncaStorageRead(NcaStorageContext *ctx, void *out, u64 read_size, u64 offset);

bool ncaStorageIsBlockWithinPatchStorageRange(NcaStorageContext *ctx, u64 offset, u64 size, bool *out);

void ncaStorageFreeContext(NcaStorageContext *ctx);

NX_INLINE bool ncaStorageIsValidContext(const NcaStorageContext *ctx)
{
    return (ctx && ctx->base_storage_type >= NcaStorageBaseStorageType_Regular && ctx->base_storage_type <= NcaStorageBaseStorageType_Compressed && ctx->nca_fs_ctx && \
            ctx->nca_fs_ctx->enabled);
}

#ifdef __cplusplus
}
#endif

#endif
