/*
 * nca_key_enums.h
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

#ifndef __NCA_KEY_ENUMS_H__
#define __NCA_KEY_ENUMS_H__

#ifdef __cplusplus
extern "C" {
#endif

typedef enum : u8 {
    NcaKeyGeneration_Since100NUP  = 0,
    NcaKeyGeneration_Since300NUP  = 2,
    NcaKeyGeneration_Since301NUP  = 3,
    NcaKeyGeneration_Since400NUP  = 4,
    NcaKeyGeneration_Since500NUP  = 5,
    NcaKeyGeneration_Since600NUP  = 6,
    NcaKeyGeneration_Since620NUP  = 7,
    NcaKeyGeneration_Since700NUP  = 8,
    NcaKeyGeneration_Since810NUP  = 9,
    NcaKeyGeneration_Since900NUP  = 10,
    NcaKeyGeneration_Since910NUP  = 11,
    NcaKeyGeneration_Since1210NUP = 12,
    NcaKeyGeneration_Since1300NUP = 13,
    NcaKeyGeneration_Since1400NUP = 14,
    NcaKeyGeneration_Since1500NUP = 15,
    NcaKeyGeneration_Since1600NUP = 16,
    NcaKeyGeneration_Since1700NUP = 17,
    NcaKeyGeneration_Since1800NUP = 18,
    NcaKeyGeneration_Since1900NUP = 19,
    NcaKeyGeneration_Since2000NUP = 20,
    NcaKeyGeneration_Since2100NUP = 21,
    NcaKeyGeneration_Since2200NUP = 22,
    NcaKeyGeneration_Since2300NUP = 23,
    NcaKeyGeneration_Current      = NcaKeyGeneration_Since2300NUP,
    NcaKeyGeneration_Max          = 32
} NcaKeyGeneration;

typedef enum : u8 {
    NcaKeyAreaEncryptionKeyIndex_Application = 0,
    NcaKeyAreaEncryptionKeyIndex_Ocean       = 1,
    NcaKeyAreaEncryptionKeyIndex_System      = 2,
    NcaKeyAreaEncryptionKeyIndex_Count       = 3
} NcaKeyAreaEncryptionKeyIndex;

typedef enum : u8 {
    NcaSignatureKeyGeneration_Since100NUP = 0,
    NcaSignatureKeyGeneration_Since900NUP = 1,
    NcaSignatureKeyGeneration_Current     = NcaSignatureKeyGeneration_Since900NUP,
    NcaSignatureKeyGeneration_Max         = (NcaSignatureKeyGeneration_Current + 1)
} NcaSignatureKeyGeneration;

#ifdef __cplusplus
}
#endif

#endif
