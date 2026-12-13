/*
 * MetadataWriter.hpp
 *
 * Copyright (c) 2026, zKinqJustin.
 * Licensed under GPL-3.0 (see LICENSE).
 */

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
    std::string contentType;      // "Base", "Update", "DLC"
    uint32_t contentVersion = 0;
    std::string displayVersion;
    std::string timestampUtc;     // ISO-8601 UTC
    std::string status;           // "completed", "partial", "cancelled", "failed"
    std::vector<std::string> extractedAreas;
    std::vector<AreaStatusNote> skippedAreas;
    std::vector<AreaStatusNote> failedAreas;
    uint64_t totalFilesWritten = 0;
    uint64_t totalBytesWritten = 0;
    std::string verificationNote; // e.g., file/byte count verification or optional SHA-256
};

/// Serializes a DumpMetadataRecord into a clean, escaped, pretty-printed JSON string.
/// Contains NO keys, tickets, or sensitive console/personal data.
std::string serializeDumpInfoJson(const DumpMetadataRecord& record);

/// Writes dump-info.json to the specified path.
bool writeDumpInfoJsonFile(const std::string& filePath,
                           const DumpMetadataRecord& record,
                           std::string* outError = nullptr);

/// Returns current UTC timestamp in ISO-8601 format (YYYY-MM-DDTHH:MM:SSZ).
std::string currentUtcIsoTimestamp();

} // namespace nxextract::storage
