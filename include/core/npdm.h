/*
 * npdm.h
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

#ifndef __NPDM_H__
#define __NPDM_H__

#include "pfs.h"

#ifdef __cplusplus
extern "C" {
#endif

#define NPDM_META_MAGIC                         0x4D455441
#define NPDM_ACID_MAGIC                         0x41434944
#define NPDM_ACI0_MAGIC                         0x41434930

#define NPDM_MAIN_THREAD_MAX_PRIORITY           0x3F
#define NPDM_MAIN_THREAD_MAX_CORE_NUMBER        3
#define NPDM_SYSTEM_RESOURCE_MAX_SIZE           0x1FE00000
#define NPDM_MAIN_THREAD_STACK_SIZE_ALIGNMENT   0x1000

typedef enum : u32 {
    NpdmSignatureKeyGeneration_Since100NUP = 0,
    NpdmSignatureKeyGeneration_Since900NUP = 1,
    NpdmSignatureKeyGeneration_Current     = NpdmSignatureKeyGeneration_Since900NUP,
    NpdmSignatureKeyGeneration_Max         = (NpdmSignatureKeyGeneration_Current + 1)
} NpdmSignatureKeyGeneration;

typedef enum : u8 {
    NpdmProcessAddressSpace_AddressSpace32Bit           = 0,
    NpdmProcessAddressSpace_AddressSpace64Bit36         = 1,
    NpdmProcessAddressSpace_AddressSpace32BitNoReserved = 2,
    NpdmProcessAddressSpace_AddressSpace64Bit39         = 3,
    NpdmProcessAddressSpace_AddressSpace64Bit42         = 4,
    NpdmProcessAddressSpace_Count                       = 5,

    NpdmProcessAddressSpace_AddressSpace64BitOld        = NpdmProcessAddressSpace_AddressSpace64Bit36,
    NpdmProcessAddressSpace_AddressSpace64Bit           = NpdmProcessAddressSpace_AddressSpace64Bit39
} NpdmProcessAddressSpace;

typedef struct {
    u8 is_64bit_instruction                       : 1;
    NpdmProcessAddressSpace process_address_space : 3;
    u8 optimize_memory_allocation                 : 1;
    u8 disable_device_address_space_merge         : 1;
    u8 enable_address_sanitizer                   : 1;
    u8 prevent_code_reads                         : 1;
} NpdmMetaFlags0;

NXDT_ASSERT(NpdmMetaFlags0, 0x1);

typedef struct {
    u8 enable_shadow_stack : 1;
} NpdmMetaFlags1;

NXDT_ASSERT(NpdmMetaFlags1, 0x1);

typedef struct {
    u32 magic;
    NpdmSignatureKeyGeneration acid_signature_key_generation;
    u8 reserved_1[0x4];
    NpdmMetaFlags0 flags0;
    NpdmMetaFlags1 flags1;
    u8 main_thread_priority;
    u8 main_thread_core_number;
    u8 reserved_2[0x4];
    u32 system_resource_size;
    Version version;
    u32 main_thread_stack_size;
    char name[0x10];
    char product_code[0x10];
    u8 reserved_3[0x30];
    u32 aci_offset;
    u32 aci_size;
    u32 acid_offset;
    u32 acid_size;
} NpdmMetaHeader;

NXDT_ASSERT(NpdmMetaHeader, 0x80);

typedef enum : u32 {
    NpdmMemoryRegion_Application     = 0,
    NpdmMemoryRegion_Applet          = 1,
    NpdmMemoryRegion_SecureSystem    = 2,
    NpdmMemoryRegion_NonSecureSystem = 3,
    NpdmMemoryRegion_Count           = 4,

    NpdmMemoryRegion_NonSecure       = NpdmMemoryRegion_Application,
    NpdmMemoryRegion_Secure          = NpdmMemoryRegion_Applet
} NpdmMemoryRegion;

typedef struct {
    u32 production                 : 1;
    u32 unqualified_approval       : 1;
    NpdmMemoryRegion memory_region : 4;
    u32 reserved_1                 : 1;
    u32 load_browser_core_dll      : 1;
    u32 reserved_2                 : 24;
} NpdmAcidFlags;

NXDT_ASSERT(NpdmAcidFlags, 0x4);

typedef struct {
    u8 signature[0x100];
    u8 public_key[0x100];
    u32 magic;
    u32 size;
    u8 version;
    u8 version2;
    u8 reserved_1[0x2];
    NpdmAcidFlags flags;
    u64 program_id_min;
    u64 program_id_max;
    u32 fs_access_control_offset;
    u32 fs_access_control_size;
    u32 srv_access_control_offset;
    u32 srv_access_control_size;
    u32 kernel_capability_offset;
    u32 kernel_capability_size;
    u8 reserved_2[0x8];
} NpdmAcidHeader;

NXDT_ASSERT(NpdmAcidHeader, 0x240);

typedef struct {
    u32 magic;
    u8 reserved_1[0xC];
    u64 program_id;
    u8 reserved_2[0x8];
    u32 fs_access_control_offset;
    u32 fs_access_control_size;
    u32 srv_access_control_offset;
    u32 srv_access_control_size;
    u32 kernel_capability_offset;
    u32 kernel_capability_size;
    u8 reserved_3[0x8];
} NpdmAciHeader;

NXDT_ASSERT(NpdmAciHeader, 0x40);

typedef enum : u64 {
    NpdmFsAccessControlFlags_None                           = 0,
    NpdmFsAccessControlFlags_ApplicationInfo                = BITL(0),
    NpdmFsAccessControlFlags_BootModeControl                = BITL(1),
    NpdmFsAccessControlFlags_Calibration                    = BITL(2),
    NpdmFsAccessControlFlags_SystemSaveData                 = BITL(3),
    NpdmFsAccessControlFlags_GameCard                       = BITL(4),
    NpdmFsAccessControlFlags_SaveDataBackUp                 = BITL(5),
    NpdmFsAccessControlFlags_SaveDataManagement             = BITL(6),
    NpdmFsAccessControlFlags_BisAllRaw                      = BITL(7),
    NpdmFsAccessControlFlags_GameCardRaw                    = BITL(8),
    NpdmFsAccessControlFlags_GameCardPrivate                = BITL(9),
    NpdmFsAccessControlFlags_SetTime                        = BITL(10),
    NpdmFsAccessControlFlags_ContentManager                 = BITL(11),
    NpdmFsAccessControlFlags_ImageManager                   = BITL(12),
    NpdmFsAccessControlFlags_CreateSaveData                 = BITL(13),
    NpdmFsAccessControlFlags_SystemSaveDataManagement       = BITL(14),
    NpdmFsAccessControlFlags_BisFileSystem                  = BITL(15),
    NpdmFsAccessControlFlags_SystemUpdate                   = BITL(16),
    NpdmFsAccessControlFlags_SaveDataMeta                   = BITL(17),
    NpdmFsAccessControlFlags_DeviceSaveData                 = BITL(18),
    NpdmFsAccessControlFlags_SettingsControl                = BITL(19),
    NpdmFsAccessControlFlags_SystemData                     = BITL(20),
    NpdmFsAccessControlFlags_SdCard                         = BITL(21),
    NpdmFsAccessControlFlags_Host                           = BITL(22),
    NpdmFsAccessControlFlags_FillBis                        = BITL(23),
    NpdmFsAccessControlFlags_CorruptSaveData                = BITL(24),
    NpdmFsAccessControlFlags_SaveDataForDebug               = BITL(25),
    NpdmFsAccessControlFlags_FormatSdCard                   = BITL(26),
    NpdmFsAccessControlFlags_GetRightsId                    = BITL(27),
    NpdmFsAccessControlFlags_RegisterExternalKey            = BITL(28),
    NpdmFsAccessControlFlags_RegisterUpdatePartition        = BITL(29),
    NpdmFsAccessControlFlags_SaveDataTransfer               = BITL(30),
    NpdmFsAccessControlFlags_DeviceDetection                = BITL(31),
    NpdmFsAccessControlFlags_AccessFailureResolution        = BITL(32),
    NpdmFsAccessControlFlags_SaveDataTransferVersion2       = BITL(33),
    NpdmFsAccessControlFlags_RegisterProgramIndexMapInfo    = BITL(34),
    NpdmFsAccessControlFlags_CreateOwnSaveData              = BITL(35),
    NpdmFsAccessControlFlags_MoveCacheStorage               = BITL(36),
    NpdmFsAccessControlFlags_DeviceTreeBlob                 = BITL(37),
    NpdmFsAccessControlFlags_NotifyErrorContextServiceReady = BITL(38),
    NpdmFsAccessControlFlags_CalibrationSystemData          = BITL(39),
    NpdmFsAccessControlFlags_CalibrationLog                 = BITL(40),
    NpdmFsAccessControlFlags_StorageSecure                  = BITL(41),
    NpdmFsAccessControlFlags_StorageControl                 = BITL(42),
    NpdmFsAccessControlFlags_GameCardReport                 = BITL(43),
    NpdmFsAccessControlFlags_MarkBeforeEraseBis             = BITL(44),
    NpdmFsAccessControlFlags_HtmlViewer                     = BITL(45),
    NpdmFsAccessControlFlags_ApplicationSaveDataBackUp      = BITL(46),
    NpdmFsAccessControlFlags_StreamPlaySaveData             = BITL(47),
    NpdmFsAccessControlFlags_TemporaryDirectory             = BITL(48),
    NpdmFsAccessControlFlags_Debug                          = BITL(62),
    NpdmFsAccessControlFlags_FullPermission                 = BITL(63),
    NpdmFsAccessControlFlags_Count                          = 64
} NpdmFsAccessControlFlags;

#pragma pack(push, 1)
typedef struct {
    u8 version;
    u8 content_owner_id_count;
    u8 save_data_owner_id_count;
    u8 reserved;
    NpdmFsAccessControlFlags flags;
    u64 content_owner_id_min;
    u64 content_owner_id_max;
    u64 save_data_owner_id_min;
    u64 save_data_owner_id_max;
} NpdmFsAccessControlDescriptor;
#pragma pack(pop)

NXDT_ASSERT(NpdmFsAccessControlDescriptor, 0x2C);

#pragma pack(push, 1)
typedef struct {
    u8 version;
    u8 reserved_1[0x3];
    NpdmFsAccessControlFlags flags;
    u32 content_owner_info_offset;
    u32 content_owner_info_size;
    u32 save_data_owner_info_offset;
    u32 save_data_owner_info_size;
} NpdmFsAccessControlData;
#pragma pack(pop)

NXDT_ASSERT(NpdmFsAccessControlData, 0x1C);

#pragma pack(push, 1)
typedef struct {
    u32 content_owner_id_count;
    u64 content_owner_id[];
} NpdmFsAccessControlDataContentOwnerBlock;
#pragma pack(pop)

NXDT_ASSERT(NpdmFsAccessControlDataContentOwnerBlock, 0x4);

typedef enum : u8 {
    NpdmAccessibility_None      = 0,
    NpdmAccessibility_Read      = BIT(0),
    NpdmAccessibility_Write     = BIT(1),
    NpdmAccessibility_ReadWrite = (NpdmAccessibility_Read | NpdmAccessibility_Write),
    NpdmAccessibility_Count     = 3
} NpdmAccessibility;

typedef struct {
    u32 save_data_owner_id_count;
    NpdmAccessibility accessibility[];
} NpdmFsAccessControlDataSaveDataOwnerBlock;

NXDT_ASSERT(NpdmFsAccessControlDataSaveDataOwnerBlock, 0x4);

typedef struct {
    u8 name_length : 3;
    u8 reserved    : 4;
    u8 is_server   : 1;
    char name[];
} NpdmSrvAccessControlDescriptorEntry;

NXDT_ASSERT(NpdmSrvAccessControlDescriptorEntry, 0x1);

typedef struct {
    u32 value;
} NpdmKernelCapabilityDescriptorEntry;

NXDT_ASSERT(NpdmKernelCapabilityDescriptorEntry, 0x4);

typedef enum : u8 {
    NpdmKernelCapabilityEntryBitmaskSize_ThreadInfo        = 3,
    NpdmKernelCapabilityEntryBitmaskSize_EnableSystemCalls = 4,
    NpdmKernelCapabilityEntryBitmaskSize_MemoryMap         = 6,
    NpdmKernelCapabilityEntryBitmaskSize_IoMemoryMap       = 7,
    NpdmKernelCapabilityEntryBitmaskSize_MemoryRegionMap   = 10,
    NpdmKernelCapabilityEntryBitmaskSize_EnableInterrupts  = 11,
    NpdmKernelCapabilityEntryBitmaskSize_MiscParams        = 13,
    NpdmKernelCapabilityEntryBitmaskSize_KernelVersion     = 14,
    NpdmKernelCapabilityEntryBitmaskSize_HandleTableSize   = 15,
    NpdmKernelCapabilityEntryBitmaskSize_MiscFlags         = 16
} NpdmKernelCapabilityEntryBitmaskSize;

typedef enum : u32 {
    NpdmKernelCapabilityEntryBitmaskPattern_ThreadInfo        = BIT(NpdmKernelCapabilityEntryBitmaskSize_ThreadInfo)        - 1,
    NpdmKernelCapabilityEntryBitmaskPattern_EnableSystemCalls = BIT(NpdmKernelCapabilityEntryBitmaskSize_EnableSystemCalls) - 1,
    NpdmKernelCapabilityEntryBitmaskPattern_MemoryMap         = BIT(NpdmKernelCapabilityEntryBitmaskSize_MemoryMap)         - 1,
    NpdmKernelCapabilityEntryBitmaskPattern_IoMemoryMap       = BIT(NpdmKernelCapabilityEntryBitmaskSize_IoMemoryMap)       - 1,
    NpdmKernelCapabilityEntryBitmaskPattern_MemoryRegionMap   = BIT(NpdmKernelCapabilityEntryBitmaskSize_MemoryRegionMap)   - 1,
    NpdmKernelCapabilityEntryBitmaskPattern_EnableInterrupts  = BIT(NpdmKernelCapabilityEntryBitmaskSize_EnableInterrupts)  - 1,
    NpdmKernelCapabilityEntryBitmaskPattern_MiscParams        = BIT(NpdmKernelCapabilityEntryBitmaskSize_MiscParams)        - 1,
    NpdmKernelCapabilityEntryBitmaskPattern_KernelVersion     = BIT(NpdmKernelCapabilityEntryBitmaskSize_KernelVersion)     - 1,
    NpdmKernelCapabilityEntryBitmaskPattern_HandleTableSize   = BIT(NpdmKernelCapabilityEntryBitmaskSize_HandleTableSize)   - 1,
    NpdmKernelCapabilityEntryBitmaskPattern_MiscFlags         = BIT(NpdmKernelCapabilityEntryBitmaskSize_MiscFlags)         - 1
} NpdmKernelCapabilityEntryBitmaskPattern;

typedef struct {
    u32 bitmask          : NpdmKernelCapabilityEntryBitmaskSize_ThreadInfo + 1;
    u32 lowest_priority  : 6;
    u32 highest_priority : 6;
    u32 min_core_number  : 8;
    u32 max_core_number  : 8;
} NpdmThreadInfo;

NXDT_ASSERT(NpdmThreadInfo, 0x4);

typedef enum : u32 {
    NpdmSystemCallId_None                           = 0,

    NpdmSystemCallId_Reserved1                      = BIT(0),
    NpdmSystemCallId_SetHeapSize                    = BIT(1),
    NpdmSystemCallId_SetMemoryPermission            = BIT(2),
    NpdmSystemCallId_SetMemoryAttribute             = BIT(3),
    NpdmSystemCallId_MapMemory                      = BIT(4),
    NpdmSystemCallId_UnmapMemory                    = BIT(5),
    NpdmSystemCallId_QueryMemory                    = BIT(6),
    NpdmSystemCallId_ExitProcess                    = BIT(7),
    NpdmSystemCallId_CreateThread                   = BIT(8),
    NpdmSystemCallId_StartThread                    = BIT(9),
    NpdmSystemCallId_ExitThread                     = BIT(10),
    NpdmSystemCallId_SleepThread                    = BIT(11),
    NpdmSystemCallId_GetThreadPriority              = BIT(12),
    NpdmSystemCallId_SetThreadPriority              = BIT(13),
    NpdmSystemCallId_GetThreadCoreMask              = BIT(14),
    NpdmSystemCallId_SetThreadCoreMask              = BIT(15),
    NpdmSystemCallId_GetCurrentProcessorNumber      = BIT(16),
    NpdmSystemCallId_SignalEvent                    = BIT(17),
    NpdmSystemCallId_ClearEvent                     = BIT(18),
    NpdmSystemCallId_MapSharedMemory                = BIT(19),
    NpdmSystemCallId_UnmapSharedMemory              = BIT(20),
    NpdmSystemCallId_CreateTransferMemory           = BIT(21),
    NpdmSystemCallId_CloseHandle                    = BIT(22),
    NpdmSystemCallId_ResetSignal                    = BIT(23),

    NpdmSystemCallId_WaitSynchronization            = BIT(0),
    NpdmSystemCallId_CancelSynchronization          = BIT(1),
    NpdmSystemCallId_ArbitrateLock                  = BIT(2),
    NpdmSystemCallId_ArbitrateUnlock                = BIT(3),
    NpdmSystemCallId_WaitProcessWideKeyAtomic       = BIT(4),
    NpdmSystemCallId_SignalProcessWideKey           = BIT(5),
    NpdmSystemCallId_GetSystemTick                  = BIT(6),
    NpdmSystemCallId_ConnectToNamedPort             = BIT(7),
    NpdmSystemCallId_SendSyncRequestLight           = BIT(8),
    NpdmSystemCallId_SendSyncRequest                = BIT(9),
    NpdmSystemCallId_SendSyncRequestWithUserBuffer  = BIT(10),
    NpdmSystemCallId_SendAsyncRequestWithUserBuffer = BIT(11),
    NpdmSystemCallId_GetProcessId                   = BIT(12),
    NpdmSystemCallId_GetThreadId                    = BIT(13),
    NpdmSystemCallId_Break                          = BIT(14),
    NpdmSystemCallId_OutputDebugString              = BIT(15),
    NpdmSystemCallId_ReturnFromException            = BIT(16),
    NpdmSystemCallId_GetInfo                        = BIT(17),
    NpdmSystemCallId_FlushEntireDataCache           = BIT(18),
    NpdmSystemCallId_FlushDataCache                 = BIT(19),
    NpdmSystemCallId_MapPhysicalMemory              = BIT(20),
    NpdmSystemCallId_UnmapPhysicalMemory            = BIT(21),
    NpdmSystemCallId_GetDebugFutureThreadInfo       = BIT(22),
    NpdmSystemCallId_GetLastThreadInfo              = BIT(23),

    NpdmSystemCallId_GetResourceLimitLimitValue     = BIT(0),
    NpdmSystemCallId_GetResourceLimitCurrentValue   = BIT(1),
    NpdmSystemCallId_SetThreadActivity              = BIT(2),
    NpdmSystemCallId_GetThreadContext3              = BIT(3),
    NpdmSystemCallId_WaitForAddress                 = BIT(4),
    NpdmSystemCallId_SignalToAddress                = BIT(5),
    NpdmSystemCallId_SynchronizePreemptionState     = BIT(6),
    NpdmSystemCallId_GetResourceLimitPeakValue      = BIT(7),
    NpdmSystemCallId_Reserved2                      = BIT(8),
    NpdmSystemCallId_CreateIoPool                   = BIT(9),
    NpdmSystemCallId_CreateIoRegion                 = BIT(10),
    NpdmSystemCallId_Reserved3                      = BIT(11),
    NpdmSystemCallId_KernelDebug                    = BIT(12),
    NpdmSystemCallId_ChangeKernelTraceState         = BIT(13),
    NpdmSystemCallId_Reserved4                      = BIT(14),
    NpdmSystemCallId_Reserved5                      = BIT(15),
    NpdmSystemCallId_CreateSession                  = BIT(16),
    NpdmSystemCallId_AcceptSession                  = BIT(17),
    NpdmSystemCallId_ReplyAndReceiveLight           = BIT(18),
    NpdmSystemCallId_ReplyAndReceive                = BIT(19),
    NpdmSystemCallId_ReplyAndReceiveWithUserBuffer  = BIT(20),
    NpdmSystemCallId_CreateEvent                    = BIT(21),
    NpdmSystemCallId_MapIoRegion                    = BIT(22),
    NpdmSystemCallId_UnmapIoRegion                  = BIT(23),

    NpdmSystemCallId_MapPhysicalMemoryUnsafe        = BIT(0),
    NpdmSystemCallId_UnmapPhysicalMemoryUnsafe      = BIT(1),
    NpdmSystemCallId_SetUnsafeLimit                 = BIT(2),
    NpdmSystemCallId_CreateCodeMemory               = BIT(3),
    NpdmSystemCallId_ControlCodeMemory              = BIT(4),
    NpdmSystemCallId_SleepSystem                    = BIT(5),
    NpdmSystemCallId_ReadWriteRegister              = BIT(6),
    NpdmSystemCallId_SetProcessActivity             = BIT(7),
    NpdmSystemCallId_CreateSharedMemory             = BIT(8),
    NpdmSystemCallId_MapTransferMemory              = BIT(9),
    NpdmSystemCallId_UnmapTransferMemory            = BIT(10),
    NpdmSystemCallId_CreateInterruptEvent           = BIT(11),
    NpdmSystemCallId_QueryPhysicalAddress           = BIT(12),
    NpdmSystemCallId_QueryMemoryMapping             = BIT(13),
    NpdmSystemCallId_CreateDeviceAddressSpace       = BIT(14),
    NpdmSystemCallId_AttachDeviceAddressSpace       = BIT(15),
    NpdmSystemCallId_DetachDeviceAddressSpace       = BIT(16),
    NpdmSystemCallId_MapDeviceAddressSpaceByForce   = BIT(17),
    NpdmSystemCallId_MapDeviceAddressSpaceAligned   = BIT(18),
    NpdmSystemCallId_MapDeviceAddressSpace          = BIT(19),
    NpdmSystemCallId_UnmapDeviceAddressSpace        = BIT(20),
    NpdmSystemCallId_InvalidateProcessDataCache     = BIT(21),
    NpdmSystemCallId_StoreProcessDataCache          = BIT(22),
    NpdmSystemCallId_FlushProcessDataCache          = BIT(23),

    NpdmSystemCallId_DebugActiveProcess             = BIT(0),
    NpdmSystemCallId_BreakDebugProcess              = BIT(1),
    NpdmSystemCallId_TerminateDebugProcess          = BIT(2),
    NpdmSystemCallId_GetDebugEvent                  = BIT(3),
    NpdmSystemCallId_ContinueDebugEvent             = BIT(4),
    NpdmSystemCallId_GetProcessList                 = BIT(5),
    NpdmSystemCallId_GetThreadList                  = BIT(6),
    NpdmSystemCallId_GetDebugThreadContext          = BIT(7),
    NpdmSystemCallId_SetDebugThreadContext          = BIT(8),
    NpdmSystemCallId_QueryDebugProcessMemory        = BIT(9),
    NpdmSystemCallId_ReadDebugProcessMemory         = BIT(10),
    NpdmSystemCallId_WriteDebugProcessMemory        = BIT(11),
    NpdmSystemCallId_SetHardwareBreakPoint          = BIT(12),
    NpdmSystemCallId_GetDebugThreadParam            = BIT(13),
    NpdmSystemCallId_Reserved6                      = BIT(14),
    NpdmSystemCallId_GetSystemInfo                  = BIT(15),
    NpdmSystemCallId_CreatePort                     = BIT(16),
    NpdmSystemCallId_ManageNamedPort                = BIT(17),
    NpdmSystemCallId_ConnectToPort                  = BIT(18),
    NpdmSystemCallId_SetProcessMemoryPermission     = BIT(19),
    NpdmSystemCallId_MapProcessMemory               = BIT(20),
    NpdmSystemCallId_UnmapProcessMemory             = BIT(21),
    NpdmSystemCallId_QueryProcessMemory             = BIT(22),
    NpdmSystemCallId_MapProcessCodeMemory           = BIT(23),

    NpdmSystemCallId_UnmapProcessCodeMemory         = BIT(0),
    NpdmSystemCallId_CreateProcess                  = BIT(1),
    NpdmSystemCallId_StartProcess                   = BIT(2),
    NpdmSystemCallId_TerminateProcess               = BIT(3),
    NpdmSystemCallId_GetProcessInfo                 = BIT(4),
    NpdmSystemCallId_CreateResourceLimit            = BIT(5),
    NpdmSystemCallId_SetResourceLimitLimitValue     = BIT(6),
    NpdmSystemCallId_CallSecureMonitor              = BIT(7),
    NpdmSystemCallId_Reserved7                      = BIT(8),
    NpdmSystemCallId_Reserved8                      = BIT(9),
    NpdmSystemCallId_Reserved9                      = BIT(10),
    NpdmSystemCallId_Reserved10                     = BIT(11),
    NpdmSystemCallId_Reserved11                     = BIT(12),
    NpdmSystemCallId_Reserved12                     = BIT(13),
    NpdmSystemCallId_Reserved13                     = BIT(14),
    NpdmSystemCallId_Reserved14                     = BIT(15),
    NpdmSystemCallId_Reserved15                     = BIT(16),
    NpdmSystemCallId_Reserved16                     = BIT(17),
    NpdmSystemCallId_Reserved17                     = BIT(18),
    NpdmSystemCallId_Reserved18                     = BIT(19),
    NpdmSystemCallId_Reserved19                     = BIT(20),
    NpdmSystemCallId_Reserved20                     = BIT(21),
    NpdmSystemCallId_Reserved21                     = BIT(22),
    NpdmSystemCallId_Reserved22                     = BIT(23),

    NpdmSystemCallId_MapInsecurePhysicalMemory      = BIT(0),
    NpdmSystemCallId_UnmapInsecurePhysicalMemory    = BIT(1),
    NpdmSystemCallId_Reserved23                     = BIT(2),
    NpdmSystemCallId_Reserved24                     = BIT(3),
    NpdmSystemCallId_Reserved25                     = BIT(4),
    NpdmSystemCallId_Reserved26                     = BIT(5),
    NpdmSystemCallId_Reserved27                     = BIT(6),
    NpdmSystemCallId_Reserved28                     = BIT(7),
    NpdmSystemCallId_Reserved29                     = BIT(8),
    NpdmSystemCallId_Reserved30                     = BIT(9),
    NpdmSystemCallId_Reserved31                     = BIT(10),
    NpdmSystemCallId_Reserved32                     = BIT(11),
    NpdmSystemCallId_Reserved33                     = BIT(12),
    NpdmSystemCallId_Reserved34                     = BIT(13),
    NpdmSystemCallId_Reserved35                     = BIT(14),
    NpdmSystemCallId_Reserved36                     = BIT(15),
    NpdmSystemCallId_Reserved37                     = BIT(16),
    NpdmSystemCallId_Reserved38                     = BIT(17),
    NpdmSystemCallId_Reserved39                     = BIT(18),
    NpdmSystemCallId_Reserved40                     = BIT(19),
    NpdmSystemCallId_Reserved41                     = BIT(20),
    NpdmSystemCallId_Reserved42                     = BIT(21),
    NpdmSystemCallId_Reserved43                     = BIT(22),
    NpdmSystemCallId_Reserved44                     = BIT(23),

    NpdmSystemCallId_Reserved45                     = BIT(0),
    NpdmSystemCallId_Reserved46                     = BIT(1),
    NpdmSystemCallId_Reserved47                     = BIT(2),
    NpdmSystemCallId_Reserved48                     = BIT(3),
    NpdmSystemCallId_Reserved49                     = BIT(4),
    NpdmSystemCallId_Reserved50                     = BIT(5),
    NpdmSystemCallId_Reserved51                     = BIT(6),
    NpdmSystemCallId_Reserved52                     = BIT(7),
    NpdmSystemCallId_Reserved53                     = BIT(8),
    NpdmSystemCallId_Reserved54                     = BIT(9),
    NpdmSystemCallId_Reserved55                     = BIT(10),
    NpdmSystemCallId_Reserved56                     = BIT(11),
    NpdmSystemCallId_Reserved57                     = BIT(12),
    NpdmSystemCallId_Reserved58                     = BIT(13),
    NpdmSystemCallId_Reserved59                     = BIT(14),
    NpdmSystemCallId_Reserved60                     = BIT(15),
    NpdmSystemCallId_Reserved61                     = BIT(16),
    NpdmSystemCallId_Reserved62                     = BIT(17),
    NpdmSystemCallId_Reserved63                     = BIT(18),
    NpdmSystemCallId_Reserved64                     = BIT(19),
    NpdmSystemCallId_Reserved65                     = BIT(20),
    NpdmSystemCallId_Reserved66                     = BIT(21),
    NpdmSystemCallId_Reserved67                     = BIT(22),
    NpdmSystemCallId_Reserved68                     = BIT(23),

    NpdmSystemCallId_Count                          = 0xC0
} NpdmSystemCallId;

typedef struct {
    u32 bitmask                      : NpdmKernelCapabilityEntryBitmaskSize_EnableSystemCalls + 1;
    NpdmSystemCallId system_call_ids : 24;
    u32 index                        : 3;
} NpdmEnableSystemCalls;

NXDT_ASSERT(NpdmEnableSystemCalls, 0x4);

typedef enum : u32 {
    NpdmPermissionType_RW = 0,
    NpdmPermissionType_RO = 1
} NpdmPermissionType;

typedef struct {
    u32 bitmask                        : NpdmKernelCapabilityEntryBitmaskSize_MemoryMap + 1;
    u32 begin_address                  : 24;
    NpdmPermissionType permission_type : 1;
} NpdmMemoryMapType1;

NXDT_ASSERT(NpdmMemoryMapType1, 0x4);

typedef enum : u32 {
    NpdmMappingType_Io     = 0,
    NpdmMappingType_Static = 1
} NpdmMappingType;

typedef struct {
    u32 bitmask                  : NpdmKernelCapabilityEntryBitmaskSize_MemoryMap + 1;
    u32 size                     : 20;
    u32 reserved                 : 4;
    NpdmMappingType mapping_type : 1;
} NpdmMemoryMapType2;

NXDT_ASSERT(NpdmMemoryMapType2, 0x4);

typedef struct {
    union {
        NpdmMemoryMapType1 type1;
        NpdmMemoryMapType2 type2;
    };
} NpdmMemoryMap;

NXDT_ASSERT(NpdmMemoryMap, 0x4);

typedef struct {
    u32 bitmask       : NpdmKernelCapabilityEntryBitmaskSize_IoMemoryMap + 1;
    u32 begin_address : 24;
} NpdmIoMemoryMap;

NXDT_ASSERT(NpdmIoMemoryMap, 0x4);

typedef enum : u32 {
    NpdmRegionType_NoMapping         = 0,
    NpdmRegionType_KernelTraceBuffer = 1,
    NpdmRegionType_OnMemoryBootImage = 2,
    NpdmRegionType_DTB               = 3,
    NpdmRegionType_Count             = 4
} NpdmRegionType;

typedef struct {
    u32 bitmask                          : NpdmKernelCapabilityEntryBitmaskSize_MemoryRegionMap + 1;
    NpdmRegionType region_type_0         : 6;
    NpdmPermissionType permission_type_0 : 1;
    NpdmRegionType region_type_1         : 6;
    NpdmPermissionType permission_type_1 : 1;
    NpdmRegionType region_type_2         : 6;
    NpdmPermissionType permission_type_2 : 1;
} NpdmMemoryRegionMap;

NXDT_ASSERT(NpdmMemoryRegionMap, 0x4);

typedef struct {
    u32 bitmask            : NpdmKernelCapabilityEntryBitmaskSize_EnableInterrupts + 1;
    u32 interrupt_number_0 : 10;
    u32 interrupt_number_1 : 10;
} NpdmEnableInterrupts;

NXDT_ASSERT(NpdmEnableInterrupts, 0x4);

typedef enum : u32 {
    NpdmProgramType_System      = 0,
    NpdmProgramType_Application = 1,
    NpdmProgramType_Applet      = 2,
    NpdmProgramType_Count       = 3
} NpdmProgramType;

typedef struct {
    u32 bitmask                  : NpdmKernelCapabilityEntryBitmaskSize_MiscParams + 1;
    NpdmProgramType program_type : 3;
    u32 reserved                 : 15;
} NpdmMiscParams;

NXDT_ASSERT(NpdmMiscParams, 0x4);

typedef struct {
    u32 bitmask       : NpdmKernelCapabilityEntryBitmaskSize_KernelVersion + 1;
    u32 minor_version : 4;
    u32 major_version : 13;
} NpdmKernelVersion;

NXDT_ASSERT(NpdmKernelVersion, 0x4);

typedef struct {
    u32 bitmask           : NpdmKernelCapabilityEntryBitmaskSize_HandleTableSize + 1;
    u32 handle_table_size : 10;
    u32 reserved          : 6;
} NpdmHandleTableSize;

NXDT_ASSERT(NpdmHandleTableSize, 0x4);

typedef struct {
    u32 bitmask          : NpdmKernelCapabilityEntryBitmaskSize_MiscFlags + 1;
    u32 enable_debug     : 1;
    u32 force_debug_prod : 1;
    u32 force_debug      : 1;
    u32 reserved         : 12;
} NpdmMiscFlags;

NXDT_ASSERT(NpdmMiscFlags, 0x4);

typedef struct {
    u8 *raw_data;
    u64 raw_data_size;
    NpdmMetaHeader *meta_header;
    NpdmAcidHeader *acid_header;
    NpdmFsAccessControlDescriptor *acid_fac_descriptor;
    NpdmSrvAccessControlDescriptorEntry *acid_sac_descriptor;
    NpdmKernelCapabilityDescriptorEntry *acid_kc_descriptor;
    NpdmAciHeader *aci_header;
    NpdmFsAccessControlData *aci_fac_data;
    NpdmSrvAccessControlDescriptorEntry *aci_sac_descriptor;
    NpdmKernelCapabilityDescriptorEntry *aci_kc_descriptor;
} NpdmContext;

bool npdmInitializeContext(NpdmContext *out, PartitionFileSystemContext *pfs_ctx);

NX_INLINE void npdmFreeContext(NpdmContext *npdm_ctx)
{
    if (!npdm_ctx) return;
    if (npdm_ctx->raw_data) free(npdm_ctx->raw_data);
    memset(npdm_ctx, 0, sizeof(NpdmContext));
}

NX_INLINE bool npdmIsValidContext(const NpdmContext *npdm_ctx)
{
    return (npdm_ctx && npdm_ctx->raw_data && npdm_ctx->raw_data_size && npdm_ctx->meta_header && npdm_ctx->acid_header && npdm_ctx->acid_fac_descriptor && \
            ((npdm_ctx->acid_header->srv_access_control_size && npdm_ctx->acid_sac_descriptor) || (!npdm_ctx->acid_header->srv_access_control_size && !npdm_ctx->acid_sac_descriptor)) && \
            ((npdm_ctx->acid_header->kernel_capability_size && npdm_ctx->acid_kc_descriptor) || (!npdm_ctx->acid_header->kernel_capability_size && !npdm_ctx->acid_kc_descriptor)) && \
            npdm_ctx->aci_header && npdm_ctx->aci_fac_data && \
            ((npdm_ctx->aci_header->srv_access_control_size && npdm_ctx->aci_sac_descriptor) || (!npdm_ctx->aci_header->srv_access_control_size && !npdm_ctx->aci_sac_descriptor)) && \
            ((npdm_ctx->aci_header->kernel_capability_size && npdm_ctx->aci_kc_descriptor) || (!npdm_ctx->aci_header->kernel_capability_size && !npdm_ctx->aci_kc_descriptor)));
}

NX_INLINE u32 npdmGetKernelCapabilityDescriptorEntryBitmaskPattern(NpdmKernelCapabilityDescriptorEntry *entry)
{
    return (entry ? (((entry->value + 1) & ~entry->value) - 1) : 0);
}

#ifdef __cplusplus
}
#endif

#endif
