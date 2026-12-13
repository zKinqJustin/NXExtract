/*
 * nca.h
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

#ifndef __NCA_H__
#define __NCA_H__

#include "hfs.h"
#include "tik.h"

#ifdef __cplusplus
extern "C" {
#endif

#define NCA_FS_HEADER_COUNT                                                     4
#define NCA_FULL_HEADER_LENGTH                                                  (sizeof(NcaHeader) + (sizeof(NcaFsHeader) * NCA_FS_HEADER_COUNT))

#define NCA_NCA0_MAGIC                                                          0x4E434130
#define NCA_NCA2_MAGIC                                                          0x4E434132
#define NCA_NCA3_MAGIC                                                          0x4E434133

#define NCA_KEY_AREA_KEY_COUNT                                                  0x10
#define NCA_KEY_AREA_SIZE                                                       (NCA_KEY_AREA_KEY_COUNT * AES_128_KEY_SIZE)

#define NCA_KEY_AREA_USED_KEY_COUNT                                             3
#define NCA_KEY_AREA_USED_SIZE                                                  (NCA_KEY_AREA_USED_KEY_COUNT * AES_128_KEY_SIZE)

#define NCA_HIERARCHICAL_SHA256_MAX_REGION_COUNT                                5

#define NCA_IVFC_MAGIC                                                          0x49564643
#define NCA_IVFC_MAX_LEVEL_COUNT                                                7
#define NCA_IVFC_LEVEL_COUNT                                                    (NCA_IVFC_MAX_LEVEL_COUNT - 1)
#define NCA_IVFC_BLOCK_SIZE(x)                                                  (1U << (x))

#define NCA_BKTR_MAGIC                                                          0x424B5452
#define NCA_BKTR_VERSION                                                        1

#define NCA_FS_SECTOR_SIZE                                                      0x200
#define NCA_FS_SECTOR_OFFSET(x)                                                 ((u64)(x) * NCA_FS_SECTOR_SIZE)

#define NCA_AES_XTS_SECTOR_SIZE                                                 0x200

#define NCA_SIGNATURE_AREA_SIZE                                                 0x200

#define NCA_CONTENT_ID_STR_LENGTH                                               0x20
#define NCA_HFS_REGULAR_NAME_LENGTH                                             (NCA_CONTENT_ID_STR_LENGTH + 4)
#define NCA_HFS_META_NAME_LENGTH                                                (NCA_CONTENT_ID_STR_LENGTH + 9)

#define NCA_INIT_CTX(out, storage_id, meta_key, content_info, tik)              ncaInitializeContext(out, storage_id, HashFileSystemPartitionType_None, meta_key, content_info, tik)
#define NCA_INIT_GC_CTX(out, hfs_partition_type, meta_key, content_info, tik)   ncaInitializeContext(out, NcmStorageId_GameCard, hfs_partition_type, meta_key, content_info, tik)

typedef enum : u8 {
    NcaDistributionType_Download = 0,
    NcaDistributionType_GameCard = 1,
    NcaDistributionType_Count    = 2
} NcaDistributionType;

typedef enum : u8 {
    NcaContentType_Program    = 0,
    NcaContentType_Meta       = 1,
    NcaContentType_Control    = 2,
    NcaContentType_Manual     = 3,
    NcaContentType_Data       = 4,
    NcaContentType_PublicData = 5,
    NcaContentType_Count      = 6
} NcaContentType;

typedef struct {
    u32 start_sector;
    u32 end_sector;
    u32 hash_sector;
    u8 reserved[0x4];
} NcaFsInfo;

NXDT_ASSERT(NcaFsInfo, 0x10);

typedef struct {
    u8 hash[SHA256_HASH_SIZE];
} NcaFsHeaderHash;

NXDT_ASSERT(NcaFsHeaderHash, 0x20);

typedef struct {
    union {
        u8 keys[NCA_KEY_AREA_KEY_COUNT][AES_128_KEY_SIZE];
        struct {
            u8 aes_xts_1[AES_128_KEY_SIZE];
            u8 aes_xts_2[AES_128_KEY_SIZE];
            u8 aes_ctr[AES_128_KEY_SIZE];
            u8 aes_ctr_ex[AES_128_KEY_SIZE];
            u8 aes_ctr_hw[AES_128_KEY_SIZE];
            u8 reserved[0xB0];
        };
    };
} NcaEncryptedKeyArea;

NXDT_ASSERT(NcaEncryptedKeyArea, NCA_KEY_AREA_SIZE);

typedef struct {
    u8 main_signature[0x100];
    u8 acid_signature[0x100];
    u32 magic;
    NcaDistributionType distribution_type;
    NcaContentType content_type;
    NcaKeyGeneration key_generation_old;
    NcaKeyAreaEncryptionKeyIndex kaek_index;
    u64 content_size;
    u64 program_id;
    u32 content_index;
    Version sdk_addon_version;
    NcaKeyGeneration key_generation;
    NcaSignatureKeyGeneration main_signature_key_generation;
    u8 reserved[0xE];
    FsRightsId rights_id;
    NcaFsInfo fs_info[NCA_FS_HEADER_COUNT];
    NcaFsHeaderHash fs_header_hash[NCA_FS_HEADER_COUNT];
    NcaEncryptedKeyArea encrypted_key_area;
} NcaHeader;

NXDT_ASSERT(NcaHeader, 0x400);

typedef enum : u8 {
    NcaFsType_RomFs       = 0,
    NcaFsType_PartitionFs = 1,
    NcaFsType_Count       = 2
} NcaFsType;

typedef enum : u8 {
    NcaHashType_Auto                      = 0,
    NcaHashType_None                      = 1,
    NcaHashType_HierarchicalSha256        = 2,
    NcaHashType_HierarchicalIntegrity     = 3,
    NcaHashType_AutoSha3                  = 4,
    NcaHashType_HierarchicalSha3256       = 5,
    NcaHashType_HierarchicalIntegritySha3 = 6,
    NcaHashType_Count                     = 7
} NcaHashType;

typedef enum : u8 {
    NcaEncryptionType_Auto                  = 0,
    NcaEncryptionType_None                  = 1,
    NcaEncryptionType_AesXts                = 2,
    NcaEncryptionType_AesCtr                = 3,
    NcaEncryptionType_AesCtrEx              = 4,
    NcaEncryptionType_AesCtrSkipLayerHash   = 5,
    NcaEncryptionType_AesCtrExSkipLayerHash = 6,
    NcaEncryptionType_Count                 = 7
} NcaEncryptionType;

typedef enum : u8 {
    NcaMetaDataHashType_None                      = 0,
    NcaMetaDataHashType_HierarchicalIntegrity     = 1,
    NcaMetaDataHashType_HierarchicalIntegritySha3 = 2,
    NcaMetaDataHashType_Count                     = 3
} NcaMetaDataHashType;

typedef struct {
    u64 offset;
    u64 size;
} NcaRegion;

NXDT_ASSERT(NcaRegion, 0x10);

typedef struct {
    u8 master_hash[SHA256_HASH_SIZE];
    u32 hash_block_size;
    u32 hash_region_count;
    NcaRegion hash_region[NCA_HIERARCHICAL_SHA256_MAX_REGION_COUNT];
} NcaHierarchicalSha256Data;

NXDT_ASSERT(NcaHierarchicalSha256Data, 0x78);

typedef struct {
    u64 offset;
    u64 size;
    u32 block_order;
    u8 reserved[0x4];
} NcaHierarchicalIntegrityVerificationLevelInformation;

NXDT_ASSERT(NcaHierarchicalIntegrityVerificationLevelInformation, 0x18);

typedef struct {
    u8 value[0x20];
} NcaSignatureSalt;

NXDT_ASSERT(NcaSignatureSalt, 0x20);

#pragma pack(push, 1)
typedef struct {
    u32 max_level_count;
    NcaHierarchicalIntegrityVerificationLevelInformation level_information[NCA_IVFC_LEVEL_COUNT];
    NcaSignatureSalt signature_salt;
} NcaInfoLevelHash;
#pragma pack(pop)

NXDT_ASSERT(NcaInfoLevelHash, 0xB4);

typedef struct {
    u32 magic;
    u32 version;
    u32 master_hash_size;
    NcaInfoLevelHash info_level_hash;
    u8 master_hash[SHA256_HASH_SIZE];
} NcaIntegrityMetaInfo;

NXDT_ASSERT(NcaIntegrityMetaInfo, 0xE0);

typedef struct {
    union {
        struct {
            NcaHierarchicalSha256Data hierarchical_sha256_data;
            u8 reserved_1[0x80];
        };
        struct {
            NcaIntegrityMetaInfo integrity_meta_info;
            u8 reserved_2[0x18];
        };
    };
} NcaHashData;

NXDT_ASSERT(NcaHashData, 0xF8);

typedef struct {
    u32 magic;
    u32 version;
    u32 entry_count;
    u8 reserved[0x4];
} NcaBucketTreeHeader;

NXDT_ASSERT(NcaBucketTreeHeader, 0x10);

typedef struct {
    u64 offset;
    u64 size;
    NcaBucketTreeHeader header;
} NcaBucketInfo;

NXDT_ASSERT(NcaBucketInfo, 0x20);

typedef struct {
    NcaBucketInfo indirect_bucket;
    NcaBucketInfo aes_ctr_ex_bucket;
} NcaPatchInfo;

NXDT_ASSERT(NcaPatchInfo, 0x40);

typedef struct {
    union {
        u8 value[0x8];
        struct {
            u32 generation;
            u32 secure_value;
        };
    };
} NcaAesCtrUpperIv;

NXDT_ASSERT(NcaAesCtrUpperIv, 0x8);

typedef struct {
    NcaBucketInfo bucket;
    u64 physical_offset;
    u16 generation;
    u8 reserved[0x6];
} NcaSparseInfo;

NXDT_ASSERT(NcaSparseInfo, 0x30);

typedef struct {
    NcaBucketInfo bucket;
    u8 reserved[0x8];
} NcaCompressionInfo;

NXDT_ASSERT(NcaCompressionInfo, 0x28);

typedef struct {
    u64 offset;
    u64 size;
    u8 hash[SHA256_HASH_SIZE];
} NcaMetaDataHashDataInfo;

NXDT_ASSERT(NcaMetaDataHashDataInfo, 0x30);

typedef struct {
    u16 version;
    NcaFsType fs_type;
    NcaHashType hash_type;
    NcaEncryptionType encryption_type;
    NcaMetaDataHashType metadata_hash_type;
    u8 reserved_1[0x2];
    NcaHashData hash_data;
    NcaPatchInfo patch_info;
    NcaAesCtrUpperIv aes_ctr_upper_iv;
    NcaSparseInfo sparse_info;
    NcaCompressionInfo compression_info;
    NcaMetaDataHashDataInfo metadata_hash_info;
    u8 reserved_2[0x30];
} NcaFsHeader;

NXDT_ASSERT(NcaFsHeader, 0x200);

typedef enum : u8 {
    NcaFsSectionType_PartitionFs = 0,
    NcaFsSectionType_RomFs       = 1,
    NcaFsSectionType_PatchRomFs  = 2,
    NcaFsSectionType_Nca0RomFs   = 3,
    NcaFsSectionType_Invalid     = 4
} NcaFsSectionType;

typedef struct _NcaContext NcaContext;

typedef struct {
    bool enabled;
    NcaContext *nca_ctx;
    NcaFsHeader header;
    NcaFsHeader encrypted_header;
    u8 section_idx;
    u64 section_offset;
    u64 section_size;
    char section_size_str[0x10];
    NcaHashType hash_type;
    NcaEncryptionType encryption_type;
    NcaFsSectionType section_type;

    bool has_patch_indirect_layer;
    bool has_patch_aes_ctr_ex_layer;

    bool has_sparse_layer;
    u64 sparse_table_offset;
    u64 cur_sparse_virtual_offset;

    bool has_compression_layer;

    bool skip_hash_layer_crypto;
    NcaRegion hash_region;

    u8 ctr[AES_BLOCK_SIZE];
    Aes128CtrContext ctr_ctx;
    Aes128XtsContext xts_decrypt_ctx;
    Aes128XtsContext xts_encrypt_ctx;

    bool header_written;
} NcaFsSectionContext;

typedef enum : u8 {
    NcaVersion_Nca0  = 0,
    NcaVersion_Nca2  = 1,
    NcaVersion_Nca3  = 2,
    NcaVersion_Count = 3
} NcaVersion;

typedef struct {
    union {
        u8 keys[NCA_KEY_AREA_USED_KEY_COUNT][AES_128_KEY_SIZE];
        struct {
            u8 aes_xts_1[AES_128_KEY_SIZE];
            u8 aes_xts_2[AES_128_KEY_SIZE];
            u8 aes_ctr[AES_128_KEY_SIZE];
        };
    };
} NcaDecryptedKeyArea;

NXDT_ASSERT(NcaDecryptedKeyArea, NCA_KEY_AREA_USED_SIZE);

struct _NcaContext {
    u8 storage_id;
    NcmContentStorage *ncm_storage;
    u64 gamecard_offset;
    u64 title_id;
    Version title_version;
    u8 title_type;
    NcmContentId content_id;
    char content_id_str[0x21];
    u8 hash[SHA256_HASH_SIZE];
    char hash_str[SHA256_HASH_STR_SIZE];
    NcaVersion format_version;
    u8 content_type;
    u64 content_size;
    char content_size_str[0x10];
    NcaKeyGeneration key_generation;
    u8 id_offset;
    bool rights_id_available;
    bool titlekey_retrieved;
    bool valid_main_signature;
    u8 titlekey[AES_128_KEY_SIZE];
    NcaHeader header;
    u8 header_hash[SHA256_HASH_SIZE];
    NcaHeader encrypted_header;
    NcaDecryptedKeyArea decrypted_key_area;
    NcaFsSectionContext fs_ctx[NCA_FS_HEADER_COUNT];

    bool header_written;
    void *content_type_ctx;
    bool content_type_ctx_patch;
    u32 content_type_ctx_data_idx;
};

typedef struct {
    bool written;
    u64 offset;
    u64 size;
    u8 *data;
} NcaHashDataPatch;

typedef struct {
    bool written;
    NcmContentId content_id;
    u32 hash_region_count;
    NcaHashDataPatch hash_region_patch[NCA_HIERARCHICAL_SHA256_MAX_REGION_COUNT];
} NcaHierarchicalSha256Patch;

typedef struct {
    bool written;
    NcmContentId content_id;
    NcaHashDataPatch hash_level_patch[NCA_IVFC_LEVEL_COUNT];
} NcaHierarchicalIntegrityPatch;

bool ncaAllocateCryptoBuffer(void);
void ncaFreeCryptoBuffer(void);

bool ncaInitializeContext(NcaContext *out, u8 storage_id, HashFileSystemPartitionType hfs_partition_type, const NcmContentMetaKey *meta_key, const NcmContentInfo *content_info, Ticket *tik);

bool ncaInitializeContextByHashFileSystemEntry(NcaContext *out, HashFileSystemContext *hfs_ctx, const HashFileSystemEntry *hfs_entry, Ticket *tik);

bool ncaReadContentFile(NcaContext *ctx, void *out, u64 read_size, u64 offset);

bool ncaGetFsSectionHashTargetExtents(const NcaFsSectionContext *ctx, u64 *out_offset, u64 *out_size);

bool ncaReadFsSection(NcaFsSectionContext *ctx, void *out, u64 read_size, u64 offset);

bool ncaReadAesCtrExStorage(NcaFsSectionContext *ctx, void *out, u64 read_size, u64 offset, u32 ctr_val, bool decrypt);

bool ncaGenerateHierarchicalSha256Patch(NcaFsSectionContext *ctx, const void *data, u64 data_size, u64 data_offset, NcaHierarchicalSha256Patch *out);

void ncaWriteHierarchicalSha256PatchToMemoryBuffer(const NcaContext *ctx, NcaHierarchicalSha256Patch *patch, void *buf, u64 buf_size, u64 buf_offset);

bool ncaGenerateHierarchicalIntegrityPatch(NcaFsSectionContext *ctx, const void *data, u64 data_size, u64 data_offset, NcaHierarchicalIntegrityPatch *out);

void ncaWriteHierarchicalIntegrityPatchToMemoryBuffer(const NcaContext *ctx, NcaHierarchicalIntegrityPatch *patch, void *buf, u64 buf_size, u64 buf_offset);

void ncaSetDownloadDistributionType(NcaContext *ctx);

bool ncaRemoveTitleKeyCrypto(NcaContext *ctx);

bool ncaEncryptHeader(NcaContext *ctx);

void ncaWriteEncryptedHeaderDataToMemoryBuffer(NcaContext *ctx, void *buf, u64 buf_size, u64 buf_offset);

void ncaUpdateContentIdAndHash(NcaContext *ctx, const u8 *hash);

const char *ncaGetContentTypeName(NcaContentType type);

const char *ncaGetFsSectionTypeName(const NcaFsSectionContext *ctx);

NX_INLINE bool ncaIsHeaderDirty(const NcaContext *ctx)
{
    if (!ctx) return false;
    u8 tmp_hash[SHA256_HASH_SIZE] = {0};
    sha256CalculateHash(tmp_hash, &(ctx->header), sizeof(NcaHeader));
    return (memcmp(tmp_hash, ctx->header_hash, SHA256_HASH_SIZE) != 0);
}

NX_INLINE bool ncaVerifyBucketInfo(const NcaBucketInfo *bucket)
{
    return (bucket && __builtin_bswap32(bucket->header.magic) == NCA_BKTR_MAGIC && bucket->header.version <= NCA_BKTR_VERSION && bucket->header.entry_count >= 0);
}

NX_INLINE void ncaFreeHierarchicalSha256Patch(NcaHierarchicalSha256Patch *patch)
{
    if (!patch) return;

    for(u32 i = 0; i < NCA_HIERARCHICAL_SHA256_MAX_REGION_COUNT; i++)
    {
        if (patch->hash_region_patch[i].data) free(patch->hash_region_patch[i].data);
    }

    memset(patch, 0, sizeof(NcaHierarchicalSha256Patch));
}

NX_INLINE void ncaFreeHierarchicalIntegrityPatch(NcaHierarchicalIntegrityPatch *patch)
{
    if (!patch) return;

    for(u32 i = 0; i < NCA_IVFC_LEVEL_COUNT; i++)
    {
        if (patch->hash_level_patch[i].data) free(patch->hash_level_patch[i].data);
    }

    memset(patch, 0, sizeof(NcaHierarchicalIntegrityPatch));
}

#ifdef __cplusplus
}
#endif

#endif
