/*
 * PathUtils.cpp
 *
 * Copyright (c) 2026, zKinqJustin.
 * Licensed under GPL-3.0 (see LICENSE).
 */

#include "storage/PathUtils.hpp"

#include <algorithm>
#include <array>
#include <cctype>
#include <cstdio>

namespace nxextract::storage {

namespace {

bool isIllegalFsChar(unsigned char c) {
    if (c < 0x20 || c == 0x7F) return true;
    switch (c) {
        case '\\':
        case '/':
        case ':':
        case '*':
        case '?':
        case '"':
        case '<':
        case '>':
        case '|':
            return true;
        default:
            return false;
    }
}

bool isReservedFatDeviceName(std::string_view name) {
    std::string upper;
    upper.reserve(name.size());
    for (char ch : name) {
        if (ch == '.') break; // Strip extension when checking reserved stem
        upper.push_back(static_cast<char>(std::toupper(static_cast<unsigned char>(ch))));
    }

    static constexpr std::array<std::string_view, 22> kReserved = {
        "CON", "PRN", "AUX", "NUL",
        "COM1", "COM2", "COM3", "COM4", "COM5", "COM6", "COM7", "COM8", "COM9",
        "LPT1", "LPT2", "LPT3", "LPT4", "LPT5", "LPT6", "LPT7", "LPT8", "LPT9"
    };

    return std::find(kReserved.begin(), kReserved.end(), upper) != kReserved.end();
}

size_t utf8SafeTruncateLength(std::string_view s, size_t maxBytes) {
    if (s.size() <= maxBytes) return s.size();
    size_t pos = maxBytes;
    // Walk back over UTF-8 continuation bytes (10xxxxxx)
    while (pos > 0 && (static_cast<unsigned char>(s[pos]) & 0xC0) == 0x80) {
        --pos;
    }
    return pos;
}

void trimEdgeDotsAndSpaces(std::string& s) {
    while (!s.empty() && (s.front() == ' ' || s.front() == '.')) {
        s.erase(s.begin());
    }
    while (!s.empty() && (s.back() == ' ' || s.back() == '.' || s.back() == '_')) {
        s.pop_back();
    }
}

} // namespace

std::string sanitizeSegment(std::string_view input, size_t maxBytes) {
    if (maxBytes == 0) maxBytes = 1;

    std::string out;
    out.reserve(input.size());

    bool prevUnderscore = false;
    bool prevSpace = false;

    for (size_t i = 0; i < input.size(); ++i) {
        unsigned char c = static_cast<unsigned char>(input[i]);

        if (c == '\0') break;

        if (isIllegalFsChar(c)) {
            if (!prevUnderscore && !out.empty()) {
                out.push_back('_');
                prevUnderscore = true;
                prevSpace = false;
            }
            continue;
        }

        if (c == ' ' || c == '\t') {
            if (!prevSpace && !out.empty()) {
                out.push_back(' ');
                prevSpace = true;
                prevUnderscore = false;
            }
            continue;
        }

        out.push_back(static_cast<char>(c));
        prevUnderscore = (c == '_');
        prevSpace = false;
    }

    trimEdgeDotsAndSpaces(out);

    // Prevent bare dot traversal or empty segments
    if (out.empty() || out == "." || out == "..") {
        out = "Untitled";
    }

    if (isReservedFatDeviceName(out)) {
        out = "_" + out;
    }

    if (out.size() > maxBytes) {
        out.resize(utf8SafeTruncateLength(out, maxBytes));
        trimEdgeDotsAndSpaces(out);
        if (out.empty()) {
            out = "Untitled";
            if (out.size() > maxBytes) out.resize(maxBytes);
        }
    }

    return out;
}

bool isSafeRelativePath(std::string_view relPath) {
    if (relPath.empty()) return false;
    if (relPath.front() == '/' || relPath.front() == '\\') return false;
    if (relPath.size() >= 2 && std::isalpha(static_cast<unsigned char>(relPath[0])) && relPath[1] == ':') {
        return false;
    }

    size_t start = 0;
    while (start <= relPath.size()) {
        size_t end = relPath.find('/', start);
        if (end == std::string_view::npos) end = relPath.size();

        std::string_view segment = relPath.substr(start, end - start);
        if (segment.empty() || segment == "." || segment == "..") {
            return false;
        }

        for (char ch : segment) {
            unsigned char uc = static_cast<unsigned char>(ch);
            if (uc == '\0' || uc < 0x20 || ch == '\\' || ch == ':') {
                return false;
            }
        }

        if (end == relPath.size()) break;
        start = end + 1;
    }

    return true;
}

std::string joinPath(std::string_view base, std::string_view child) {
    if (base.empty()) return std::string(child);
    if (child.empty()) return std::string(base);

    while (base.size() > 1 && base.back() == '/' && base[base.size() - 2] != ':') {
        base.remove_suffix(1);
    }
    while (!child.empty() && child.front() == '/') {
        child.remove_prefix(1);
    }

    if (base.back() == '/') {
        return std::string(base) + std::string(child);
    }
    return std::string(base) + "/" + std::string(child);
}

std::string formatTitleId(uint64_t titleId) {
    char buf[20];
    std::snprintf(buf, sizeof(buf), "%016llX", static_cast<unsigned long long>(titleId));
    return std::string(buf);
}

std::string makeGameFolderName(std::string_view gameName, uint64_t titleId, bool includeTitleId) {
    const std::string tidSuffix = " [" + formatTitleId(titleId) + "]";
    const size_t maxBaseBytes = includeTitleId ? (100 - tidSuffix.size()) : 100;
    std::string base = sanitizeSegment(gameName, maxBaseBytes);
    if (includeTitleId) {
        return base + tidSuffix;
    }
    return base;
}

std::string makeDlcFolderName(uint32_t dlcIndex, uint64_t dlcTitleId, std::string_view customName) {
    const std::string tidSuffix = " [" + formatTitleId(dlcTitleId) + "]";
    if (!customName.empty()) {
        std::string clean = sanitizeSegment(customName, 100 - tidSuffix.size());
        return clean + tidSuffix;
    }
    char prefix[32];
    std::snprintf(prefix, sizeof(prefix), "DLC %03u", static_cast<unsigned>(dlcIndex));
    return std::string(prefix) + tidSuffix;
}

std::string resolveUniquePath(std::string_view desiredPath,
                              const std::function<bool(const std::string&)>& existsFn) {
    std::string candidate(desiredPath);
    if (!existsFn || !existsFn(candidate)) {
        return candidate;
    }

    for (uint32_t i = 2; i < 10000; ++i) {
        std::string next = std::string(desiredPath) + " (" + std::to_string(i) + ")";
        if (!existsFn(next)) {
            return next;
        }
    }

    return std::string(desiredPath) + " (overflow)";
}

std::string formatByteSize(uint64_t bytes) {
    static constexpr const char* kUnits[] = {"B", "KiB", "MiB", "GiB", "TiB"};
    double value = static_cast<double>(bytes);
    size_t unitIdx = 0;
    while (value >= 1024.0 && unitIdx + 1 < 5) {
        value /= 1024.0;
        ++unitIdx;
    }

    char buf[32];
    if (unitIdx == 0) {
        std::snprintf(buf, sizeof(buf), "%llu B", static_cast<unsigned long long>(bytes));
    } else {
        std::snprintf(buf, sizeof(buf), "%.2f %s", value, kUnits[unitIdx]);
    }
    return std::string(buf);
}

std::string formatDuration(uint64_t totalSeconds) {
    uint64_t hours = totalSeconds / 3600;
    uint64_t minutes = (totalSeconds % 3600) / 60;
    uint64_t seconds = totalSeconds % 60;

    char buf[64];
    if (hours > 0) {
        std::snprintf(buf, sizeof(buf), "%llu:%02llu:%02llu",
                      static_cast<unsigned long long>(hours),
                      static_cast<unsigned long long>(minutes),
                      static_cast<unsigned long long>(seconds));
    } else {
        std::snprintf(buf, sizeof(buf), "%02llu:%02llu",
                      static_cast<unsigned long long>(minutes),
                      static_cast<unsigned long long>(seconds));
    }
    return std::string(buf);
}

} // namespace nxextract::storage

