/*
 * AsyncSdWriter.hpp
 *
 * Copyright (c) 2026, zKinqJustin.
 * Licensed under GPL-3.0 (see LICENSE).
 */

#pragma once

#include <core/nxdt_utils.h>

#include <atomic>
#include <cstddef>
#include <cstdint>
#include <deque>
#include <string>
#include <unordered_set>
#include <vector>

namespace nxextract::dump {

/// High-throughput double/multi-buffered asynchronous SD card writer using direct
/// libnx FsFile/FsFileSystem IPC, preallocated file creation, and directory caching.
/// Overlaps NCA read + AES-CTR decryption on the caller thread with SD writes on
/// a dedicated worker thread.
class AsyncSdWriter {
  public:
    AsyncSdWriter();
    ~AsyncSdWriter();

    AsyncSdWriter(const AsyncSdWriter&) = delete;
    AsyncSdWriter& operator=(const AsyncSdWriter&) = delete;

    /// Allocates the aligned buffer pool (Title Override: 6 x 4 MiB; Applet Mode: 3 x 1 MiB)
    /// and starts the background SD writer thread.
    bool start(std::string* outError = nullptr);

    /// Capacity in bytes of each streaming buffer slot.
    size_t chunkSize() const { return m_chunkSize; }

    /// Acquires a free buffer slot for the producer to fill.
    /// Blocks until a slot is available, or returns -1 if the writer encountered an error or aborted.
    int acquireSlot();

    /// Returns a writable pointer to the data buffer for `slotIndex`.
    void* slotData(int slotIndex);

    /// Releases an unused slot back to the pool (e.g. if a read failed before enqueuing).
    void releaseSlot(int slotIndex);

    /// Enqueues creating, writing (if size > 0), and closing a complete file in one op.
    /// `slotIndex` may be -1 when `size == 0` (empty file, no buffer needed).
    bool enqueueWholeFile(std::string fullSdPath, int slotIndex, size_t size);

    /// Enqueues creating and opening a multi-chunk file (supports > 4 GiB via BigFile).
    bool enqueueBeginFile(std::string fullSdPath, uint64_t totalSize);

    /// Enqueues writing a chunk at `offset` to the currently open multi-chunk file.
    bool enqueueWriteChunk(int slotIndex, uint64_t offset, size_t size);

    /// Enqueues closing the currently open multi-chunk file.
    bool enqueueEndFile();

    /// Drains all queued writes, stops the writer thread, and commits SD card FS once.
    /// Returns true iff all operations succeeded with zero errors.
    bool finish(std::string* outError = nullptr);

    /// Requests immediate shutdown (for cancellation), closes any open file, and joins the thread.
    void abort();

    bool hasError() const { return m_hasError.load(); }
    std::string errorMessage() const;

  private:
    enum class OpKind : uint8_t {
        WholeFile,
        BeginFile,
        WriteChunk,
        EndFile
    };

    struct WriteOp {
        OpKind kind = OpKind::WholeFile;
        std::string sdPath; // Path relative to SD root, starting with '/'
        int slotIndex = -1;
        uint64_t offsetOrTotalSize = 0;
        size_t dataSize = 0;
    };

    static void writerThreadEntry(void* arg);
    void runWriter();

    static std::string toSdRelativePath(const std::string& fullPath);
    bool ensureParentDirCached(const std::string& sdFilePath);
    bool createAndOpenFile(const std::string& sdPath, uint64_t totalSize, FsFile* outFile, bool* outOpened);
    void fail(const std::string& msg);
    bool enqueueOp(WriteOp op);
    void returnSlotToPool(int slotIndex);

    FsFileSystem* m_sdmcFs = nullptr;
    size_t m_chunkSize = 0;
    size_t m_slotCount = 0;
    std::vector<void*> m_buffers;

    Thread m_thread{};
    bool m_threadCreated = false;

    mutable Mutex m_mutex = 0;
    CondVar m_queueCv = 0;
    CondVar m_slotCv = 0;

    std::deque<int> m_freeSlots;
    std::deque<WriteOp> m_queue;

    bool m_finishRequested = false;
    std::atomic<bool> m_abortRequested{false};
    std::atomic<bool> m_hasError{false};
    std::string m_errorMessage;

    // Accessed exclusively by the writer thread
    std::unordered_set<std::string> m_createdDirs;
};

} // namespace nxextract::dump
