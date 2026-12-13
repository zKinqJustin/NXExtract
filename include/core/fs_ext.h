/*
 * fs_ext.h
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

#ifndef __FS_EXT_H__
#define __FS_EXT_H__

#ifdef __cplusplus
extern "C" {
#endif

#define GAMECARD_CERT_MAGIC 0x43455254
#define GAMECARD_T2CC_MAGIC 0x54324343

typedef struct {
    u8 signature[0x100];
    u32 magic;
    u32 version;
    u8 kek_index;
    u8 reserved[0x7];
    u8 t1_card_device_id[0x10];
    u8 iv[0x10];
    u8 hw_key[0x10];
    u8 data[0xC0];
    u8 padding[0x200];
} FsGameCardT1Certificate;

NXDT_ASSERT(FsGameCardT1Certificate, 0x400);

typedef struct {
    u8 signature[0x100];
    u32 magic;
    u32 version;
    u8 unknown[0x28];
    u8 public_key[0x100];
    u8 public_exponent[0x3];
    u8 reserved_2[0x1CD];
} FsGameCardT2Certificate;

NXDT_ASSERT(FsGameCardT2Certificate, 0x400);

typedef struct {
    union {
        FsGameCardT1Certificate t1_cert;
        FsGameCardT2Certificate t2_cert;
    };
} FsGameCardCertificate;

NXDT_ASSERT(FsGameCardCertificate, 0x400);

typedef enum : u8 {
    FsCardId1MakerCode_MegaChips = 0xC2,
    FsCardId1MakerCode_Lapis     = 0xAE,
    FsCardId1MakerCode_Unknown   = 0x36
} FsCardId1MakerCode;

typedef enum : u8 {
    FsCardId1MemoryType_None       = 0,
    FsCardId1MemoryType_CardModeT1 = BIT(0),
    FsCardId1MemoryType_CardModeT2 = BIT(1),
    FsCardId1MemoryType_Unknown1   = BIT(2),
    FsCardId1MemoryType_IsNand     = BIT(3),
    FsCardId1MemoryType_Unknown2   = BIT(4),
    FsCardId1MemoryType_IsLate     = BIT(5),
    FsCardId1MemoryType_Unknown3   = BIT(6),
    FsCardId1MemoryType_Unknown4   = BIT(7),
    FsCardId1MemoryType_Count      = 8,

    FsCardId1MemoryType_T1RomFast  = FsCardId1MemoryType_CardModeT1,
    FsCardId1MemoryType_T2RomFast  = FsCardId1MemoryType_CardModeT2,
    FsCardId1MemoryType_T1NandFast = (FsCardId1MemoryType_IsNand | FsCardId1MemoryType_CardModeT1),
    FsCardId1MemoryType_T2NandFast = (FsCardId1MemoryType_IsNand | FsCardId1MemoryType_CardModeT2),
    FsCardId1MemoryType_T1RomLate  = (FsCardId1MemoryType_IsLate | FsCardId1MemoryType_CardModeT1),
    FsCardId1MemoryType_T2RomLate  = (FsCardId1MemoryType_IsLate | FsCardId1MemoryType_CardModeT2),
    FsCardId1MemoryType_T1NandLate = (FsCardId1MemoryType_IsLate | FsCardId1MemoryType_IsNand | FsCardId1MemoryType_CardModeT1),
    FsCardId1MemoryType_T2NandLate = (FsCardId1MemoryType_IsLate | FsCardId1MemoryType_IsNand | FsCardId1MemoryType_CardModeT2)
} FsCardId1MemoryType;

typedef struct {
    union {
        u32 value;
        struct {
            FsCardId1MakerCode maker_code;
            u8 memory_capacity;
            u8 reserved;
            FsCardId1MemoryType memory_type;
        };
    };
} FsCardId1;

NXDT_ASSERT(FsCardId1, 0x4);

typedef enum : u8 {
    FsCardId2CardSecurityNumber_Number0 = 0,
    FsCardId2CardSecurityNumber_Number1 = 1,
    FsCardId2CardSecurityNumber_Number2 = 2,
    FsCardId2CardSecurityNumber_Number3 = 3,
    FsCardId2CardSecurityNumber_Number4 = 4,
    FsCardId2CardSecurityNumber_Count   = 5
} FsCardId2CardSecurityNumber;

typedef enum : u8 {
    FsCardId2CardType_Rom            = 0,
    FsCardId2CardType_WritableDevT1  = 1,
    FsCardId2CardType_WritableProdT1 = 2,
    FsCardId2CardType_WritableDevT2  = 3,
    FsCardId2CardType_WritableProdT2 = 4,
    FsCardId2CardType_Count          = 5
} FsCardId2CardType;

typedef struct {
    union {
        u32 value;
        struct {
            FsCardId2CardSecurityNumber card_security_number;
            FsCardId2CardType card_type;
            u8 reserved[0x2];
        };
    };
} FsCardId2;

NXDT_ASSERT(FsCardId2, 0x4);

typedef struct {
    union {
        u32 value;
        u8 reserved[0x4];
    };
} FsCardId3;

NXDT_ASSERT(FsCardId3, 0x4);

typedef struct {
    FsCardId1 id1;
    FsCardId2 id2;
    FsCardId3 id3;
} FsGameCardIdSet;

NXDT_ASSERT(FsGameCardIdSet, 0xC);

Result fsOpenGameCardStorage(FsStorage *out, const FsGameCardHandle *handle, u32 partition);
Result fsOpenGameCardDetectionEventNotifier(FsEventNotifier *out);

Result fsDeviceOperatorUpdatePartitionInfo(FsDeviceOperator *d, const FsGameCardHandle *handle, u32 *out_title_version, u64 *out_title_id);

#ifdef __cplusplus
}
#endif

#endif
