/*
 * AsyncSdWriter.cpp
 *
 * Copyright (c) 2026, zKinqJustin.
 * Licensed under GPL-3.0 (see LICENSE).
 */

#include "dump/AsyncSdWriter.hpp"

#include <cstdio>
#include <cstdlib>
#include <cstring>

namespace nxextract::dump {

namespace {
constexpr size_t kTitleOverrideRingSize  = 0x4000000; // 64 MiB contiguous ring
constexpr size_t kTitleOverrideMaxChunk  = 0x800000;  // 8 MiB streaming chunk
constexpr size_t kAppletRingSize         = 0x800000;  // 8 MiB contiguous ring
constexpr size_t kAppletMaxChunk         = 0x200000;  // 2 MiB streaming chunk
constexpr size_t kFallbackRingSize       = 0x400000;  // 4 MiB fallback
constexpr size_t kFallbackMaxChunk       = 0x100000;  // 1 MiB fallback
constexpr size_t kSpanAlignment          = 64;
constexpr size_t kMaxPendingQueueOps     = 2048;      // Allows thousands of small files in flight
} // namespace

AsyncSdWriter::AsyncSdWriter() {
    mutexInit(&m_mutex);
    condvarInit(&m_queueCv);
    condvarInit(&m_spaceCv);
}

AsyncSdWriter::~AsyncSdWriter() {
    abort();
    if (m_ring) {
        std::free(m_ring);
        m_ring = nullptr;
    }
}

bool AsyncSdWriter::start(std::string* outError) {
    m_sdmcFs = utilsGetSdCardFileSystemObject();
    if (!m_sdmcFs) {
        if (outError) *outError = "SD-Karten-Dateisystem ist nicht verfügbar.";
        return false;
    }

    if (m_ring) {
        std::free(m_ring);
        m_ring = nullptr;
    }

    const bool applet = utilsIsAppletMode();
    auto tryAlloc = [&](size_t ringSize, size_t maxChunk) -> bool {
        void* p = std::malloc(ringSize);
        if (!p) return false;
        m_ring = static_cast<uint8_t*>(p);
        m_ringCapacity = ringSize;
        m_maxChunkSize = maxChunk;
        return true;
    };

    if (applet) {
        if (!tryAlloc(kAppletRingSize, kAppletMaxChunk) &&
            !tryAlloc(kFallbackRingSize, kFallbackMaxChunk)) {
            if (outError) *outError = "Nicht genügend Arbeitsspeicher für den SD-Schreibpuffer.";
            return false;
        }
    } else {
        if (!tryAlloc(kTitleOverrideRingSize, kTitleOverrideMaxChunk) &&
            !tryAlloc(0x2000000, 0x400000) &&
            !tryAlloc(kAppletRingSize, kAppletMaxChunk) &&
            !tryAlloc(kFallbackRingSize, kFallbackMaxChunk)) {
            if (outError) *outError = "Nicht genügend Arbeitsspeicher für den SD-Schreibpuffer.";
            return false;
        }
    }

    m_writePos = 0;
    m_readPos = 0;
    m_ringEnd = m_ringCapacity;
    m_usedBytes = 0;
    m_queue.clear();
    m_finishRequested = false;
    m_abortRequested.store(false);
    m_hasError.store(false);
    m_errorMessage.clear();
    m_createdDirs.clear();

    m_threadCreated = utilsCreateThread(&m_thread, &AsyncSdWriter::writerThreadEntry, this, -2);
    if (!m_threadCreated) {
        if (outError) *outError = "Asynchroner SD-Schreib-Thread konnte nicht gestartet werden.";
        return false;
    }

    return true;
}

bool AsyncSdWriter::tryReserveLocked(size_t allocSize, size_t* outOffset) {
    if (allocSize == 0 || allocSize > m_ringCapacity) return false;

    if (m_usedBytes == 0) {
        m_writePos = 0;
        m_readPos = 0;
        m_ringEnd = m_ringCapacity;
        *outOffset = 0;
        m_writePos = allocSize;
        m_usedBytes = allocSize;
        return true;
    }

    if (m_writePos >= m_readPos) {
        if (m_ringCapacity - m_writePos >= allocSize) {
            *outOffset = m_writePos;
            m_writePos += allocSize;
            m_usedBytes += allocSize;
            return true;
        }
        if (m_readPos >= allocSize) {
            m_ringEnd = m_writePos;
            *outOffset = 0;
            m_writePos = allocSize;
            m_usedBytes += allocSize;
            return true;
        }
        return false;
    }

    // Wrapped: valid data is [m_readPos, m_ringEnd) and [0, m_writePos)
    if (m_readPos - m_writePos >= allocSize) {
        *outOffset = m_writePos;
        m_writePos += allocSize;
        m_usedBytes += allocSize;
        return true;
    }

    return false;
}

void AsyncSdWriter::releaseLocked(size_t offset, size_t allocSize) {
    if (allocSize == 0) return;

    if (offset == 0 && m_readPos != 0) {
        m_readPos = 0;
        m_ringEnd = m_ringCapacity;
    }

    m_readPos = offset + allocSize;
    m_usedBytes = (m_usedBytes >= allocSize) ? (m_usedBytes - allocSize) : 0;

    if (m_usedBytes == 0) {
        m_readPos = 0;
        m_writePos = 0;
        m_ringEnd = m_ringCapacity;
    } else if (m_readPos >= m_ringEnd) {
        m_readPos = 0;
        m_ringEnd = m_ringCapacity;
    }

    condvarWakeOne(&m_spaceCv);
}

BufferSpan AsyncSdWriter::reserve(size_t byteSize) {
    BufferSpan span{};
    if (byteSize == 0 || !m_ring) return span;

    const size_t allocSize = ALIGN_UP(byteSize, kSpanAlignment);
    if (allocSize > m_ringCapacity) return span;

    mutexLock(&m_mutex);
    size_t offset = 0;
    while (!m_abortRequested.load() && !m_hasError.load() && !tryReserveLocked(allocSize, &offset)) {
        condvarWait(&m_spaceCv, &m_mutex);
    }

    if (!m_abortRequested.load() && !m_hasError.load()) {
        span.data = m_ring + offset;
        span.offset = offset;
        span.allocSize = allocSize;
    }
    mutexUnlock(&m_mutex);
    return span;
}

std::string AsyncSdWriter::toSdRelativePath(const std::string& fullPath) {
    static constexpr const char* kPrefix = DEVOPTAB_SDMC_DEVICE; // "sdmc:"
    static constexpr size_t kPrefixLen = 5;
    if (fullPath.size() >= kPrefixLen && fullPath.compare(0, kPrefixLen, kPrefix) == 0) {
        std::string rel = fullPath.substr(kPrefixLen);
        if (rel.empty() || rel[0] != '/') rel.insert(rel.begin(), '/');
        return rel;
    }
    if (!fullPath.empty() && fullPath[0] != '/') {
        return "/" + fullPath;
    }
    return fullPath;
}

bool AsyncSdWriter::enqueueOp(WriteOp op) {
    mutexLock(&m_mutex);
    while (m_queue.size() >= kMaxPendingQueueOps && !m_abortRequested.load() && !m_hasError.load()) {
        condvarWait(&m_spaceCv, &m_mutex);
    }

    if (m_abortRequested.load() || m_hasError.load()) {
        mutexUnlock(&m_mutex);
        return false;
    }

    m_queue.push_back(std::move(op));
    condvarWakeOne(&m_queueCv);
    mutexUnlock(&m_mutex);
    return true;
}

bool AsyncSdWriter::enqueueWholeFile(std::string fullSdPath, BufferSpan span, size_t dataSize) {
    WriteOp op;
    op.kind = OpKind::WholeFile;
    op.sdPath = toSdRelativePath(fullSdPath);
    op.ringOffset = span.offset;
    op.ringAllocSize = span.allocSize;
    op.offsetOrTotalSize = dataSize;
    op.dataSize = dataSize;
    return enqueueOp(std::move(op));
}

bool AsyncSdWriter::enqueueBeginFile(std::string fullSdPath, uint64_t totalSize) {
    WriteOp op;
    op.kind = OpKind::BeginFile;
    op.sdPath = toSdRelativePath(fullSdPath);
    op.offsetOrTotalSize = totalSize;
    return enqueueOp(std::move(op));
}

bool AsyncSdWriter::enqueueWriteChunk(BufferSpan span, uint64_t offset, size_t dataSize) {
    WriteOp op;
    op.kind = OpKind::WriteChunk;
    op.ringOffset = span.offset;
    op.ringAllocSize = span.allocSize;
    op.offsetOrTotalSize = offset;
    op.dataSize = dataSize;
    return enqueueOp(std::move(op));
}

bool AsyncSdWriter::enqueueEndFile() {
    WriteOp op;
    op.kind = OpKind::EndFile;
    return enqueueOp(std::move(op));
}

bool AsyncSdWriter::finish(std::string* outError) {
    if (m_threadCreated) {
        mutexLock(&m_mutex);
        m_finishRequested = true;
        condvarWakeAll(&m_queueCv);
        mutexUnlock(&m_mutex);

        utilsJoinThread(&m_thread);
        m_threadCreated = false;
    }

    if (m_hasError.load()) {
        if (outError) *outError = errorMessage();
        return false;
    }

    utilsCommitSdCardFileSystemChanges();
    return true;
}

void AsyncSdWriter::abort() {
    if (m_threadCreated) {
        m_abortRequested.store(true);
        mutexLock(&m_mutex);
        condvarWakeAll(&m_queueCv);
        condvarWakeAll(&m_spaceCv);
        mutexUnlock(&m_mutex);

        utilsJoinThread(&m_thread);
        m_threadCreated = false;
    }

    mutexLock(&m_mutex);
    m_queue.clear();
    m_writePos = 0;
    m_readPos = 0;
    m_ringEnd = m_ringCapacity;
    m_usedBytes = 0;
    mutexUnlock(&m_mutex);
}

std::string AsyncSdWriter::errorMessage() const {
    mutexLock(&m_mutex);
    std::string copy = m_errorMessage;
    mutexUnlock(&m_mutex);
    return copy;
}

void AsyncSdWriter::fail(const std::string& msg) {
    LOG_MSG_ERROR("AsyncSdWriter error: %s", msg.c_str());
    mutexLock(&m_mutex);
    if (m_errorMessage.empty()) {
        m_errorMessage = msg;
    }
    m_hasError.store(true);
    condvarWakeAll(&m_spaceCv);
    mutexUnlock(&m_mutex);
}

bool AsyncSdWriter::ensureParentDirCached(const std::string& sdFilePath) {
    size_t slash = sdFilePath.find_last_of('/');
    if (slash == std::string::npos || slash == 0) return true;

    std::string parent = sdFilePath.substr(0, slash);
    if (m_createdDirs.find(parent) != m_createdDirs.end()) {
        return true;
    }

    // Copy into full FS_MAX_PATH buffer because libnx fsFs* IPC reads FS_MAX_PATH bytes.
    char fsPath[FS_MAX_PATH];
    size_t pos = 1;
    while (pos <= parent.size()) {
        size_t next = parent.find('/', pos);
        std::string sub = (next == std::string::npos) ? parent : parent.substr(0, next);
        if (!sub.empty() && m_createdDirs.find(sub) == m_createdDirs.end()) {
            if (sub.size() < FS_MAX_PATH) {
                std::memset(fsPath, 0, sizeof(fsPath));
                std::memcpy(fsPath, sub.data(), sub.size());
                fsFsCreateDirectory(m_sdmcFs, fsPath);
            }
            m_createdDirs.insert(sub);
        }
        if (next == std::string::npos) break;
        pos = next + 1;
    }

    return true;
}

bool AsyncSdWriter::createAndOpenFile(const std::string& sdPath, uint64_t totalSize, FsFile* outFile, bool* outOpened) {
    *outOpened = false;
    std::memset(outFile, 0, sizeof(FsFile));

    if (sdPath.size() >= FS_MAX_PATH) {
        fail("SD-Pfad überschreitet das Limit: " + sdPath);
        return false;
    }

    ensureParentDirCached(sdPath);

    char fsPath[FS_MAX_PATH];
    std::memset(fsPath, 0, sizeof(fsPath));
    std::memcpy(fsPath, sdPath.data(), sdPath.size());

    const bool isBigFile = (totalSize > FAT32_FILESIZE_LIMIT);
    const s64 createSize = isBigFile ? 0 : static_cast<s64>(totalSize);
    const u32 createFlags = isBigFile ? FsCreateOption_BigFile : 0;

    Result rc = fsFsCreateFile(m_sdmcFs, fsPath, createSize, createFlags);
    if (R_FAILED(rc)) {
        fsFsDeleteFile(m_sdmcFs, fsPath);
        fsFsDeleteDirectoryRecursively(m_sdmcFs, fsPath);
        rc = fsFsCreateFile(m_sdmcFs, fsPath, createSize, createFlags);
        if (R_FAILED(rc)) {
            char hexBuf[32];
            std::snprintf(hexBuf, sizeof(hexBuf), "0x%X", rc);
            fail("Datei konnte nicht auf SD erstellt werden: " + sdPath + " (" + hexBuf + ")");
            return false;
        }
    }

    if (totalSize == 0) {
        return true;
    }

    u32 openMode = FsOpenMode_Write | (isBigFile ? FsOpenMode_Append : 0);
    rc = fsFsOpenFile(m_sdmcFs, fsPath, openMode, outFile);
    if (R_FAILED(rc)) {
        char hexBuf[32];
        std::snprintf(hexBuf, sizeof(hexBuf), "0x%X", rc);
        fail("Datei konnte nicht zum Schreiben geöffnet werden: " + sdPath + " (" + hexBuf + ")");
        return false;
    }

    *outOpened = true;
    return true;
}

void AsyncSdWriter::writerThreadEntry(void* arg) {
    auto* self = static_cast<AsyncSdWriter*>(arg);
    if (self) self->runWriter();
    threadExit();
}

void AsyncSdWriter::runWriter() {
    FsFile activeFile{};
    bool hasActiveFile = false;

    auto closeActive = [&]() {
        if (hasActiveFile) {
            fsFileClose(&activeFile);
            std::memset(&activeFile, 0, sizeof(FsFile));
            hasActiveFile = false;
        }
    };

    while (true) {
        WriteOp op;
        bool gotOp = false;

        mutexLock(&m_mutex);
        while (m_queue.empty() && !m_finishRequested && !m_abortRequested.load() && !m_hasError.load()) {
            condvarWait(&m_queueCv, &m_mutex);
        }

        if (m_abortRequested.load() || m_hasError.load()) {
            mutexUnlock(&m_mutex);
            break;
        }

        if (!m_queue.empty()) {
            op = std::move(m_queue.front());
            m_queue.pop_front();
            gotOp = true;
            if (m_queue.size() < kMaxPendingQueueOps) {
                condvarWakeOne(&m_spaceCv);
            }
        } else if (m_finishRequested) {
            mutexUnlock(&m_mutex);
            break;
        }
        mutexUnlock(&m_mutex);

        if (!gotOp) continue;

        switch (op.kind) {
            case OpKind::WholeFile: {
                closeActive();
                FsFile file{};
                bool opened = false;
                bool ok = createAndOpenFile(op.sdPath, op.offsetOrTotalSize, &file, &opened);
                if (ok && opened && op.dataSize > 0 && op.ringAllocSize > 0) {
                    Result rc = fsFileWrite(&file, 0, m_ring + op.ringOffset, op.dataSize, FsWriteOption_None);
                    if (R_FAILED(rc)) {
                        char hexBuf[32];
                        std::snprintf(hexBuf, sizeof(hexBuf), "0x%X", rc);
                        fail("SD-Schreibfehler bei " + op.sdPath + " (" + hexBuf + ")");
                    }
                }
                if (opened) {
                    fsFileClose(&file);
                }
                if (op.ringAllocSize > 0) {
                    mutexLock(&m_mutex);
                    releaseLocked(op.ringOffset, op.ringAllocSize);
                    mutexUnlock(&m_mutex);
                }
                break;
            }

            case OpKind::BeginFile: {
                closeActive();
                createAndOpenFile(op.sdPath, op.offsetOrTotalSize, &activeFile, &hasActiveFile);
                break;
            }

            case OpKind::WriteChunk: {
                if (hasActiveFile && op.dataSize > 0 && op.ringAllocSize > 0) {
                    Result rc = fsFileWrite(&activeFile, static_cast<s64>(op.offsetOrTotalSize),
                                            m_ring + op.ringOffset, op.dataSize, FsWriteOption_None);
                    if (R_FAILED(rc)) {
                        char hexBuf[32];
                        std::snprintf(hexBuf, sizeof(hexBuf), "0x%X", rc);
                        fail("SD-Schreibfehler beim Streaming (" + std::string(hexBuf) + ")");
                    }
                }
                if (op.ringAllocSize > 0) {
                    mutexLock(&m_mutex);
                    releaseLocked(op.ringOffset, op.ringAllocSize);
                    mutexUnlock(&m_mutex);
                }
                break;
            }

            case OpKind::EndFile: {
                closeActive();
                break;
            }
        }
    }

    closeActive();
}

} // namespace nxextract::dump
