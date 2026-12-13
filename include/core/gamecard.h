/*
 * gamecard.h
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

#ifndef __GAMECARD_H__
#define __GAMECARD_H__

#include "fs_ext.h"
#include "hfs.h"

#ifdef __cplusplus
extern "C" {
#endif

#define GAMECARD_HEAD_MAGIC                 0x48454144
#define GAMECARD_CHVC_MAGIC                 0x43485643

#define GAMECARD_PAGE_SIZE                  0x200
#define GAMECARD_PAGE_OFFSET(x)             ((u64)(x) * GAMECARD_PAGE_SIZE)

#define GAMECARD_UPDATE_TID                 SYSTEM_UPDATE_TID

#define GAMECARD_HEADER2_OFFSET             0x200
#define GAMECARD_HEADER2_CERT_OFFSET        0x400
#define GAMECARD_HEADER2_CERT_PUBKEY_OFFSET 0x800

#define GAMECARD_CERT_OFFSET                0x7000
#define GAMECARD_CERT_SIZE(IS_T2)           ((IS_T2) ? sizeof(FsGameCardT2Certificate) : (sizeof(FsGameCardT1Certificate) - MEMBER_SIZE(FsGameCardT1Certificate, padding)))

#define LAFW_MAGIC                          0x4C414657
#define LAFW_FW_TYPE_ENABLED_FLAG           0xFF

typedef struct {
    union {
        u8 value[0x10];
        struct {
            u8 package_id[0x8];
            u8 reserved[0x8];
        };
    };
} GameCardKeySource;

NXDT_ASSERT(GameCardKeySource, 0x10);

typedef struct {
    GameCardKeySource key_source;
    u8 encrypted_titlekey[0x10];
    u8 mac[0x10];
    u8 nonce[0xC];
    u8 reserved[0x1C4];
} GameCardInitialData;

NXDT_ASSERT(GameCardInitialData, 0x200);

typedef struct {
    u8 titlekey[0x10];
    u8 reserved[0xCF0];
} GameCardTitleKeyArea;

NXDT_ASSERT(GameCardTitleKeyArea, 0xD00);

typedef struct {
    u8 titlekey_encryption_key[0x10];
    u8 titlekey_encryption_iv[0x10];
    u8 reserved[0xE0];
} GameCardTitleKeyAreaEncryption;

NXDT_ASSERT(GameCardTitleKeyAreaEncryption, 0x100);

typedef struct {
    GameCardInitialData initial_data;
    GameCardTitleKeyArea titlekey_area;
    GameCardTitleKeyAreaEncryption titlekey_area_encryption;
} GameCardKeyArea;

NXDT_ASSERT(GameCardKeyArea, 0x1000);

typedef enum : u8 {
    GameCardUidMakerCode_MegaChips = 0,
    GameCardUidMakerCode_Lapis     = 1,
    GameCardUidMakerCode_Unknown   = 2,
    GameCardUidMakerCode_Count     = 3
} GameCardUidMakerCode;

typedef enum : u8 {
    GameCardUidCardType_Rom          = 0,
    GameCardUidCardType_WritableDev  = 0xFE,
    GameCardUidCardType_WritableProd = 0xFF,
    GameCardUidCardType_Count        = 3
} GameCardUidCardType;

typedef struct {
    GameCardUidMakerCode maker_code;
    u8 version;
    GameCardUidCardType card_type;
    u8 unique_data[0x9];
    u32 random;
    u8 platform_flag;
    u8 reserved[0xB];
    FsCardId1 card_id1_mirror;
    u8 mac[0x20];
} GameCardUid;

NXDT_ASSERT(GameCardUid, 0x40);

typedef struct {
    u32 asic_security_mode;
    u32 asic_status;
    FsCardId1 card_id1;
    FsCardId2 card_id2;
    GameCardUid card_uid;
    u8 reserved[0x190];
    u8 mac[0x20];
} GameCardSpecificData;

NXDT_ASSERT(GameCardSpecificData, 0x200);

typedef struct {
    GameCardSpecificData specific_data;
    FsGameCardCertificate certificate;
    union {
        GameCardInitialData initial_data;
        u8 unknown[0x200];
    };
} GameCardSecurityInformation;

NXDT_ASSERT(GameCardSecurityInformation, 0x800);

typedef enum : u8 {
    GameCardKekIndex_Version0      = 0,
    GameCardKekIndex_VersionForDev = 1,
    GameCardKekIndex_Count         = 2
} GameCardKekIndex;

typedef struct {
    GameCardKekIndex kek_index : 4;
    u8 titlekey_dec_index      : 4;
} GameCardKeyIndex;

NXDT_ASSERT(GameCardKeyIndex, 0x1);

typedef enum : u8 {
    GameCardRomSize_1GiB  = 0xFA,
    GameCardRomSize_2GiB  = 0xF8,
    GameCardRomSize_4GiB  = 0xF0,
    GameCardRomSize_8GiB  = 0xE0,
    GameCardRomSize_16GiB = 0xE1,
    GameCardRomSize_32GiB = 0xE2
} GameCardRomSize;

typedef enum : u8 {
    GameCardVersion_Default     = 0,
    GameCardVersion_Unknown1    = 1,
    GameCardVersion_Unknown2    = 2,
    GameCardVersion_T2Supported = 3,
    GameCardVersion_Count       = 4
} GameCardVersion;

typedef enum : u8 {
    GameCardFlags_None                             = 0,
    GameCardFlags_AutoBoot                         = BIT(0),
    GameCardFlags_HistoryErase                     = BIT(1),
    GameCardFlags_RepairTool                       = BIT(2),
    GameCardFlags_DifferentRegionCupToTerraDevice  = BIT(3),
    GameCardFlags_DifferentRegionCupToGlobalDevice = BIT(4),
    GameCardFlags_CardHeaderSignKey                = BIT(7),
    GameCardFlags_Count                            = 6
} GameCardFlags;

typedef enum : u32 {
    GameCardSelSec_ForT1 = 1,
    GameCardSelSec_ForT2 = 2,
    GameCardSelSec_Count = 2
} GameCardSelSec;

typedef enum : u64 {
    GameCardFwVersion_ForDev       = 0,
    GameCardFwVersion_Since100NUP  = 1,
    GameCardFwVersion_Since400NUP  = 2,
    GameCardFwVersion_Since900NUP  = 3,
    GameCardFwVersion_Since1100NUP = 4,
    GameCardFwVersion_Since1200NUP = 5,
    GameCardFwVersion_Count        = 6
} GameCardFwVersion;

typedef enum : u32 {
    GameCardAccCtrl1_25MHz = 0xA10011,
    GameCardAccCtrl1_50MHz = 0xA10010
} GameCardAccCtrl1;

typedef enum : u8 {
    GameCardCompatibilityType_Normal = 0,
    GameCardCompatibilityType_Terra  = 1,
    GameCardCompatibilityType_Count  = 2
} GameCardCompatibilityType;

typedef struct {
    GameCardFwVersion fw_version;
    GameCardAccCtrl1 acc_ctrl_1;
    u32 wait_1_time_read;
    u32 wait_2_time_read;
    u32 wait_1_time_write;
    u32 wait_2_time_write;
    Version fw_mode;
    Version upp_version;
    GameCardCompatibilityType compatibility_type;
    u8 reserved_1[0x3];
    u64 upp_hash;
    u64 upp_id;
    u8 reserved_2[0x38];
} GameCardInfo;

NXDT_ASSERT(GameCardInfo, 0x70);

typedef struct {
    u8 signature[0x100];
    u32 magic;
    u32 rom_area_start_page;
    u32 backup_area_start_page;
    GameCardKeyIndex key_index;
    GameCardRomSize rom_size;
    GameCardVersion version;
    GameCardFlags flags;
    u8 package_id[0x8];
    u32 valid_data_end_page;
    u8 reserved_1[0x4];
    u8 card_info_iv[AES_128_KEY_SIZE];
    u64 partition_fs_header_address;
    u64 partition_fs_header_size;
    u8 partition_fs_header_hash[SHA256_HASH_SIZE];
    u8 initial_data_hash[SHA256_HASH_SIZE];
    GameCardSelSec sel_sec;
    u32 sel_t1_key;
    u32 sel_key;
    u32 lim_area_page;
    GameCardInfo card_info;
} GameCardHeader;

NXDT_ASSERT(GameCardHeader, 0x200);

typedef struct {
    GameCardFwVersion fw_version;
    GameCardAccCtrl1 acc_ctrl_1;
    u32 wait_1_time_read;
    u32 wait_2_time_read;
    u32 wait_1_time_write;
    u32 wait_2_time_write;
    Version fw_mode;
    Version upp_version;
    GameCardCompatibilityType compatibility_type;
    u8 reserved_1[0x3];
    u64 upp_hash;
    u64 upp_id;
    u8 reserved_2[0x8];
    u8 header_hash[SHA256_HASH_SIZE];
    u8 reserved_3[0x10];
} GameCardInfo2;

NXDT_ASSERT(GameCardInfo2, 0x70);

typedef enum : u8 {
    GameCardFlags2_None               = 0,
    GameCardFlags2_IsSecondCardHeader = BIT(0),
    GameCardFlags2_HasSecureContent   = BIT(1),
    GameCardFlags2_Count              = 2
} GameCardFlags2;

typedef struct {
    u8 signature[0x100];
    u32 magic;
    u32 rom_area_start_page;
    u32 backup_area_start_page;
    GameCardKeyIndex key_index;
    GameCardRomSize rom_size;
    GameCardVersion version;
    GameCardFlags flags;
    u8 package_id[0x8];
    u32 valid_data_end_page;
    u8 sign_key_index;
    GameCardFlags2 flags_2;
    u16 application_id_list_entry_count;
    u8 card_info_iv[AES_128_KEY_SIZE];
    u64 partition_fs_header_address;
    u64 partition_fs_header_size;
    u8 partition_fs_header_hash[SHA256_HASH_SIZE];
    u8 initial_data_hash[SHA256_HASH_SIZE];
    GameCardSelSec sel_sec;
    u32 sel_t1_key;
    u32 sel_key;
    u32 lim_area_page;
    GameCardInfo2 card_info_2;
} GameCardHeader2;

NXDT_ASSERT(GameCardHeader2, 0x200);

typedef struct {
    u8 signature[0x100];
    u32 magic;
    u32 version;
    u8 unknown[0x8];
    u8 sign_key_index;
    u8 reserved_1[0x1F];
    u8 public_key[0x100];
    u8 public_exponent[0x3];
    u8 reserved_2[0x1CD];
} GameCardHeader2Certificate;

NXDT_ASSERT(GameCardHeader2Certificate, 0x400);

typedef enum : u8 {
    GameCardStatus_NotInserted                     = 0,
    GameCardStatus_Processing                      = 1,
    GameCardStatus_NoGameCardPatchEnabled          = 2,
    GameCardStatus_LotusAsicFirmwareUpdateRequired = 3,
    GameCardStatus_OunceGameCardInserted           = 4,
    GameCardStatus_InsertedAndInfoNotLoaded        = 5,
    GameCardStatus_InsertedAndInfoLoaded           = 6,
    GameCardStatus_Count                           = 7
} GameCardStatus;

typedef struct {
    u8 signature[0x100];
    u32 magic;
    u8 prod_fw_flag;
    u8 dev_fw_flag;
    u8 writer_fw_flag;
    u8 reserved_1[0x9];
    struct {
        u64 fw_version : 62;
        u64 is_prod    : 1;
        u64 is_dev     : 1;
    };
    u32 fw_size;
    u8 reserved_2[0x4];
    u8 fw_iv[AES_128_KEY_SIZE];
    u8 lotus3_device_id[0x10];
    u8 reserved_3[0x40];
    u8 fw_data[0x7680];
} LotusAsicFirmwareBlob;

NXDT_ASSERT(LotusAsicFirmwareBlob, 0x7800);

typedef enum : u8 {
    LotusAsicFirmwareType_ReadFw    = 0,
    LotusAsicFirmwareType_ReadDevFw = 1,
    LotusAsicFirmwareType_WriterFw  = 2,
    LotusAsicFirmwareType_Invalid   = 3,
    LotusAsicFirmwareType_Count     = 4
} LotusAsicFirmwareType;

typedef enum : u8 {
    LotusAsicDeviceType_Test     = 0,
    LotusAsicDeviceType_Dev      = 1,
    LotusAsicDeviceType_Prod     = 2,
    LotusAsicDeviceType_Prod2Dev = 3,
    LotusAsicDeviceType_Invalid  = 4,
    LotusAsicDeviceType_Count    = 5
} LotusAsicDeviceType;

bool gamecardInitialize(void);

void gamecardExit(void);

UEvent *gamecardGetStatusChangeUserEvent(void);

GameCardStatus gamecardGetStatus(void);

bool gamecardGetSecurityInformation(GameCardSecurityInformation *out);

bool gamecardGetCardIdSet(FsGameCardIdSet *out);

bool gamecardGetLotusAsicFirmwareBlob(LotusAsicFirmwareBlob *out_lafw_blob, u64 *out_lafw_version);

bool gamecardIsT2(bool *out);

bool gamecardReadStorage(void *out, u64 read_size, u64 offset);

bool gamecardGetHeader(GameCardHeader *out);

bool gamecardGetPlaintextCardInfoArea(GameCardInfo *out);

bool gamecardGetHeader2(GameCardHeader2 *out);

bool gamecardGetPlaintextCardInfo2Area(GameCardInfo2 *out);

bool gamecardGetHeader2Certificate(GameCardHeader2Certificate *out);

bool gamecardGetHeader2CertificatePublicKey(void *out);

bool gamecardGetCertificate(FsGameCardCertificate *out);

bool gamecardGetTotalSize(u64 *out);

bool gamecardGetTrimmedSize(u64 *out);

bool gamecardGetRomCapacity(u64 *out);

bool gamecardGetBundledFirmwareUpdateVersion(Version *out);

bool gamecardGetHashFileSystemContext(HashFileSystemPartitionType hfs_partition_type, HashFileSystemContext *out);

bool gamecardGetHashFileSystemEntryInfoByName(HashFileSystemPartitionType hfs_partition_type, const char *entry_name, u64 *out_offset, u64 *out_size);

LotusAsicFirmwareType gamecardGetLafwType(LotusAsicFirmwareBlob *lafw_blob);

LotusAsicDeviceType gamecardGetLafwDeviceType(LotusAsicFirmwareBlob *lafw_blob);

const char *gamecardGetVersionString(GameCardVersion version);

const char *gamecardGetRequiredHosVersionString(GameCardFwVersion fw_version);

const char *gamecardGetCompatibilityTypeString(GameCardCompatibilityType compatibility_type);

const char *gamecardGetLafwTypeString(LotusAsicFirmwareType fw_type);

const char *gamecardGetLafwDeviceTypeString(LotusAsicDeviceType device_type);

#ifdef __cplusplus
}
#endif

#endif
