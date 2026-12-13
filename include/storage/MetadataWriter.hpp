#pragma once

#include <cstdint>
#include <string>
#include <utility>
#include <vector>

namespace nxextract::storage {

struct AreaStatusNote {
    std::string area;
    std::string reason;
};

struct DumpMetadataRecord {
    std::string appName = "NXExtract";
    std::string appVersion = "1.0.0";
    std::string gameName;
    uint64_t titleId = 0;
    std::string contentType;
    uint32_t contentVersion = 0;
    std::string displayVersion;
    std::string timestampUtc;
    std::string status;
    std::vector<std::string> extractedAreas;
    std::vector<AreaStatusNote> skippedAreas;
    std::vector<AreaStatusNote> failedAreas;
    uint64_t totalFilesWritten = 0;
    uint64_t totalBytesWritten = 0;
    std::string verificationNote;
};

std::string serializeDumpInfoJson(const DumpMetadataRecord& record);

bool writeDumpInfoJsonFile(const std::string& filePath,
                           const DumpMetadataRecord& record,
                           std::string* outError = nullptr);

std::string currentUtcIsoTimestamp();

}
