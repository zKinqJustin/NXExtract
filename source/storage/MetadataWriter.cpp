/*
 * MetadataWriter.cpp
 *
 * Copyright (c) 2026, zKinqJustin.
 * Licensed under GPL-3.0 (see LICENSE).
 */

#include "storage/MetadataWriter.hpp"
#include "storage/PathUtils.hpp"

#include <cstdio>
#include <ctime>
#include <fstream>
#include <sstream>

namespace nxextract::storage {

namespace {

std::string escapeJsonString(std::string_view input) {
    std::string out;
    out.reserve(input.size() + 8);
    for (unsigned char c : input) {
        switch (c) {
            case '"':  out += "\\\""; break;
            case '\\': out += "\\\\"; break;
            case '\b': out += "\\b"; break;
            case '\f': out += "\\f"; break;
            case '\n': out += "\\n"; break;
            case '\r': out += "\\r"; break;
            case '\t': out += "\\t"; break;
            default:
                if (c < 0x20) {
                    char buf[8];
                    std::snprintf(buf, sizeof(buf), "\\u%04X", static_cast<unsigned>(c));
                    out += buf;
                } else {
                    out.push_back(static_cast<char>(c));
                }
                break;
        }
    }
    return out;
}

void writeStringArray(std::ostringstream& oss, const std::vector<std::string>& items) {
    oss << "[";
    for (size_t i = 0; i < items.size(); ++i) {
        if (i > 0) oss << ", ";
        oss << "\"" << escapeJsonString(items[i]) << "\"";
    }
    oss << "]";
}

void writeAreaNoteArray(std::ostringstream& oss, const std::vector<AreaStatusNote>& notes) {
    if (notes.empty()) {
        oss << "[]";
        return;
    }
    oss << "[\n";
    for (size_t i = 0; i < notes.size(); ++i) {
        oss << "    { \"area\": \"" << escapeJsonString(notes[i].area)
            << "\", \"reason\": \"" << escapeJsonString(notes[i].reason) << "\" }";
        if (i + 1 < notes.size()) oss << ",";
        oss << "\n";
    }
    oss << "  ]";
}

} // namespace

std::string serializeDumpInfoJson(const DumpMetadataRecord& record) {
    std::ostringstream oss;
    oss << "{\n";
    oss << "  \"app_name\": \"" << escapeJsonString(record.appName) << "\",\n";
    oss << "  \"app_version\": \"" << escapeJsonString(record.appVersion) << "\",\n";
    oss << "  \"game_name\": \"" << escapeJsonString(record.gameName) << "\",\n";
    oss << "  \"title_id\": \"" << formatTitleId(record.titleId) << "\",\n";
    oss << "  \"content_type\": \"" << escapeJsonString(record.contentType) << "\",\n";
    oss << "  \"content_version\": " << record.contentVersion << ",\n";
    oss << "  \"display_version\": \"" << escapeJsonString(record.displayVersion) << "\",\n";
    oss << "  \"timestamp_utc\": \"" << escapeJsonString(record.timestampUtc) << "\",\n";
    oss << "  \"status\": \"" << escapeJsonString(record.status) << "\",\n";
    oss << "  \"extracted_areas\": ";
    writeStringArray(oss, record.extractedAreas);
    oss << ",\n";
    oss << "  \"skipped_areas\": ";
    writeAreaNoteArray(oss, record.skippedAreas);
    oss << ",\n";
    oss << "  \"failed_areas\": ";
    writeAreaNoteArray(oss, record.failedAreas);
    oss << ",\n";
    oss << "  \"total_files_written\": " << record.totalFilesWritten << ",\n";
    oss << "  \"total_bytes_written\": " << record.totalBytesWritten << ",\n";
    oss << "  \"verification\": \"" << escapeJsonString(record.verificationNote) << "\"\n";
    oss << "}\n";
    return oss.str();
}

bool writeDumpInfoJsonFile(const std::string& filePath,
                           const DumpMetadataRecord& record,
                           std::string* outError) {
    const std::string content = serializeDumpInfoJson(record);
    std::ofstream ofs(filePath, std::ios::binary | std::ios::trunc);
    if (!ofs.is_open()) {
        if (outError) *outError = "Konnte dump-info.json nicht öffnen: " + filePath;
        return false;
    }

    ofs.write(content.data(), static_cast<std::streamsize>(content.size()));
    ofs.flush();
    if (!ofs.good()) {
        if (outError) *outError = "Schreibfehler bei dump-info.json: " + filePath;
        return false;
    }

    ofs.close();
    return true;
}

std::string currentUtcIsoTimestamp() {
    std::time_t now = std::time(nullptr);
    std::tm utcTm{};
#ifdef _WIN32
    gmtime_s(&utcTm, &now);
#else
    gmtime_r(&now, &utcTm);
#endif
    char buf[80];
    std::snprintf(buf, sizeof(buf), "%04d-%02d-%02dT%02d:%02d:%02dZ",
                  utcTm.tm_year + 1900, utcTm.tm_mon + 1, utcTm.tm_mday,
                  utcTm.tm_hour, utcTm.tm_min, utcTm.tm_sec);
    return std::string(buf);
}

} // namespace nxextract::storage

