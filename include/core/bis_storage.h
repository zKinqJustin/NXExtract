/*
 * bis_storage.h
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

#ifndef __BIS_STORAGE_H__
#define __BIS_STORAGE_H__

#ifdef __cplusplus
extern "C" {
#endif

bool bisStorageInitialize(void);

void bisStorageExit(void);

const char *bisStorageGetGptPartitionNameByBisPartitionId(u8 bis_partition_id);

const char *bisStorageGetSystemInitializerPartitionNameByBisPartitionId(u8 bis_partition_id);

const char *bisStorageGetMountNameByBisPartitionId(u8 bis_partition_id);

FsStorage *bisStorageGetFsStorageByFatFsDriveNumber(u8 drive_number);

void bisStorageControlMutex(bool lock);

#ifdef __cplusplus
}
#endif

#endif
