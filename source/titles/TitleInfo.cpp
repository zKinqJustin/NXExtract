/*
 * TitleInfo.cpp
 *
 * Copyright (c) 2026, zKinqJustin.
 * Licensed under GPL-3.0 (see LICENSE).
 */

#include "titles/TitleInfo.hpp"
#include "storage/PathUtils.hpp"

#include <algorithm>
#include <cctype>

namespace nxextract::titles {

namespace {

std::string toLowerAscii(std::string_view s) {
    std::string out;
    out.reserve(s.size());
    for (char c : s) {
        out.push_back(static_cast<char>(std::tolower(static_cast<unsigned char>(c))));
    }
    return out;
}

bool containsCaseInsensitive(std::string_view haystack, std::string_view needleLower) {
    if (needleLower.empty()) return true;
    std::string hayLower = toLowerAscii(haystack);
    return hayLower.find(needleLower) != std::string::npos;
}

} // namespace

const char* storageOriginLabel(StorageOrigin origin) {
    switch (origin) {
        case StorageOrigin::BuiltInUser: return "Systemspeicher";
        case StorageOrigin::SdCard:      return "SD-Karte";
        case StorageOrigin::GameCard:    return "Gamecard";
        default:                         return "Unbekannt";
    }
}

const char* sortModeLabel(LibrarySortMode mode) {
    switch (mode) {
        case LibrarySortMode::NameAsc:          return "Name (A-Z)";
        case LibrarySortMode::NameDesc:         return "Name (Z-A)";
        case LibrarySortMode::TitleIdAsc:       return "Titel-ID";
        case LibrarySortMode::ContentCountDesc: return "Meiste Inhalte";
        default:                                return "Name (A-Z)";
    }
}

const char* contentKindLabel(ContentKind kind) {
    switch (kind) {
        case ContentKind::Base:   return "Base";
        case ContentKind::Update: return "Update";
        case ContentKind::Dlc:    return "DLC";
        default:                  return "Unbekannt";
    }
}

std::vector<size_t> filterAndSortGames(const std::vector<GameEntry>& games,
                                       std::string_view searchQuery,
                                       LibrarySortMode sortMode) {
    std::string queryLower = toLowerAscii(searchQuery);
    std::vector<size_t> indices;
    indices.reserve(games.size());

    for (size_t i = 0; i < games.size(); ++i) {
        const auto& g = games[i];
        if (!queryLower.empty()) {
            std::string tidHex = storage::formatTitleId(g.appId);
            if (!containsCaseInsensitive(g.name, queryLower) &&
                !containsCaseInsensitive(g.publisher, queryLower) &&
                !containsCaseInsensitive(tidHex, queryLower)) {
                continue;
            }
        }
        indices.push_back(i);
    }

    auto cmp = [&](size_t aIdx, size_t bIdx) -> bool {
        const auto& a = games[aIdx];
        const auto& b = games[bIdx];
        switch (sortMode) {
            case LibrarySortMode::NameAsc: {
                std::string la = toLowerAscii(a.name);
                std::string lb = toLowerAscii(b.name);
                if (la != lb) return la < lb;
                return a.appId < b.appId;
            }
            case LibrarySortMode::NameDesc: {
                std::string la = toLowerAscii(a.name);
                std::string lb = toLowerAscii(b.name);
                if (la != lb) return la > lb;
                return a.appId < b.appId;
            }
            case LibrarySortMode::TitleIdAsc:
                return a.appId < b.appId;
            case LibrarySortMode::ContentCountDesc: {
                uint32_t ca = a.availableContentCount();
                uint32_t cb = b.availableContentCount();
                if (ca != cb) return ca > cb;
                std::string la = toLowerAscii(a.name);
                std::string lb = toLowerAscii(b.name);
                if (la != lb) return la < lb;
                return a.appId < b.appId;
            }
        }
        return a.appId < b.appId;
    };

    std::stable_sort(indices.begin(), indices.end(), cmp);
    return indices;
}

bool gameFolderNameCollides(const std::vector<GameEntry>& games, uint64_t appId) {
    std::string targetName;
    bool found = false;
    for (const auto& g : games) {
        if (g.appId == appId) {
            targetName = toLowerAscii(storage::makeGameFolderName(g.name, g.appId, false));
            found = true;
            break;
        }
    }
    if (!found) return false;

    for (const auto& g : games) {
        if (g.appId == appId) continue;
        std::string otherName = toLowerAscii(storage::makeGameFolderName(g.name, g.appId, false));
        if (otherName == targetName) return true;
    }
    return false;
}

} // namespace nxextract::titles
