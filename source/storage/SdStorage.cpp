/*
 * SdStorage.cpp
 *
 * Copyright (c) 2026, zKinqJustin.
 * Licensed under GPL-3.0 (see LICENSE).
 */

#include "storage/SdStorage.hpp"
#include "storage/PathUtils.hpp"

#include <core/nxdt_utils.h>

#include <cerrno>
#include <cstdio>
#include <cstring>
#include <sys/stat.h>
#include <unistd.h>

namespace nxextract::storage {

bool SdStorage::pathExists(const std::string& path) {
    struct stat st{};
    return stat(path.c_str(), &st) == 0;
}

bool SdStorage::directoryExists(const std::string& path) {
    struct stat st{};
    return stat(path.c_str(), &st) == 0 && S_ISDIR(st.st_mode);
}

bool SdStorage::ensureDirectory(const std::string& dirPath) {
    if (dirPath.empty()) return false;
    utilsCreateDirectoryTree(dirPath.c_str(), true);
    return directoryExists(dirPath);
}

bool SdStorage::ensureParentDirectory(const std::string& filePath) {
    if (filePath.empty()) return false;
    utilsCreateDirectoryTree(filePath.c_str(), false);
    return true;
}

bool SdStorage::getFreeSpace(uint64_t* outTotalBytes, uint64_t* outFreeBytes) {
    u64 total = 0;
    u64 freeSpace = 0;
    if (!utilsGetFileSystemStatsByPath(DEVOPTAB_SDMC_DEVICE "/", &total, &freeSpace)) {
        return false;
    }
    if (outTotalBytes) *outTotalBytes = static_cast<uint64_t>(total);
    if (outFreeBytes) *outFreeBytes = static_cast<uint64_t>(freeSpace);
    return true;
}

bool SdStorage::isWritable(std::string* outError) {
    if (!ensureDirectory(NXEXTRACT_DUMP_ROOT)) {
        if (outError) *outError = "Ordner /NXExtract/ konnte auf der SD-Karte nicht erstellt werden.";
        return false;
    }

    const std::string probePath = joinPath(NXEXTRACT_DUMP_ROOT, ".nxextract_write_probe");
    FILE* fp = std::fopen(probePath.c_str(), "wb");
    if (!fp) {
        if (outError) {
            *outError = "SD-Karte ist schreibgeschützt oder fehlerhaft (errno=" + std::to_string(errno) + ").";
        }
        return false;
    }

    const char marker = '1';
    bool wrote = (std::fwrite(&marker, 1, 1, fp) == 1);
    int closeRc = std::fclose(fp);
    std::remove(probePath.c_str());
    utilsCommitSdCardFileSystemChanges();

    if (!wrote || closeRc != 0) {
        if (outError) *outError = "Schreibtest auf der SD-Karte fehlgeschlagen.";
        return false;
    }
    return true;
}

std::string SdStorage::makeStagingPath(const std::string& finalPath) {
    return finalPath + ".nxextract_tmp";
}

bool SdStorage::commitStagedDirectory(const std::string& stagingDir,
                                      const std::string& finalDir,
                                      bool allowOverwrite,
                                      std::string* outError) {
    if (!directoryExists(stagingDir)) {
        if (outError) *outError = "Temporärer Dump-Ordner fehlt: " + stagingDir;
        return false;
    }

    std::string backupDir;
    bool movedOld = false;

    if (pathExists(finalDir)) {
        if (!allowOverwrite) {
            if (outError) *outError = "Zielordner existiert bereits: " + finalDir;
            return false;
        }

        backupDir = finalDir + ".nxextract_old";
        if (directoryExists(backupDir)) {
            fsdevDeleteDirectoryRecursively(backupDir.c_str());
        }
        if (std::rename(finalDir.c_str(), backupDir.c_str()) != 0) {
            if (outError) *outError = "Bestehender Zielordner konnte nicht vorbereitet werden (errno=" + std::to_string(errno) + ").";
            return false;
        }
        movedOld = true;
    }

    if (std::rename(stagingDir.c_str(), finalDir.c_str()) != 0) {
        int errCode = errno;
        LOG_MSG_ERROR("std::rename failed: \"%s\" -> \"%s\" (errno=%d)", stagingDir.c_str(), finalDir.c_str(), errCode);
        // Restore previous dump so existing user data is never damaged
        if (movedOld) {
            std::rename(backupDir.c_str(), finalDir.c_str());
        }
        if (outError) *outError = "Finalisieren des Dump-Ordners fehlgeschlagen (errno=" + std::to_string(errCode) + ").";
        return false;
    }

    if (movedOld) {
        fsdevDeleteDirectoryRecursively(backupDir.c_str());
    }

    utilsCommitSdCardFileSystemChanges();
    return true;
}

void SdStorage::cleanupStagingDirectory(const std::string& stagingDir, const std::string& reason) {
    if (stagingDir.empty()) return;

    // Safety guard: never delete anything that does not carry our explicit staging suffix
    static constexpr const char* kSuffix = ".nxextract_tmp";
    if (stagingDir.size() <= std::strlen(kSuffix) ||
        stagingDir.compare(stagingDir.size() - std::strlen(kSuffix), std::strlen(kSuffix), kSuffix) != 0) {
        LOG_MSG_ERROR("Refusing to clean up non-staging path: %s", stagingDir.c_str());
        return;
    }

    if (!directoryExists(stagingDir)) return;

    Result rc = fsdevDeleteDirectoryRecursively(stagingDir.c_str());
    if (R_FAILED(rc)) {
        LOG_MSG_ERROR("fsdevDeleteDirectoryRecursively failed for \"%s\" (0x%X)", stagingDir.c_str(), rc);
        // Leave an explicit incomplete marker if removal failed
        const std::string markerPath = joinPath(stagingDir, "INCOMPLETE_DUMP.txt");
        if (FILE* fp = std::fopen(markerPath.c_str(), "wb")) {
            std::fprintf(fp, "NXExtract: Unvollstaendiger Dump (%s)\n", reason.c_str());
            std::fclose(fp);
        }
    }
    utilsCommitSdCardFileSystemChanges();
}

void SdStorage::commitFileSystem() {
    utilsCommitSdCardFileSystemChanges();
}

} // namespace nxextract::storage
