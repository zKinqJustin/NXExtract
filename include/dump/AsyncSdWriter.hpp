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

namespace nxextract::dump {

/// Contiguous reservation inside AsyncSdWriter's bipartite ring buffer.
struct BufferSpan {
    void* data = nullptr;
    size_t offset = 0;
    size_t allocSize = 0;

    bool valid() const { return data != nullptr && allocSize > 0; }
};

/// High-throughput asynchronous SD card writer using a large contiguous bipartite
/// ring buffer (64 MiB in Title Override / 8 MiB in Applet Mode), direct libnx
/// FsFile/FsFileSystem IPC, preallocated file creation, and directory caching.
/// Small files pack tightly (64-byte aligned) so thousands of files queue without
/// stalling the reader, while large files stream in 8 MiB chunks.
class AsyncSdWriter {
  public:
    AsyncSdWriter();
    ~AsyncSdWriter();

    AsyncSdWriter(const AsyncSdWriter&) = delete;
    AsyncSdWriter& operator=(const AsyncSdWriter&) = delete;

    /// Allocates the ring buffer and starts the background SD writer thread.
    bool start(std::string* outError = nullptr);

    /// Maximum single-chunk transfer size (8 MiB in Title Override, 2 MiB in Applet Mode).
    size_t maxChunkSize() const { return m_maxChunkSize; }

    /// Reserves a contiguous region of at least `byteSize` bytes in the ring buffer.
    /// Blocks until space is available, or returns an invalid BufferSpan on error/abort.
    BufferSpan reserve(size_t byteSize);

    /// Enqueues creating, writing (if dataSize > 0), and closing a complete file in one op.
    /// Pass an empty BufferSpan{} when `dataSize == 0` (empty file, no ring space used).
    bool enqueueWholeFile(std::string fullSdPath, BufferSpan span, size_t dataSize);

    /// Enqueues creating and opening a multi-chunk file (supports > 4 GiB via BigFile).
    bool enqueueBeginFile(std::string fullSdPath, uint64_t totalSize);

    /// Enqueues writing a chunk at `offset` to the currently open multi-chunk file.
    bool enqueueWriteChunk(BufferSpan span, uint64_t offset, size_t dataSize);

    /// Enqueues closing the currently open multi-chunk file.
    bool enqueueEndFile();

    /// Drains all queued writes, stops the writer thread, and commits SD card FS once.
    /// Returns true iff all operations succeeded with zero errors.
    bool finish(std::string* outError = nullptr);

    /// Requests immediate shutdown (for cancellation/error), closes any open file, and joins thread.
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
        size_t ringOffset = 0;
        size_t ringAllocSize = 0;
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
    bool tryReserveLocked(size_t allocSize, size_t* outOffset);
    void releaseLocked(size_t offset, size_t allocSize);

    FsFileSystem* m_sdmcFs = nullptr;
    uint8_t* m_ring = nullptr;
    size_t m_ringCapacity = 0;
    size_t m_maxChunkSize = 0;

    size_t m_writePos = 0;
    size_t m_readPos = 0;
    size_t m_ringEnd = 0;
    size_t m_usedBytes = 0;

    Thread m_thread{};
    bool m_threadCreated = false;

    mutable Mutex m_mutex = 0;
    CondVar m_queueCv = 0;
    CondVar m_spaceCv = 0;

    std::deque<WriteOp> m_queue;

    bool m_finishRequested = false;
    std::atomic<bool> m_abortRequested{false};
    std::atomic<bool> m_hasError{false};
    std::string m_errorMessage;

    // Accessed exclusively by the writer thread
    std::unordered_set<std::string> m_createdDirs;
};

} // namespace nxextract::dump
