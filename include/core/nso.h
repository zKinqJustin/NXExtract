/*
 * nso.h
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

#ifndef __NSO_H__
#define __NSO_H__

#include "pfs.h"

#ifdef __cplusplus
extern "C" {
#endif

#define NSO_HEADER_MAGIC    0x4E534F30
#define NSO_MOD_MAGIC       0x4D4F4430
#define NSO_ZBIC_MAGIC      0x5A424943

typedef enum : u32 {
    NsoFlags_None               = 0,
    NsoFlags_TextCompress       = BIT(0),
    NsoFlags_RoCompress         = BIT(1),
    NsoFlags_DataCompress       = BIT(2),
    NsoFlags_TextHash           = BIT(3),
    NsoFlags_RoHash             = BIT(4),
    NsoFlags_DataHash           = BIT(5),
    NsoFlags_ExecuteOnlyMemory  = BIT(6),
    NsoFlags_UseZbicCompression = BIT(7),
    NsoFlags_Count              = 8
} NsoFlags;

typedef struct {
    u32 file_offset;
    u32 memory_offset;
    u32 size;
} NsoSegmentInfo;

NXDT_ASSERT(NsoSegmentInfo, 0xC);

typedef struct {
    u32 offset;
    u32 size;
} NsoSectionInfo;

NXDT_ASSERT(NsoSectionInfo, 0x8);

typedef struct {
    u32 magic;
    u32 version;
    u8 reserved_1[0x4];
    NsoFlags flags;
    NsoSegmentInfo text_segment_info;
    u32 module_name_offset;
    NsoSegmentInfo rodata_segment_info;
    u32 module_name_size;
    NsoSegmentInfo data_segment_info;
    u32 bss_size;
    u8 module_id[0x20];
    u32 text_file_size;
    u32 rodata_file_size;
    u32 data_file_size;
    u8 reserved_2[0x1C];
    NsoSectionInfo api_info_section_info;
    NsoSectionInfo dynstr_section_info;
    NsoSectionInfo dynsym_section_info;
    u8 text_segment_hash[SHA256_HASH_SIZE];
    u8 rodata_segment_hash[SHA256_HASH_SIZE];
    u8 data_segment_hash[SHA256_HASH_SIZE];
} NsoHeader;

NXDT_ASSERT(NsoHeader, 0x100);

typedef struct {
    u32 version;
    s32 mod_offset;
    s32 nnsdk_version_offset;
} NsoModStart;

NXDT_ASSERT(NsoModStart, 0xC);

typedef struct  {
    u32 magic;
    s32 dynamic_offset;
    s32 bss_start_offset;
    s32 bss_end_offset;
    s32 eh_frame_hdr_start_offset;
    s32 eh_frame_hdr_end_offset;
    s32 module_object_offset;
    s32 relro_start_offset;
    s32 relro_end_offset;
    s32 nx_debuglink_start_offset;
    s32 nx_debuglink_end_offset;
    s32 gnu_build_id_start_offset;
    s32 gnu_build_id_end_offset;
} NsoModHeader;

NXDT_ASSERT(NsoModHeader, 0x34);

typedef struct {
    u32 major;
    u32 minor;
    u32 micro;
} NsoNnSdkVersion;

NXDT_ASSERT(NsoNnSdkVersion, 0xC);

typedef struct {
    u32 zero;
    u32 path_length;
    char path[];
} NsoModulePath;

NXDT_ASSERT(NsoModulePath, 0x8);

typedef struct {
    union {
        u64 data_segment_offset;
        NsoModulePath module_path;
    };
} NsoRoDataStart;

NXDT_ASSERT(NsoRoDataStart, 0x8);

typedef struct {
    PartitionFileSystemContext *pfs_ctx;
    const PartitionFileSystemEntry *pfs_entry;
    const char *nso_filename;
    NsoHeader nso_header;
    char *module_name;
    NsoNnSdkVersion *nnsdk_version;
    char *module_path;
    char *rodata_api_info_section;
    u64 rodata_api_info_section_size;
    char *rodata_dynstr_section;
    u64 rodata_dynstr_section_size;
    u8 *rodata_dynsym_section;
    u64 rodata_dynsym_section_size;
} NsoContext;

bool nsoInitializeContext(NsoContext *out, PartitionFileSystemContext *pfs_ctx, const PartitionFileSystemEntry *pfs_entry);

NX_INLINE void nsoFreeContext(NsoContext *nso_ctx)
{
    if (!nso_ctx) return;
    if (nso_ctx->module_name) free(nso_ctx->module_name);
    if (nso_ctx->nnsdk_version) free(nso_ctx->nnsdk_version);
    if (nso_ctx->module_path) free(nso_ctx->module_path);
    if (nso_ctx->rodata_api_info_section) free(nso_ctx->rodata_api_info_section);
    if (nso_ctx->rodata_dynstr_section) free(nso_ctx->rodata_dynstr_section);
    if (nso_ctx->rodata_dynsym_section) free(nso_ctx->rodata_dynsym_section);
    memset(nso_ctx, 0, sizeof(NsoContext));
}

NX_INLINE bool nsoIsValidContext(const NsoContext *nso_ctx)
{
    return (nso_ctx && pfsIsValidContext(nso_ctx->pfs_ctx) && nso_ctx->pfs_entry && nso_ctx->nso_filename && nso_ctx->nso_filename[0]);
}

#ifdef __cplusplus
}
#endif

#endif
