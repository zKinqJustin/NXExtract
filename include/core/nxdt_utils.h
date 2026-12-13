/*
 * nxdt_utils.h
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

#ifndef __NXDT_UTILS_H__
#define __NXDT_UTILS_H__

#include "nxdt_includes.h"

#ifdef __cplusplus
extern "C" {
#endif

#define SCOPED_LOCK(mtx)        for(UtilsScopedLock ANONYMOUS_VARIABLE(scoped_lock_) CLEANUP(utilsUnlockScope) = utilsLockScope(mtx); ANONYMOUS_VARIABLE(scoped_lock_).cond; ANONYMOUS_VARIABLE(scoped_lock_).cond = 0)

#define SCOPED_TRY_LOCK(mtx)    for(UtilsScopedLock ANONYMOUS_VARIABLE(scoped_lock_) CLEANUP(utilsUnlockScope) = utilsTryLockScope(mtx); ANONYMOUS_VARIABLE(scoped_lock_).cond; ANONYMOUS_VARIABLE(scoped_lock_).cond = 0)

typedef struct {
    Mutex *mtx;
    bool lock;
    int cond;
} UtilsScopedLock;

typedef enum : u8 {
    UtilsCustomFirmwareType_Unknown    = 0,
    UtilsCustomFirmwareType_Atmosphere = 1,
    UtilsCustomFirmwareType_SXOS       = 2,
    UtilsCustomFirmwareType_ReiNX      = 3,
    UtilsCustomFirmwareType_Count      = 4
} UtilsCustomFirmwareType;

bool utilsInitializeResources(void);

bool utilsInitializeDumpSubsystems(char *out_err, size_t out_err_size);

bool utilsAreDumpSubsystemsInitialized(void);

void utilsCloseResources(void);

const char *utilsGetLaunchPath(void);

FsFileSystem *utilsGetSdCardFileSystemObject(void);

int utilsGetNxLinkFileDescriptor(void);

bool utilsCommitSdCardFileSystemChanges(void);

u32 utilsGetAtmosphereVersion(void);

u8 utilsGetAtmosphereKeyGeneration(void);

void utilsGetAtmosphereTargetFirmware(SdkAddOnVersion *out);

bool utilsGetAtmosphereEmummcStatus(void);

UtilsCustomFirmwareType utilsGetCustomFirmwareType(void);

bool utilsIsMarikoUnit(void);

bool utilsIsDevelopmentUnit(void);

bool utilsIsTerraUnit(void);

bool utilsIsAppletMode(void);

void utilsSetLongRunningProcessState(bool state);

bool utilsCreateThread(Thread *out_thread, ThreadFunc func, void *arg, int cpu_id);
void utilsJoinThread(Thread *thread);

__attribute__((format(printf, 3, 4))) bool utilsAppendFormattedStringToBuffer(char **dst, size_t *dst_size, const char *fmt, ...);

void utilsReplaceIllegalCharacters(char *str, bool ascii_only);

char *utilsEscapeCharacters(const char *str, const char *chars_to_escape, const char escape_char);

void utilsTrimString(char *str);

void utilsGenerateHexString(char *dst, size_t dst_size, const void *src, size_t src_size, bool uppercase);

bool utilsParseHexString(void *dst, size_t dst_size, const char *src, size_t src_size);

void utilsGenerateFormattedSizeString(double size, char *dst, size_t dst_size);

bool utilsGetFileSystemStatsByPath(const char *path, u64 *out_total, u64 *out_free);

bool utilsCheckIfFileExists(const char *path);

void utilsRemoveConcatenationFile(const char *path);

bool utilsCreateConcatenationFile(const char *path);

void utilsCreateDirectoryTree(const char *path, bool create_last_element);

bool utilsGetDirectorySize(const char *path, u64 *out_size);

bool utilsDeleteDirectoryRecursively(const char *path);

char *utilsGeneratePath(const char *prefix, const char *filename, const char *extension);

void utilsPrintConsoleError(const char *msg);

NX_INLINE void utilsSleep(u64 seconds)
{
    if (seconds) svcSleepThread(seconds * (u64)1000000000);
}

NX_INLINE void utilsAppletLoopDelay(void)
{
    svcSleepThread(THIRTY_FPS_DELAY);
}

NX_INLINE UtilsScopedLock utilsLockScope(Mutex *mtx)
{
    UtilsScopedLock scoped_lock = { mtx, !mutexIsLockedByCurrentThread(mtx), 1 };
    if (scoped_lock.lock) mutexLock(scoped_lock.mtx);
    return scoped_lock;
}

NX_INLINE UtilsScopedLock utilsTryLockScope(Mutex *mtx)
{
    UtilsScopedLock scoped_lock = { mtx, !mutexIsLockedByCurrentThread(mtx), 1 };
    if (scoped_lock.lock) scoped_lock.cond = (int)mutexTryLock(scoped_lock.mtx);
    return scoped_lock;
}

NX_INLINE void utilsUnlockScope(UtilsScopedLock *scoped_lock)
{
    if (scoped_lock->lock) mutexUnlock(scoped_lock->mtx);
}

#ifdef __cplusplus
}
#endif

#endif
