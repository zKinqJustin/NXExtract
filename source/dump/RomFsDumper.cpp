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
#include <cstdlib>
#include <cstring>
#include <vector>

namespace nxextract::dump {

namespace {
constexpr uint64_t kSdSpaceSafetyMargin     = 16ULL * 1024ULL * 1024ULL; // 16 MiB
constexpr size_t   kReadAheadTitleOverride  = 0x800000;                  // 8 MiB sequential read-ahead
constexpr size_t   kReadAheadApplet         = 0x200000;                  // 2 MiB in Applet Mode
constexpr size_t   kSmallFileCacheThreshold = 0x200000;                  // Serve files <= 2 MiB via read-ahead cache

struct RomFsEntryRef {
    u64 tableOffset;
    u64 dataOffset;
};

/// Sequential 8 MiB read-ahead cache over the RomFS data stream.
/// Collapses thousands of small per-file NCA reads + AES-CTR setups into large
/// 4 KiB-aligned 8 MiB bursts (minimizing half-duplex SD read/write bus switches).
class RomFsReadAheadCache {
  public:
    RomFsReadAheadCache(RomFileSystemContext* ctx, size_t capacity)
        : m_ctx(ctx), m_capacity(capacity) {
        if (m_capacity > 0) {
            m_buf = static_cast<uint8_t*>(std::malloc(m_capacity));
            if (!m_buf) m_capacity = 0;
        }
    }

    ~RomFsReadAheadCache() {
        if (m_buf) std::free(m_buf);
    }

    RomFsReadAheadCache(const RomFsReadAheadCache&) = delete;
    RomFsReadAheadCache& operator=(const RomFsReadAheadCache&) = delete;

    bool readFile(const RomFileSystemFileEntry* fe, void* dst, size_t size) {
        if (!m_buf || size > kSmallFileCacheThreshold || size > m_capacity) {
            return romfsReadFileEntryData(m_ctx, fe, dst, size, 0);
        }

        const u64 absStart = m_ctx->body_offset + fe->offset;
        const u64 absEnd = absStart + size;
        if (absEnd > m_ctx->size) return false;

        // Fast path: fully cached in RAM
        if (m_validLen > 0 && absStart >= m_windowStart && absEnd <= m_windowStart + m_validLen) {
            std::memcpy(dst, m_buf + (absStart - m_windowStart), size);
            return true;
        }

        // Refill 8 MiB aligned window starting at/before absStart
        u64 alignedStart = ALIGN_DOWN(absStart, 0x1000ULL);
        if (alignedStart < m_ctx->body_offset) alignedStart = ALIGN_DOWN(absStart, 16ULL);
        u64 availFromStart = m_ctx->size - alignedStart;
        u64 toFetch = std::min<u64>(m_capacity, availFromStart);

        // If alignment shifted start so far back that absEnd doesn't fit, start directly at aligned-16 absStart
        if (alignedStart + toFetch < absEnd) {
            alignedStart = ALIGN_DOWN(absStart, 16ULL);
            availFromStart = m_ctx->size - alignedStart;
            toFetch = std::min<u64>(m_capacity, availFromStart);
        }

        // Keep read size 16-byte aligned when not hitting EOF so NCA hits zero-copy AES-CTR fast path
        if (alignedStart + toFetch < m_ctx->size) {
            u64 alignedLen = ALIGN_DOWN(toFetch, 16ULL);
            if (alignedStart + alignedLen >= absEnd) {
                toFetch = alignedLen;
            }
        }

        if (!romfsReadFileSystemData(m_ctx, m_buf, toFetch, alignedStart)) {
            m_validLen = 0;
            return romfsReadFileEntryData(m_ctx, fe, dst, size, 0);
        }

        m_windowStart = alignedStart;
        m_validLen = static_cast<size_t>(toFetch);
        std::memcpy(dst, m_buf + (absStart - m_windowStart), size);
        return true;
    }

  private:
    RomFileSystemContext* m_ctx = nullptr;
    uint8_t* m_buf = nullptr;
    size_t m_capacity = 0;
    u64 m_windowStart = 0;
    size_t m_validLen = 0;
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

    // Collect all file entries and sort by physical data offset for 100% sequential NCA reads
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

    const size_t maxChunk = writer.maxChunkSize();
    const size_t readAheadCap = utilsIsAppletMode() ? kReadAheadApplet : kReadAheadTitleOverride;
    RomFsReadAheadCache readCache(romfsCtx, readAheadCap);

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
            if (!writer.enqueueWholeFile(std::move(fullOutPath), BufferSpan{}, 0)) {
                writer.abort();
                outcome.errorMessage = writer.errorMessage();
                return outcome;
            }
        } else if (fileSize <= maxChunk) {
            BufferSpan span = writer.reserve(static_cast<size_t>(fileSize));
            if (!span.valid()) {
                writer.abort();
                outcome.errorMessage = writer.hasError() ? writer.errorMessage() : "SD-Writer wurde unterbrochen.";
                return outcome;
            }

            if (cb.isCancelled && cb.isCancelled()) {
                writer.abort();
                outcome.cancelled = true;
                return outcome;
            }

            bool readOk = (fileSize <= kSmallFileCacheThreshold)
                ? readCache.readFile(fileEntry, span.data, static_cast<size_t>(fileSize))
                : romfsReadFileEntryData(romfsCtx, fileEntry, span.data, fileSize, 0);

            if (!readOk) {
                writer.abort();
                outcome.errorMessage = "Lesefehler bei RomFS-Datei: " + relPath;
                return outcome;
            }

            if (!writer.enqueueWholeFile(std::move(fullOutPath), span, static_cast<size_t>(fileSize))) {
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

                size_t toRead = static_cast<size_t>(std::min<u64>(maxChunk, fileSize - fileOffset));
                BufferSpan span = writer.reserve(toRead);
                if (!span.valid()) {
                    writer.abort();
                    outcome.errorMessage = writer.hasError() ? writer.errorMessage() : "SD-Writer wurde unterbrochen.";
                    return outcome;
                }

                if (cb.isCancelled && cb.isCancelled()) {
                    writer.abort();
                    outcome.cancelled = true;
                    return outcome;
                }

                if (!romfsReadFileEntryData(romfsCtx, fileEntry, span.data, toRead, fileOffset)) {
                    writer.abort();
                    outcome.errorMessage = "Lesefehler bei RomFS-Datei: " + relPath;
                    return outcome;
                }

                if (!writer.enqueueWriteChunk(span, fileOffset, toRead)) {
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
