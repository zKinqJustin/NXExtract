#pragma once

#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

namespace nxextract::titles {

enum class ContentKind {
    Base = 0,
    Update = 1,
    Dlc = 2
};

enum class StorageOrigin {
    Unknown = 0,
    BuiltInUser = 1,
    SdCard = 2,
    GameCard = 3
};

struct ContentVariantInfo {
    bool available = false;
    uint64_t titleId = 0;
    uint32_t versionValue = 0;
    std::string displayVersion;
    StorageOrigin storage = StorageOrigin::Unknown;
    uint64_t totalSize = 0;
    uint32_t programNcaCount = 0;
    uint32_t dataNcaCount = 0;
    bool hasRomFs = false;
    bool hasExeFs = false;
    bool hasSparseBase = false;
    bool sectionsProbed = false;
};

struct DlcEntry {
    uint32_t index = 0;
    uint64_t titleId = 0;
    uint32_t versionValue = 0;
    StorageOrigin storage = StorageOrigin::Unknown;
    uint64_t totalSize = 0;
    bool hasDataPatch = false;
    uint64_t patchTitleId = 0;
    uint32_t patchVersionValue = 0;
    bool hasRomFs = true;
    bool hasExeFs = false;
    bool sectionsProbed = false;
    std::string displayName;
    std::string folderName;
};

struct GameEntry {
    uint64_t appId = 0;
    std::string name;
    std::string publisher;
    std::string displayVersion;
    std::vector<uint8_t> iconJpeg;

    ContentVariantInfo base;
    ContentVariantInfo update;
    std::vector<DlcEntry> dlcs;

    bool detailsProbed = false;

    uint32_t availableContentCount() const {
        uint32_t c = 0;
        if (base.available) ++c;
        if (update.available) ++c;
        c += static_cast<uint32_t>(dlcs.size());
        return c;
    }

    bool hasAnyDumpableContent() const {
        return base.available || update.available || !dlcs.empty();
    }
};

enum class LibrarySortMode {
    NameAsc = 0,
    NameDesc = 1,
    TitleIdAsc = 2,
    ContentCountDesc = 3
};

const char* storageOriginLabel(StorageOrigin origin);
const char* sortModeLabel(LibrarySortMode mode);
const char* contentKindLabel(ContentKind kind);

std::vector<size_t> filterAndSortGames(const std::vector<GameEntry>& games,
                                       std::string_view searchQuery,
                                       LibrarySortMode sortMode);

bool gameFolderNameCollides(const std::vector<GameEntry>& games, uint64_t appId);

}
