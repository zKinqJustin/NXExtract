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
constexpr size_t kTitleOverrideChunkSize = 0x400000; // 4 MiB
constexpr size_t kTitleOverrideSlots     = 6;        // 24 MiB total pipeline
constexpr size_t kAppletChunkSize        = 0x100000; // 1 MiB
constexpr size_t kAppletSlots            = 3;        // 3 MiB total pipeline
constexpr size_t kMaxPendingQueueOps     = 64;       // Bound empty-file/command backlog
} // namespace

AsyncSdWriter::AsyncSdWriter() {
    mutexInit(&m_mutex);
    condvarInit(&m_queueCv);
    condvarInit(&m_slotCv);
}

AsyncSdWriter::~AsyncSdWriter() {
    abort();
    for (void* buf : m_buffers) {
        std::free(buf);
    }
    m_buffers.clear();
}

bool AsyncSdWriter::start(std::string* outError) {
    m_sdmcFs = utilsGetSdCardFileSystemObject();
    if (!m_sdmcFs) {
        if (outError) *outError = "SD-Karten-Dateisystem ist nicht verfügbar.";
        return false;
    }

    const bool applet = utilsIsAppletMode();
    m_chunkSize = applet ? kAppletChunkSize : kTitleOverrideChunkSize;
    m_slotCount = applet ? kAppletSlots : kTitleOverrideSlots;

    // Allocate aligned buffers; fall back gracefully to smaller pool if memory is tight
    auto tryAlloc = [&](size_t slots, size_t chunkSz) -> bool {
        for (void* b : m_buffers) std::free(b);
        m_buffers.clear();
        m_freeSlots.clear();
        m_buffers.reserve(slots);
        for (size_t i = 0; i < slots; ++i) {
            void* ptr = std::malloc(chunkSz);
            if (!ptr) {
                for (void* b : m_buffers) std::free(b);
                m_buffers.clear();
                m_freeSlots.clear();
                return false;
            }
            m_buffers.push_back(ptr);
            m_freeSlots.push_back(static_cast<int>(i));
        }
        m_chunkSize = chunkSz;
        m_slotCount = slots;
        return true;
    };

    if (!tryAlloc(m_slotCount, m_chunkSize)) {
        // Fallback: 2 x 1 MiB
        if (!tryAlloc(2, 0x100000)) {
            if (outError) *outError = "Nicht genügend Arbeitsspeicher für den SD-Schreibpuffer.";
            return false;
        }
    }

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

int AsyncSdWriter::acquireSlot() {
    mutexLock(&m_mutex);
    while (m_freeSlots.empty() && !m_abortRequested.load() && !m_hasError.load()) {
        condvarWait(&m_slotCv, &m_mutex);
    }
    int slot = -1;
    if (!m_freeSlots.empty() && !m_abortRequested.load() && !m_hasError.load()) {
        slot = m_freeSlots.front();
        m_freeSlots.pop_front();
    }
    mutexUnlock(&m_mutex);
    return slot;
}

void* AsyncSdWriter::slotData(int slotIndex) {
    if (slotIndex < 0 || static_cast<size_t>(slotIndex) >= m_buffers.size()) return nullptr;
    return m_buffers[static_cast<size_t>(slotIndex)];
}

void AsyncSdWriter::releaseSlot(int slotIndex) {
    if (slotIndex < 0) return;
    mutexLock(&m_mutex);
    m_freeSlots.push_back(slotIndex);
    condvarWakeOne(&m_slotCv);
    mutexUnlock(&m_mutex);
}

void AsyncSdWriter::returnSlotToPool(int slotIndex) {
    if (slotIndex < 0) return;
    mutexLock(&m_mutex);
    m_freeSlots.push_back(slotIndex);
    condvarWakeOne(&m_slotCv);
    mutexUnlock(&m_mutex);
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
        condvarWait(&m_slotCv, &m_mutex);
    }

    if (m_abortRequested.load() || m_hasError.load()) {
        if (op.slotIndex >= 0) {
            m_freeSlots.push_back(op.slotIndex);
            condvarWakeOne(&m_slotCv);
        }
        mutexUnlock(&m_mutex);
        return false;
    }

    m_queue.push_back(std::move(op));
    condvarWakeOne(&m_queueCv);
    mutexUnlock(&m_mutex);
    return true;
}

bool AsyncSdWriter::enqueueWholeFile(std::string fullSdPath, int slotIndex, size_t size) {
    WriteOp op;
    op.kind = OpKind::WholeFile;
    op.sdPath = toSdRelativePath(fullSdPath);
    op.slotIndex = slotIndex;
    op.offsetOrTotalSize = size;
    op.dataSize = size;
    return enqueueOp(std::move(op));
}

bool AsyncSdWriter::enqueueBeginFile(std::string fullSdPath, uint64_t totalSize) {
    WriteOp op;
    op.kind = OpKind::BeginFile;
    op.sdPath = toSdRelativePath(fullSdPath);
    op.slotIndex = -1;
    op.offsetOrTotalSize = totalSize;
    op.dataSize = 0;
    return enqueueOp(std::move(op));
}

bool AsyncSdWriter::enqueueWriteChunk(int slotIndex, uint64_t offset, size_t size) {
    WriteOp op;
    op.kind = OpKind::WriteChunk;
    op.slotIndex = slotIndex;
    op.offsetOrTotalSize = offset;
    op.dataSize = size;
    return enqueueOp(std::move(op));
}

bool AsyncSdWriter::enqueueEndFile() {
    WriteOp op;
    op.kind = OpKind::EndFile;
    op.slotIndex = -1;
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
        condvarWakeAll(&m_slotCv);
        mutexUnlock(&m_mutex);

        utilsJoinThread(&m_thread);
        m_threadCreated = false;
    }

    mutexLock(&m_mutex);
    while (!m_queue.empty()) {
        if (m_queue.front().slotIndex >= 0) {
            m_freeSlots.push_back(m_queue.front().slotIndex);
        }
        m_queue.pop_front();
    }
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
    condvarWakeAll(&m_slotCv);
    mutexUnlock(&m_mutex);
}

bool AsyncSdWriter::ensureParentDirCached(const std::string& sdFilePath) {
    size_t slash = sdFilePath.find_last_of('/');
    if (slash == std::string::npos || slash == 0) return true;

    std::string parent = sdFilePath.substr(0, slash);
    if (m_createdDirs.find(parent) != m_createdDirs.end()) {
        return true;
    }

    // Create missing directory components iteratively and cache every created prefix.
    // Always copy into a full FS_MAX_PATH buffer because libnx fsFs* IPC reads FS_MAX_PATH bytes.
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
        // Remove any stale file or ConcatenationFile directory at target path and retry once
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

    // For 0-byte files, fsFsCreateFile already created the empty file cleanly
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
                condvarWakeOne(&m_slotCv);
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
                if (ok && opened && op.dataSize > 0 && op.slotIndex >= 0) {
                    Result rc = fsFileWrite(&file, 0, m_buffers[static_cast<size_t>(op.slotIndex)],
                                            op.dataSize, FsWriteOption_None);
                    if (R_FAILED(rc)) {
                        char hexBuf[32];
                        std::snprintf(hexBuf, sizeof(hexBuf), "0x%X", rc);
                        fail("SD-Schreibfehler bei " + op.sdPath + " (" + hexBuf + ")");
                    }
                }
                if (opened) {
                    fsFileClose(&file);
                }
                if (op.slotIndex >= 0) {
                    returnSlotToPool(op.slotIndex);
                }
                break;
            }

            case OpKind::BeginFile: {
                closeActive();
                createAndOpenFile(op.sdPath, op.offsetOrTotalSize, &activeFile, &hasActiveFile);
                break;
            }

            case OpKind::WriteChunk: {
                if (hasActiveFile && op.dataSize > 0 && op.slotIndex >= 0) {
                    Result rc = fsFileWrite(&activeFile, static_cast<s64>(op.offsetOrTotalSize),
                                            m_buffers[static_cast<size_t>(op.slotIndex)],
                                            op.dataSize, FsWriteOption_None);
                    if (R_FAILED(rc)) {
                        char hexBuf[32];
                        std::snprintf(hexBuf, sizeof(hexBuf), "0x%X", rc);
                        fail("SD-Schreibfehler beim Streaming (" + std::string(hexBuf) + ")");
                    }
                }
                if (op.slotIndex >= 0) {
                    returnSlotToPool(op.slotIndex);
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
