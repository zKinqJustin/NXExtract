/*
 * bftff.h
 *
 * Copyright (c) 2018, simontime.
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

#ifndef __BFTTF_H__
#define __BFTTF_H__

#ifdef __cplusplus
extern "C" {
#endif

typedef enum : u8 {
    BfttfFontType_Standard             = 0,
    BfttfFontType_NintendoExt          = 1,
    BfttfFontType_Korean               = 2,
    BfttfFontType_ChineseSimplified    = 3,
    BfttfFontType_ExtChineseSimplified = 4,
    BfttfFontType_ChineseTraditional   = 5,
    BfttfFontType_Count                = 6
} BfttfFontType;

typedef struct {
    BfttfFontType type;
    u32 size;
    void *address;
} BfttfFontData;

bool bfttfInitialize(void);

void bfttfExit(void);

bool bfttfGetFontByType(BfttfFontData *font, BfttfFontType font_type);

#ifdef __cplusplus
}
#endif

#endif
