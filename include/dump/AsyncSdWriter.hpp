#pragma once

#include <core/nxdt_utils.h>

#include <atomic>
#include <cstddef>
#include <cstdint>
#include <deque>
#include <string>
#include <unordered_set>

namespace nxextract::dump {

struct BufferSpan {
    void* data = nullptr;
    size_t offset = 0;
    size_t allocSize = 0;

    bool valid() const { return data != nullptr && allocSize > 0; }
};

class AsyncSdWriter {
  public:
    AsyncSdWriter();
    ~AsyncSdWriter();

    AsyncSdWriter(const AsyncSdWriter&) = delete;
    AsyncSdWriter& operator=(const AsyncSdWriter&) = delete;

    bool start(std::string* outError = nullptr);

    size_t maxChunkSize() const { return m_maxChunkSize; }

    BufferSpan reserve(size_t byteSize);

    bool enqueueWholeFile(std::string fullSdPath, BufferSpan span, size_t dataSize);

    bool enqueueBeginFile(std::string fullSdPath, uint64_t totalSize);

    bool enqueueWriteChunk(BufferSpan span, uint64_t offset, size_t dataSize);

    bool enqueueEndFile();

    bool finish(std::string* outError = nullptr);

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
        std::string sdPath;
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

    std::unordered_set<std::string> m_createdDirs;
};

}
