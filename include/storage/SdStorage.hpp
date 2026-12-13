/*
 * SdStorage.hpp
 *
 * Copyright (c) 2026, zKinqJustin.
 * Licensed under GPL-3.0 (see LICENSE).
 */

#pragma once

#include <cstdint>
#include <string>

namespace nxextract::storage {

class SdStorage {
  public:
    static bool pathExists(const std::string& path);
    static bool directoryExists(const std::string& path);

    static bool ensureDirectory(const std::string& dirPath);
    static bool ensureParentDirectory(const std::string& filePath);

    static bool getFreeSpace(uint64_t* outTotalBytes, uint64_t* outFreeBytes);
    static bool isWritable(std::string* outError = nullptr);

    static std::string makeStagingPath(const std::string& finalPath);

    /// Atomically moves stagingDir to finalDir. If allowOverwrite is true and finalDir exists,
    /// backs up finalDir temporarily before replacing so a failure never destroys existing user data.
    static bool commitStagedDirectory(const std::string& stagingDir,
                                      const std::string& finalDir,
                                      bool allowOverwrite,
                                      std::string* outError = nullptr);

    /// Safely deletes only a staging directory created by an aborted/failed dump.
    /// If deletion fails, writes a marker file indicating incomplete output.
    static void cleanupStagingDirectory(const std::string& stagingDir, const std::string& reason);

    static void commitFileSystem();
};

} // namespace nxextract::storage
