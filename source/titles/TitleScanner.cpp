/*
 * TitleScanner.cpp
 *
 * Copyright (c) 2026, zKinqJustin.
 * Licensed under GPL-3.0 (see LICENSE).
 */

#include "titles/TitleScanner.hpp"
#include "storage/PathUtils.hpp"

#include <core/nxdt_utils.h>
#include <core/nacp.h>
#include <core/nca.h>
#include <core/pfs.h>
#include <core/title.h>
#include <utils/scope_guard.hpp>

#include <algorithm>
#include <cstring>
#include <unordered_map>

namespace nxextract::titles {

namespace {

StorageOrigin toStorageOrigin(u8 storageId) {
    switch (storageId) {
        case NcmStorageId_BuiltInUser: return StorageOrigin::BuiltInUser;
        case NcmStorageId_SdCard:      return StorageOrigin::SdCard;
        case NcmStorageId_GameCard:    return StorageOrigin::GameCard;
        default:                       return StorageOrigin::Unknown;
    }
}

TitleInfo* selectBestTitleInfo(TitleInfo* head) {
    if (!head) return nullptr;
    TitleInfo* best = head;
    for (TitleInfo* cur = head->next; cur != nullptr; cur = cur->next) {
        if (cur->version.value > best->version.value) {
            best = cur;
        } else if (cur->version.value == best->version.value &&
                   best->storage_id == NcmStorageId_GameCard &&
                   cur->storage_id != NcmStorageId_GameCard) {
            best = cur;
        }
    }
    return best;
}

std::string readDisplayVersionFromControlNca(const TitleInfo* info) {
    if (!info) return {};
    NcmContentInfo* ctrlInfo = titleGetContentInfoByTypeAndIdOffset(info, NcmContentType_Control, 0);
    if (!ctrlInfo) return {};

    NcaContext* ncaCtx = static_cast<NcaContext*>(std::calloc(1, sizeof(NcaContext)));
    if (!ncaCtx) return {};
    ON_SCOPE_EXIT { std::free(ncaCtx); };

    HashFileSystemPartitionType hfsPart = (info->storage_id == NcmStorageId_GameCard)
        ? HashFileSystemPartitionType_Secure
        : HashFileSystemPartitionType_None;

    if (!ncaInitializeContext(ncaCtx, info->storage_id, hfsPart, &(info->meta_key), ctrlInfo, nullptr)) {
        return {};
    }

    NacpContext* nacpCtx = static_cast<NacpContext*>(std::calloc(1, sizeof(NacpContext)));
    if (!nacpCtx) return {};
    ON_SCOPE_EXIT {
        nacpFreeContext(nacpCtx);
        std::free(nacpCtx);
    };

    if (!nacpInitializeContext(nacpCtx, ncaCtx) || !nacpCtx->data) {
        return {};
    }

    char verBuf[0x11] = {0};
    std::memcpy(verBuf, nacpCtx->data->display_version, 0x10);
    utilsTrimString(verBuf);
    return std::string(verBuf);
}

void probeNcaSectionsForTitleInfo(const TitleInfo* info,
                                  bool inspectDataNca,
                                  bool& outHasRomFs,
                                  bool& outHasExeFs,
                                  bool& outHasSparse) {
    outHasRomFs = false;
    outHasExeFs = false;
    outHasSparse = false;
    if (!info || !info->content_infos || info->content_count == 0) return;

    HashFileSystemPartitionType hfsPart = (info->storage_id == NcmStorageId_GameCard)
        ? HashFileSystemPartitionType_Secure
        : HashFileSystemPartitionType_None;

    NcaContext* ncaCtx = static_cast<NcaContext*>(std::calloc(1, sizeof(NcaContext)));
    if (!ncaCtx) return;
    ON_SCOPE_EXIT { std::free(ncaCtx); };

    for (u32 i = 0; i < info->content_count; ++i) {
        const NcmContentInfo* ci = &(info->content_infos[i]);
        bool matchType = inspectDataNca
            ? (ci->content_type == NcmContentType_Data || ci->content_type == NcmContentType_Program)
            : (ci->content_type == NcmContentType_Program);
        if (!matchType) continue;

        std::memset(ncaCtx, 0, sizeof(NcaContext));
        if (!ncaInitializeContext(ncaCtx, info->storage_id, hfsPart, &(info->meta_key), ci, nullptr)) {
            continue;
        }

        for (u8 secIdx = 0; secIdx < NCA_FS_HEADER_COUNT; ++secIdx) {
            NcaFsSectionContext* fsCtx = &(ncaCtx->fs_ctx[secIdx]);
            if (!fsCtx->enabled) continue;

            if (fsCtx->has_sparse_layer) {
                outHasSparse = true;
            }

            if (fsCtx->section_type == NcaFsSectionType_RomFs ||
                fsCtx->section_type == NcaFsSectionType_PatchRomFs ||
                fsCtx->section_type == NcaFsSectionType_Nca0RomFs) {
                outHasRomFs = true;
            } else if (fsCtx->section_type == NcaFsSectionType_PartitionFs) {
                // Verify whether this PartitionFs is actually an ExeFS (not a Logo PFS0)
                if (!ncaCtx->rights_id_available || ncaCtx->titlekey_retrieved) {
                    PartitionFileSystemContext pfsCtx{};
                    if (pfsInitializeContext(&pfsCtx, fsCtx)) {
                        if (pfsCtx.is_exefs) {
                            outHasExeFs = true;
                        }
                        pfsFreeContext(&pfsCtx);
                    }
                } else if (secIdx == 0 && ci->content_type == NcmContentType_Program) {
                    // Section 0 of Program NCA is ExeFS even if titlekey couldn't be verified yet
                    outHasExeFs = true;
                }
            }
        }
    }
}

} // namespace

bool TitleScanner::scanInstalledUserGames(std::vector<GameEntry>& outGames, std::string* outError) {
    outGames.clear();

    u32 count = 0;
    TitleApplicationMetadata** entries = titleGetApplicationMetadataEntries(false, &count);
    if (!entries || count == 0) {
        if (entries) std::free(entries);
        // Zero installed user games is not a crash; return true with empty list
        return true;
    }
    ON_SCOPE_EXIT { std::free(entries); };

    outGames.reserve(count);

    for (u32 i = 0; i < count; ++i) {
        const TitleApplicationMetadata* meta = entries[i];
        if (!meta || meta->title_id == 0) continue;

        TitleUserApplicationData appData{};
        if (!titleGetUserApplicationData(meta->title_id, &appData)) {
            continue;
        }
        ON_SCOPE_EXIT { titleFreeUserApplicationData(&appData); };

        GameEntry game;
        game.appId = meta->title_id;
        game.name = (meta->name && meta->name[0] != '\0')
            ? std::string(meta->name)
            : storage::formatTitleId(meta->title_id);
        game.publisher = (meta->publisher && meta->publisher[0] != '\0')
            ? std::string(meta->publisher)
            : "";

        if (meta->icon_data && meta->icon_size > 0) {
            const auto* bytes = static_cast<const uint8_t*>(meta->icon_data);
            game.iconJpeg.assign(bytes, bytes + meta->icon_size);
        }

        // Base Game
        if (TitleInfo* baseInfo = selectBestTitleInfo(appData.app_info)) {
            game.base.available = true;
            game.base.titleId = baseInfo->meta_key.id;
            game.base.versionValue = baseInfo->version.value;
            game.base.storage = toStorageOrigin(baseInfo->storage_id);
            game.base.totalSize = baseInfo->size;
            game.base.programNcaCount = titleGetContentCountByType(baseInfo, NcmContentType_Program);
            game.base.dataNcaCount = titleGetContentCountByType(baseInfo, NcmContentType_Data);
            game.base.hasRomFs = (game.base.programNcaCount > 0 || game.base.dataNcaCount > 0);
            game.base.hasExeFs = (game.base.programNcaCount > 0);
        }

        // Update / Patch
        if (TitleInfo* patchInfo = selectBestTitleInfo(appData.patch_info)) {
            game.update.available = true;
            game.update.titleId = patchInfo->meta_key.id;
            game.update.versionValue = patchInfo->version.value;
            game.update.storage = toStorageOrigin(patchInfo->storage_id);
            game.update.totalSize = patchInfo->size;
            game.update.programNcaCount = titleGetContentCountByType(patchInfo, NcmContentType_Program);
            game.update.dataNcaCount = titleGetContentCountByType(patchInfo, NcmContentType_Data);
            game.update.hasRomFs = (game.update.programNcaCount > 0);
            game.update.hasExeFs = (game.update.programNcaCount > 0);
        }

        // Build map of installed DLC DataPatches (by base DLC Title ID)
        std::unordered_map<uint64_t, TitleInfo*> dlcPatches;
        for (TitleInfo* dp = appData.aoc_patch_info; dp != nullptr; dp = dp->next) {
            uint64_t aocTid = titleGetAddOnContentIdByDataPatchId(dp->meta_key.id);
            auto it = dlcPatches.find(aocTid);
            if (it == dlcPatches.end() || dp->version.value > it->second->version.value) {
                dlcPatches[aocTid] = dp;
            }
        }

        // Deduplicate DLCs by Title ID (keep highest version)
        std::unordered_map<uint64_t, TitleInfo*> uniqueDlcs;
        for (TitleInfo* aoc = appData.aoc_info; aoc != nullptr; aoc = aoc->next) {
            auto it = uniqueDlcs.find(aoc->meta_key.id);
            if (it == uniqueDlcs.end() || aoc->version.value > it->second->version.value) {
                uniqueDlcs[aoc->meta_key.id] = aoc;
            }
        }

        for (const auto& [dlcTid, aoc] : uniqueDlcs) {
            DlcEntry dlc;
            dlc.titleId = dlcTid;
            dlc.index = static_cast<uint32_t>(dlcTid & 0xFFFULL);
            dlc.versionValue = aoc->version.value;
            dlc.storage = toStorageOrigin(aoc->storage_id);
            dlc.totalSize = aoc->size;
            dlc.hasRomFs = (titleGetContentCountByType(aoc, NcmContentType_Data) > 0 ||
                            titleGetContentCountByType(aoc, NcmContentType_Program) > 0);
            dlc.hasExeFs = (titleGetContentCountByType(aoc, NcmContentType_Program) > 0);

            auto patchIt = dlcPatches.find(dlcTid);
            if (patchIt != dlcPatches.end()) {
                dlc.hasDataPatch = true;
                dlc.patchTitleId = patchIt->second->meta_key.id;
                dlc.patchVersionValue = patchIt->second->version.value;
                dlc.totalSize += patchIt->second->size;
            }

            char labelBuf[32];
            std::snprintf(labelBuf, sizeof(labelBuf), "DLC %03u", static_cast<unsigned>(dlc.index));
            dlc.displayName = labelBuf;
            dlc.folderName = storage::makeDlcFolderName(dlc.index, dlc.titleId);
            game.dlcs.push_back(std::move(dlc));
        }

        std::sort(game.dlcs.begin(), game.dlcs.end(), [](const DlcEntry& a, const DlcEntry& b) {
            return a.titleId < b.titleId;
        });

        // Initial version label from installed version numbers (refined with NACP on detail open)
        if (game.update.available) {
            game.displayVersion = "v" + std::to_string(game.update.versionValue);
        } else if (game.base.available) {
            game.displayVersion = "v" + std::to_string(game.base.versionValue);
        } else {
            game.displayVersion = "DLC";
        }

        if (game.hasAnyDumpableContent()) {
            outGames.push_back(std::move(game));
        }
    }

    if (outError) outError->clear();
    return true;
}

void TitleScanner::probeGameContentSections(GameEntry& game) {
    if (game.detailsProbed) return;

    TitleUserApplicationData appData{};
    if (!titleGetUserApplicationData(game.appId, &appData)) {
        return;
    }
    ON_SCOPE_EXIT { titleFreeUserApplicationData(&appData); };

    if (TitleInfo* baseInfo = selectBestTitleInfo(appData.app_info)) {
        probeNcaSectionsForTitleInfo(baseInfo, false,
                                     game.base.hasRomFs, game.base.hasExeFs, game.base.hasSparseBase);
        game.base.sectionsProbed = true;
        std::string dv = readDisplayVersionFromControlNca(baseInfo);
        if (!dv.empty()) {
            game.base.displayVersion = dv;
            if (!game.update.available) game.displayVersion = "v" + dv;
        }
    }

    if (TitleInfo* patchInfo = selectBestTitleInfo(appData.patch_info)) {
        probeNcaSectionsForTitleInfo(patchInfo, false,
                                     game.update.hasRomFs, game.update.hasExeFs, game.update.hasSparseBase);
        game.update.sectionsProbed = true;
        std::string dv = readDisplayVersionFromControlNca(patchInfo);
        if (!dv.empty()) {
            game.update.displayVersion = dv;
            game.displayVersion = "v" + dv;
        }
    }

    for (auto& dlc : game.dlcs) {
        TitleInfo* matchedAoc = nullptr;
        for (TitleInfo* aoc = appData.aoc_info; aoc != nullptr; aoc = aoc->next) {
            if (aoc->meta_key.id == dlc.titleId) {
                if (!matchedAoc || aoc->version.value > matchedAoc->version.value) {
                    matchedAoc = aoc;
                }
            }
        }
        if (matchedAoc) {
            bool sparse = false;
            probeNcaSectionsForTitleInfo(matchedAoc, true, dlc.hasRomFs, dlc.hasExeFs, sparse);
            dlc.sectionsProbed = true;
        }
    }

    game.detailsProbed = true;
}

bool TitleScanner::isGameCardStateUpdated() {
    return titleIsGameCardInfoUpdated();
}

} // namespace nxextract::titles

