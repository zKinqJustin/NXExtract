/*
 * ExeFsDumper.cpp
 *
 * Copyright (c) 2026, zKinqJustin.
 * Licensed under GPL-3.0 (see LICENSE).
 */

#include "dump/ExeFsDumper.hpp"
#include "dump/AsyncSdWriter.hpp"
#include "storage/PathUtils.hpp"
#include "storage/SdStorage.hpp"

#include <core/nxdt_utils.h>

#include <algorithm>

namespace nxextract::dump {

namespace {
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

    AsyncSdWriter writer;
    std::string writerErr;
    if (!writer.start(&writerErr)) {
        outcome.errorMessage = writerErr.empty() ? "SD-Writer konnte nicht gestartet werden." : writerErr;
        return outcome;
    }

    const size_t chunkSize = writer.chunkSize();

    for (u32 i = 0; i < entryCount; ++i) {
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

        const PartitionFileSystemEntry* entry = pfsGetEntryByIndex(pfsCtx, i);
        const char* rawName = entry ? pfsGetEntryName(pfsCtx, entry) : nullptr;
        if (!entry || !rawName || rawName[0] == '\0') {
            writer.abort();
            outcome.errorMessage = "Fehlerhafter ExeFS-Dateieintrag (#" + std::to_string(i) + ").";
            return outcome;
        }

        std::string safeName = storage::sanitizeSegment(rawName, 120);
        if (!storage::isSafeRelativePath(safeName)) {
            writer.abort();
            outcome.errorMessage = "Ungültiger Dateiname in ExeFS: " + std::string(rawName);
            return outcome;
        }

        if (cb.onFileStart) cb.onFileStart(safeName);

        std::string outFilePath = storage::joinPath(targetDir, safeName);
        if (outFilePath.size() >= FS_MAX_PATH) {
            writer.abort();
            outcome.errorMessage = "Zielpfad zu lang für SD-Karte: " + safeName;
            return outcome;
        }

        const u64 fileSize = entry->size;

        if (fileSize == 0) {
            if (!writer.enqueueWholeFile(std::move(outFilePath), -1, 0)) {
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

            if (!pfsReadEntryData(pfsCtx, entry, writer.slotData(slot), fileSize, 0)) {
                writer.releaseSlot(slot);
                writer.abort();
                outcome.errorMessage = "Lesefehler bei ExeFS-Datei: " + safeName;
                return outcome;
            }

            if (!writer.enqueueWholeFile(std::move(outFilePath), slot, static_cast<size_t>(fileSize))) {
                writer.abort();
                outcome.errorMessage = writer.errorMessage();
                return outcome;
            }

            outcome.bytesWritten += fileSize;
            if (cb.onBytesWritten) cb.onBytesWritten(fileSize);
        } else {
            if (!writer.enqueueBeginFile(std::move(outFilePath), fileSize)) {
                writer.abort();
                outcome.errorMessage = writer.errorMessage();
                return outcome;
            }

            u64 offset = 0;
            while (offset < fileSize) {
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

                size_t toRead = static_cast<size_t>(std::min<u64>(chunkSize, fileSize - offset));
                if (!pfsReadEntryData(pfsCtx, entry, writer.slotData(slot), toRead, offset)) {
                    writer.releaseSlot(slot);
                    writer.abort();
                    outcome.errorMessage = "Lesefehler bei ExeFS-Datei: " + safeName;
                    return outcome;
                }

                if (!writer.enqueueWriteChunk(slot, offset, toRead)) {
                    writer.abort();
                    outcome.errorMessage = writer.errorMessage();
                    return outcome;
                }

                offset += toRead;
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
