/*
 * RomFsDumper.cpp
 *
 * Copyright (c) 2026, zKinqJustin.
 * Licensed under GPL-3.0 (see LICENSE).
 */

#include "dump/RomFsDumper.hpp"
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
constexpr uint32_t kCommitEveryNFiles = 32;
} // namespace

AreaExtractionOutcome RomFsDumper::extract(RomFileSystemContext* romfsCtx,
                                           const std::string& targetDir,
                                           const StreamProgressCallbacks& cb) {
    AreaExtractionOutcome outcome;

    if (!romfsCtx || !romfsIsValidContext(romfsCtx)) {
        outcome.errorMessage = "Ungültiger RomFS-Kontext.";
        return outcome;
    }

    u64 totalSize = 0;
    if (!romfsGetTotalDataSize(romfsCtx, false, &totalSize)) {
        outcome.errorMessage = "RomFS-Gesamtgröße konnte nicht berechnet werden.";
        return outcome;
    }
    outcome.expectedBytes = totalSize;

    // Count expected files in file table
    uint64_t expectedFileCount = 0;
    {
        u64 offset = 0;
        while (offset < romfsCtx->file_table_size) {
            const RomFileSystemFileEntry* fe = romfsGetFileEntryByOffset(romfsCtx, offset);
            if (!fe) {
                outcome.errorMessage = "Fehlerhafte RomFS-Dateitabelle.";
                return outcome;
            }
            ++expectedFileCount;
            offset += ALIGN_UP(sizeof(RomFileSystemFileEntry) + fe->name_length, ROMFS_TABLE_ENTRY_ALIGNMENT);
        }
    }

    if (expectedFileCount == 0) {
        outcome.errorMessage = "RomFS enthält keine Dateien.";
        return outcome;
    }

    // Check SD free space before writing
    uint64_t freeSpace = 0;
    if (storage::SdStorage::getFreeSpace(nullptr, &freeSpace)) {
        if (totalSize + kSdSpaceSafetyMargin > freeSpace) {
            outcome.errorMessage = "Nicht genügend freier Speicherplatz auf der SD-Karte für RomFS (" +
                                   storage::formatByteSize(totalSize) + " benötigt, " +
                                   storage::formatByteSize(freeSpace) + " frei).";
            return outcome;
        }
    }

    if (!storage::SdStorage::ensureDirectory(targetDir)) {
        outcome.errorMessage = "RomFS-Zielordner konnte nicht erstellt werden: " + targetDir;
        return outcome;
    }

    void* ioBuf = std::malloc(kChunkSize);
    if (!ioBuf) {
        outcome.errorMessage = "Nicht genügend Arbeitsspeicher für RomFS-Puffer.";
        return outcome;
    }
    ON_SCOPE_EXIT { std::free(ioBuf); };

    char relPathBuf[FS_MAX_PATH] = {0};
    u64 curEntryOffset = 0;
    uint32_t filesSinceCommit = 0;

    while (curEntryOffset < romfsCtx->file_table_size) {
        if (cb.isCancelled && cb.isCancelled()) {
            outcome.cancelled = true;
            return outcome;
        }

        const RomFileSystemFileEntry* fileEntry = romfsGetFileEntryByOffset(romfsCtx, curEntryOffset);
        if (!fileEntry) {
            outcome.errorMessage = "RomFS-Dateieintrag konnte nicht gelesen werden.";
            return outcome;
        }

        relPathBuf[0] = '\0';
        if (!romfsGeneratePathFromFileEntry(romfsCtx, fileEntry, relPathBuf, sizeof(relPathBuf),
                                            RomFileSystemPathIllegalCharReplaceType_IllegalFsChars)) {
            outcome.errorMessage = "RomFS-Dateipfad konnte nicht aufgelöst werden.";
            return outcome;
        }

        // romfsGeneratePathFromFileEntry always starts with '/'
        const char* relStr = (relPathBuf[0] == '/') ? (relPathBuf + 1) : relPathBuf;
        std::string relPath(relStr);

        if (!storage::isSafeRelativePath(relPath)) {
            outcome.errorMessage = "Ungültiger oder unsicherer Pfad im RomFS: " + relPath;
            return outcome;
        }

        if (cb.onFileStart) cb.onFileStart(relPath);

        std::string fullOutPath = storage::joinPath(targetDir, relPath);
        if (fullOutPath.size() >= FS_MAX_PATH) {
            outcome.errorMessage = "RomFS-Ausgabepfad überschreitet das SD-Limit: " + relPath;
            return outcome;
        }

        storage::SdStorage::ensureParentDirectory(fullOutPath);

        if (fileEntry->size > FAT32_FILESIZE_LIMIT) {
            if (!utilsCreateConcatenationFile(fullOutPath.c_str())) {
                outcome.errorMessage = "Concatenation-Datei für >4 GiB RomFS-Datei fehlgeschlagen: " + relPath;
                return outcome;
            }
        }

        FILE* fp = std::fopen(fullOutPath.c_str(), "wb");
        if (!fp) {
            outcome.errorMessage = "Konnte RomFS-Datei nicht öffnen: " + relPath + " (errno=" + std::to_string(errno) + ").";
            return outcome;
        }

        std::setvbuf(fp, nullptr, _IONBF, 0);
        if (fileEntry->size > 0) {
            ftruncate(fileno(fp), static_cast<off_t>(fileEntry->size));
        }

        u64 fileOffset = 0;
        bool writeOk = true;
        while (fileOffset < fileEntry->size) {
            if (cb.isCancelled && cb.isCancelled()) {
                std::fclose(fp);
                outcome.cancelled = true;
                return outcome;
            }

            size_t toRead = static_cast<size_t>(std::min<u64>(kChunkSize, fileEntry->size - fileOffset));
            if (!romfsReadFileEntryData(romfsCtx, fileEntry, ioBuf, toRead, fileOffset)) {
                outcome.errorMessage = "Lesefehler bei RomFS-Datei: " + relPath;
                writeOk = false;
                break;
            }

            size_t written = std::fwrite(ioBuf, 1, toRead, fp);
            if (written != toRead || std::ferror(fp)) {
                outcome.errorMessage = "Schreibfehler bei RomFS-Datei: " + relPath + " (errno=" + std::to_string(errno) + ").";
                writeOk = false;
                break;
            }

            fileOffset += toRead;
            outcome.bytesWritten += toRead;
            if (cb.onBytesWritten) cb.onBytesWritten(toRead);
        }

        int closeRc = std::fclose(fp);
        if (!writeOk) {
            return outcome;
        }
        if (closeRc != 0) {
            outcome.errorMessage = "Fehler beim Schließen der RomFS-Datei: " + relPath;
            return outcome;
        }

        ++outcome.filesWritten;
        ++filesSinceCommit;
        if (filesSinceCommit >= kCommitEveryNFiles) {
            storage::SdStorage::commitFileSystem();
            filesSinceCommit = 0;
        }

        curEntryOffset += ALIGN_UP(sizeof(RomFileSystemFileEntry) + fileEntry->name_length, ROMFS_TABLE_ENTRY_ALIGNMENT);
    }

    storage::SdStorage::commitFileSystem();

    if (outcome.filesWritten != expectedFileCount || outcome.bytesWritten != totalSize) {
        outcome.errorMessage = "RomFS-Verifikation fehlgeschlagen (geschrieben: " +
                               std::to_string(outcome.filesWritten) + "/" + std::to_string(expectedFileCount) +
                               " Dateien, " + std::to_string(outcome.bytesWritten) + "/" +
                               std::to_string(totalSize) + " Bytes).";
        return outcome;
    }

    outcome.succeeded = true;
    return outcome;
}

} // namespace nxextract::dump
