#pragma once

#include <cstddef>
#include <cstdint>
#include <functional>
#include <string>
#include <string_view>

namespace nxextract::storage {

std::string sanitizeSegment(std::string_view input, size_t maxBytes = 100);

bool isSafeRelativePath(std::string_view relPath);

std::string joinPath(std::string_view base, std::string_view child);

std::string formatTitleId(uint64_t titleId);

std::string makeGameFolderName(std::string_view gameName, uint64_t titleId, bool includeTitleId = false);

std::string makeDlcFolderName(uint32_t dlcIndex, uint64_t dlcTitleId, std::string_view customName = "");

std::string resolveUniquePath(std::string_view desiredPath,
                              const std::function<bool(const std::string&)>& existsFn);

std::string formatByteSize(uint64_t bytes);

std::string formatDuration(uint64_t totalSeconds);

}
