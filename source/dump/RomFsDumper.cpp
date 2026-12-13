/*
 * RomFsDumper.cpp
 *
 * Copyright (c) 2026, zKinqJustin.
 * Licensed under GPL-3.0 (see LICENSE).
 */

#include "dump/RomFsDumper.hpp"
#include "dump/AsyncSdWriter.hpp"
#include "storage/PathUtils.hpp"
#include "storage/SdStorage.hpp"

#include <core/nxdt_utils.h>

#include <algorithm>
#include <vector>

namespace nxextract::dump {

namespace {
constexpr uint64_t kSdSpaceSafetyMargin = 16ULL * 1024ULL * 1024ULL; // 16 MiB

struct RomFsEntryRef {
    u64 tableOffset;
    u64 dataOffset;
};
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

    // Collect all file entries and sort by physical data offset so NCA reads are 100% sequential
    std::vector<RomFsEntryRef> entries;
    {
        u64 offset = 0;
        while (offset < romfsCtx->file_table_size) {
            const RomFileSystemFileEntry* fe = romfsGetFileEntryByOffset(romfsCtx, offset);
            if (!fe) {
                outcome.errorMessage = "Fehlerhafte RomFS-Dateitabelle.";
                return outcome;
            }
            entries.push_back({offset, fe->offset});
            offset += ALIGN_UP(sizeof(RomFileSystemFileEntry) + fe->name_length, ROMFS_TABLE_ENTRY_ALIGNMENT);
        }
    }

    const uint64_t expectedFileCount = entries.size();
    if (expectedFileCount == 0) {
        outcome.errorMessage = "RomFS enthält keine Dateien.";
        return outcome;
    }

    std::sort(entries.begin(), entries.end(), [](const RomFsEntryRef& a, const RomFsEntryRef& b) {
        if (a.dataOffset != b.dataOffset) return a.dataOffset < b.dataOffset;
        return a.tableOffset < b.tableOffset;
    });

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

    AsyncSdWriter writer;
    std::string writerErr;
    if (!writer.start(&writerErr)) {
        outcome.errorMessage = writerErr.empty() ? "SD-Writer konnte nicht gestartet werden." : writerErr;
        return outcome;
    }

    const size_t chunkSize = writer.chunkSize();
    char relPathBuf[FS_MAX_PATH] = {0};

    for (const RomFsEntryRef& ref : entries) {
        if (cb.isCancelled && cb.isCancelled()) {
            writer.abort();
            outcome.cancelled = true;
            return outcome;
        }
        if (writer.hasError()) {
            writer.abort();
            outcome.errorMessage = writer.errorMessage();
            return outcome;
        }

        const RomFileSystemFileEntry* fileEntry = romfsGetFileEntryByOffset(romfsCtx, ref.tableOffset);
        if (!fileEntry) {
            writer.abort();
            outcome.errorMessage = "RomFS-Dateieintrag konnte nicht gelesen werden.";
            return outcome;
        }

        relPathBuf[0] = '\0';
        if (!romfsGeneratePathFromFileEntry(romfsCtx, fileEntry, relPathBuf, sizeof(relPathBuf),
                                            RomFileSystemPathIllegalCharReplaceType_IllegalFsChars)) {
            writer.abort();
            outcome.errorMessage = "RomFS-Dateipfad konnte nicht aufgelöst werden.";
            return outcome;
        }

        const char* relStr = (relPathBuf[0] == '/') ? (relPathBuf + 1) : relPathBuf;
        std::string relPath(relStr);

        if (!storage::isSafeRelativePath(relPath)) {
            writer.abort();
            outcome.errorMessage = "Ungültiger oder unsicherer Pfad im RomFS: " + relPath;
            return outcome;
        }

        if (cb.onFileStart) cb.onFileStart(relPath);

        std::string fullOutPath = storage::joinPath(targetDir, relPath);
        if (fullOutPath.size() >= FS_MAX_PATH) {
            writer.abort();
            outcome.errorMessage = "RomFS-Ausgabepfad überschreitet das SD-Limit: " + relPath;
            return outcome;
        }

        const u64 fileSize = fileEntry->size;

        if (fileSize == 0) {
            if (!writer.enqueueWholeFile(std::move(fullOutPath), -1, 0)) {
                writer.abort();
                outcome.errorMessage = writer.errorMessage();
                return outcome;
            }
        } else if (fileSize <= chunkSize) {
            int slot = writer.acquireSlot();
            if (slot < 0) {
                writer.abort();
                outcome.errorMessage = writer.hasError() ? writer.errorMessage() : "SD-Writer wurde unterbrochen.";
                return outcome;
            }

            if (cb.isCancelled && cb.isCancelled()) {
                writer.releaseSlot(slot);
                writer.abort();
                outcome.cancelled = true;
                return outcome;
            }

            if (!romfsReadFileEntryData(romfsCtx, fileEntry, writer.slotData(slot), fileSize, 0)) {
                writer.releaseSlot(slot);
                writer.abort();
                outcome.errorMessage = "Lesefehler bei RomFS-Datei: " + relPath;
                return outcome;
            }

            if (!writer.enqueueWholeFile(std::move(fullOutPath), slot, static_cast<size_t>(fileSize))) {
                writer.abort();
                outcome.errorMessage = writer.errorMessage();
                return outcome;
            }

            outcome.bytesWritten += fileSize;
            if (cb.onBytesWritten) cb.onBytesWritten(fileSize);
        } else {
            if (!writer.enqueueBeginFile(std::move(fullOutPath), fileSize)) {
                writer.abort();
                outcome.errorMessage = writer.errorMessage();
                return outcome;
            }

            u64 fileOffset = 0;
            while (fileOffset < fileSize) {
                if (cb.isCancelled && cb.isCancelled()) {
                    writer.abort();
                    outcome.cancelled = true;
                    return outcome;
                }

                int slot = writer.acquireSlot();
                if (slot < 0) {
                    writer.abort();
                    outcome.errorMessage = writer.hasError() ? writer.errorMessage() : "SD-Writer wurde unterbrochen.";
                    return outcome;
                }

                if (cb.isCancelled && cb.isCancelled()) {
                    writer.releaseSlot(slot);
                    writer.abort();
                    outcome.cancelled = true;
                    return outcome;
                }

                size_t toRead = static_cast<size_t>(std::min<u64>(chunkSize, fileSize - fileOffset));
                if (!romfsReadFileEntryData(romfsCtx, fileEntry, writer.slotData(slot), toRead, fileOffset)) {
                    writer.releaseSlot(slot);
                    writer.abort();
                    outcome.errorMessage = "Lesefehler bei RomFS-Datei: " + relPath;
                    return outcome;
                }

                if (!writer.enqueueWriteChunk(slot, fileOffset, toRead)) {
                    writer.abort();
                    outcome.errorMessage = writer.errorMessage();
                    return outcome;
                }

                fileOffset += toRead;
                outcome.bytesWritten += toRead;
                if (cb.onBytesWritten) cb.onBytesWritten(toRead);
            }

            if (!writer.enqueueEndFile()) {
                writer.abort();
                outcome.errorMessage = writer.errorMessage();
                return outcome;
            }
        }

        ++outcome.filesWritten;
    }

    if (!writer.finish(&writerErr)) {
        outcome.errorMessage = writerErr.empty() ? "SD-Schreibvorgang fehlgeschlagen." : writerErr;
        return outcome;
    }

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
