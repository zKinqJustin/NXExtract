/*
 * PathUtils.hpp
 *
 * Copyright (c) 2026, zKinqJustin.
 * Licensed under GPL-3.0 (see LICENSE).
 */

#pragma once

#include <cstddef>
#include <cstdint>
#include <functional>
#include <string>
#include <string_view>

namespace nxextract::storage {

/// Sanitizes a single filesystem path component (file or folder name) for FAT32/exFAT/SDMC.
/// Removes/replaces illegal characters, prevents traversal ("." / ".."), strips trailing dots/spaces,
/// avoids Windows/FAT reserved device names, and truncates safely on UTF-8 codepoint boundaries.
std::string sanitizeSegment(std::string_view input, size_t maxBytes = 100);

/// Returns true iff relPath is a safe relative path with no traversal (".."),
/// no leading slash, no backslashes, no NUL bytes, and no drive-letter prefixes.
bool isSafeRelativePath(std::string_view relPath);

/// Joins two path components with a single '/'.
std::string joinPath(std::string_view base, std::string_view child);

/// Formats a 64-bit Switch Title ID as 16 uppercase hex digits.
std::string formatTitleId(uint64_t titleId);

/// Builds a sanitized game folder name. Appends " [TITLEID]" when includeTitleId is true.
std::string makeGameFolderName(std::string_view gameName, uint64_t titleId, bool includeTitleId = false);

/// Builds a sanitized, uniquely identifiable folder name for a DLC entry.
std::string makeDlcFolderName(uint32_t dlcIndex, uint64_t dlcTitleId, std::string_view customName = "");

/// Resolves a unique non-existing path by appending " (2)", " (3)", ... when desiredPath already exists.
std::string resolveUniquePath(std::string_view desiredPath,
                              const std::function<bool(const std::string&)>& existsFn);

/// Formats a byte count into a human-readable IEC unit string (B, KiB, MiB, GiB, TiB).
std::string formatByteSize(uint64_t bytes);

/// Formats elapsed/remaining seconds into MM:SS or H:MM:SS.
std::string formatDuration(uint64_t totalSeconds);

} // namespace nxextract::storage
