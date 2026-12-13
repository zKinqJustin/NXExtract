/*
 * nxdt_devoptab.h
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

#ifndef __NXDT_DEVOPTAB_H__
#define __NXDT_DEVOPTAB_H__

#include "../pfs.h"
#include "../hfs.h"
#include "../romfs.h"
#include "fatfs/ff.h"

#ifdef __cplusplus
extern "C" {
#endif

#define DEVOPTAB_MOUNT_NAME_LENGTH      32

#define DEVOPTAB_INIT_ERROR_STATE       int _errno = 0; \
                                        errno = 0
#define DEVOPTAB_SET_ERROR(x)           _errno = errno = (x)
#define DEVOPTAB_IS_ERROR_SET           (_errno != 0)

#define DEVOPTAB_DECL_DEV_CTX           DevoptabDeviceContext *dev_ctx = (DevoptabDeviceContext*)r->deviceData
#define DEVOPTAB_DECL_FS_CTX(type)      type *fs_ctx = (type*)dev_ctx->fs_ctx
#define DEVOPTAB_DECL_FILE_STATE(type)  type *file = (type*)fd
#define DEVOPTAB_DECL_DIR_STATE(type)   type *dir = (dirState ? (type*)dirState->dirStruct : NULL)

#define DEVOPTAB_EXIT                   goto end
#define DEVOPTAB_SET_ERROR_AND_EXIT(x)  \
do { \
    DEVOPTAB_SET_ERROR(x); \
    DEVOPTAB_EXIT; \
} while(0)

#define DEVOPTAB_RETURN_INT(x)          return (DEVOPTAB_IS_ERROR_SET ? -1 : (x))
#define DEVOPTAB_RETURN_PTR(x)          return (DEVOPTAB_IS_ERROR_SET ? NULL : (x))
#define DEVOPTAB_RETURN_BOOL            return (DEVOPTAB_IS_ERROR_SET ? false : true)
#define DEVOPTAB_RETURN_UNSUPPORTED_OP  errno = ENOSYS; \
                                        return -1

#define DEVOPTAB_INIT_VARS              devoptabControlMutex(true); \
                                        DEVOPTAB_INIT_ERROR_STATE; \
                                        DEVOPTAB_DECL_DEV_CTX; \
                                        if (!dev_ctx->initialized) DEVOPTAB_SET_ERROR_AND_EXIT(ENODEV)

#define DEVOPTAB_INIT_FILE_VARS(type)   DEVOPTAB_DECL_FILE_STATE(type); \
                                        DEVOPTAB_INIT_VARS; \
                                        if (!file) DEVOPTAB_SET_ERROR_AND_EXIT(EINVAL)

#define DEVOPTAB_INIT_DIR_VARS(type)    DEVOPTAB_DECL_DIR_STATE(type); \
                                        DEVOPTAB_INIT_VARS; \
                                        if (!dir) DEVOPTAB_SET_ERROR_AND_EXIT(EINVAL)

#define DEVOPTAB_DEINIT_VARS            devoptabControlMutex(false)

typedef struct {
    bool initialized;
    char name[DEVOPTAB_MOUNT_NAME_LENGTH];
    time_t mount_time;
    devoptab_t device;
    void *fs_ctx;
} DevoptabDeviceContext;

bool devoptabMountPartitionFileSystemDevice(PartitionFileSystemContext *pfs_ctx, const char *name);

bool devoptabMountHashFileSystemDevice(HashFileSystemContext *hfs_ctx, const char *name);

bool devoptabMountRomFileSystemDevice(RomFileSystemContext *romfs_ctx, const char *name);

bool devoptabMountFatFsDevice(FATFS *fatfs, const char *name);

void devoptabUnmountDevice(const char *name);

void devoptabUnmountAllDevices(void);

void devoptabControlMutex(bool lock);

#ifdef __cplusplus
}
#endif

#endif
