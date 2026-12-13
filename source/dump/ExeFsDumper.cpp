/*
 * ExeFsDumper.cpp
 *
 * Copyright (c) 2026, zKinqJustin.
 * Licensed under GPL-3.0 (see LICENSE).
 */

#include "dump/ExeFsDumper.hpp"
#include "storage/PathUtils.hpp"
#include "storage/SdStorage.hpp"

#include <core/nxdt_utils.h>
#include <utils/scope_guard.hpp>

#include <algorithm>
#include <cerrno>
#include <cstdio>
#include <cstdlib>
#include <unistd.h>

namespace nxextract::dump {

namespace {
constexpr size_t kChunkSize = 0x100000; // 1 MiB streaming buffer
constexpr uint64_t kSdSpaceSafetyMargin = 16ULL * 1024ULL * 1024ULL; // 16 MiB
} // namespace

AreaExtractionOutcome ExeFsDumper::extract(PartitionFileSystemContext* pfsCtx,
                                           const std::string& targetDir,
                                           const StreamProgressCallbacks& cb) {
    AreaExtractionOutcome outcome;

    if (!pfsCtx || !pfsIsValidContext(pfsCtx)) {
        outcome.errorMessage = "Ungültiger ExeFS-Kontext.";
        return outcome;
    }

    u64 totalSize = 0;
    if (!pfsGetTotalDataSize(pfsCtx, &totalSize)) {
        outcome.errorMessage = "ExeFS-Gesamtgröße konnte nicht ermittelt werden.";
        return outcome;
    }
    outcome.expectedBytes = totalSize;

    u32 entryCount = pfsGetEntryCount(pfsCtx);
    if (entryCount == 0) {
        outcome.errorMessage = "ExeFS enthält keine Dateien.";
        return outcome;
    }

    // Check SD free space before writing
    uint64_t freeSpace = 0;
    if (storage::SdStorage::getFreeSpace(nullptr, &freeSpace)) {
        if (totalSize + kSdSpaceSafetyMargin > freeSpace) {
            outcome.errorMessage = "Nicht genügend freier Speicherplatz auf der SD-Karte für ExeFS (" +
                                   storage::formatByteSize(totalSize) + " benötigt, " +
                                   storage::formatByteSize(freeSpace) + " frei).";
            return outcome;
        }
    }

    if (!storage::SdStorage::ensureDirectory(targetDir)) {
        outcome.errorMessage = "ExeFS-Zielordner konnte nicht erstellt werden: " + targetDir;
        return outcome;
    }

    void* ioBuf = std::malloc(kChunkSize);
    if (!ioBuf) {
        outcome.errorMessage = "Nicht genügend Arbeitsspeicher für ExeFS-Puffer.";
        return outcome;
    }
    ON_SCOPE_EXIT { std::free(ioBuf); };

    for (u32 i = 0; i < entryCount; ++i) {
        if (cb.isCancelled && cb.isCancelled()) {
            outcome.cancelled = true;
            return outcome;
        }

        const PartitionFileSystemEntry* entry = pfsGetEntryByIndex(pfsCtx, i);
        const char* rawName = entry ? pfsGetEntryName(pfsCtx, entry) : nullptr;
        if (!entry || !rawName || rawName[0] == '\0') {
            outcome.errorMessage = "Fehlerhafter ExeFS-Dateieintrag (#" + std::to_string(i) + ").";
            return outcome;
        }

        std::string safeName = storage::sanitizeSegment(rawName, 120);
        if (!storage::isSafeRelativePath(safeName)) {
            outcome.errorMessage = "Ungültiger Dateiname in ExeFS: " + std::string(rawName);
            return outcome;
        }

        if (cb.onFileStart) cb.onFileStart(safeName);

        std::string outFilePath = storage::joinPath(targetDir, safeName);
        if (outFilePath.size() >= FS_MAX_PATH) {
            outcome.errorMessage = "Zielpfad zu lang für SD-Karte: " + safeName;
            return outcome;
        }

        storage::SdStorage::ensureParentDirectory(outFilePath);

        if (entry->size > FAT32_FILESIZE_LIMIT) {
            if (!utilsCreateConcatenationFile(outFilePath.c_str())) {
                outcome.errorMessage = "Concatenation-Datei für >4 GiB ExeFS-Datei fehlgeschlagen: " + safeName;
                return outcome;
            }
        }

        FILE* fp = std::fopen(outFilePath.c_str(), "wb");
        if (!fp) {
            outcome.errorMessage = "Konnte ExeFS-Datei nicht öffnen: " + safeName + " (errno=" + std::to_string(errno) + ").";
            return outcome;
        }

        std::setvbuf(fp, nullptr, _IONBF, 0);
        if (entry->size > 0) {
            ftruncate(fileno(fp), static_cast<off_t>(entry->size));
        }

        u64 offset = 0;
        bool writeOk = true;
        while (offset < entry->size) {
            if (cb.isCancelled && cb.isCancelled()) {
                std::fclose(fp);
                outcome.cancelled = true;
                return outcome;
            }

            size_t toRead = static_cast<size_t>(std::min<u64>(kChunkSize, entry->size - offset));
            if (!pfsReadEntryData(pfsCtx, entry, ioBuf, toRead, offset)) {
                outcome.errorMessage = "Lesefehler bei ExeFS-Datei: " + safeName;
                writeOk = false;
                break;
            }

            size_t written = std::fwrite(ioBuf, 1, toRead, fp);
            if (written != toRead || std::ferror(fp)) {
                outcome.errorMessage = "Schreibfehler bei ExeFS-Datei: " + safeName + " (errno=" + std::to_string(errno) + ").";
                writeOk = false;
                break;
            }

            offset += toRead;
            outcome.bytesWritten += toRead;
            if (cb.onBytesWritten) cb.onBytesWritten(toRead);
        }

        int closeRc = std::fclose(fp);
        if (!writeOk) {
            return outcome;
        }
        if (closeRc != 0) {
            outcome.errorMessage = "Fehler beim Schließen der ExeFS-Datei: " + safeName;
            return outcome;
        }

        ++outcome.filesWritten;
    }

    storage::SdStorage::commitFileSystem();

    // Final integrity check: verify exact file count and byte count
    if (outcome.filesWritten != entryCount || outcome.bytesWritten != totalSize) {
        outcome.errorMessage = "ExeFS-Verifikation fehlgeschlagen (geschrieben: " +
                               std::to_string(outcome.filesWritten) + "/" + std::to_string(entryCount) +
                               " Dateien, " + std::to_string(outcome.bytesWritten) + "/" +
                               std::to_string(totalSize) + " Bytes).";
        return outcome;
    }

    outcome.succeeded = true;
    return outcome;
}

} // namespace nxextract::dump
