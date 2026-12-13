/*
 * keys.h
 *
 * Copyright (c) 2018-2020, SciresM.
 * Copyright (c) 2019, shchmue.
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

#ifndef __KEYS_H__
#define __KEYS_H__

#include "nca_key_enums.h"

#ifdef __cplusplus
extern "C" {
#endif

bool keysLoadKeyset(void);

const u8 *keysGetNcaHeaderKey(void);

const u8 *keysGetNcaKeyAreaEncryptionKey(NcaKeyAreaEncryptionKeyIndex kaek_index, NcaKeyGeneration key_generation);

bool keysDecryptRsaOaepWrappedTitleKey(const void *rsa_wrapped_titlekey, void *out_titlekey);

const u8 *keysGetTicketCommonKey(NcaKeyGeneration key_generation);

const u8 *keysGetGameCardInfoKey(void);

#ifdef __cplusplus
}
#endif

#endif
