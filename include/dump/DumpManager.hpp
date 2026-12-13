#pragma once

#include "dump/DumpTypes.hpp"

#include <core/nxdt_utils.h>

#include <atomic>
#include <functional>
#include <string>
#include <vector>

namespace nxextract::dump {

class DumpManager {
  public:
    DumpManager();
    ~DumpManager();

    DumpManager(const DumpManager&) = delete;
    DumpManager& operator=(const DumpManager&) = delete;

    static bool hasExistingTargetConflict(const DumpPlan& plan, std::string* outFirstConflictPath = nullptr);

    bool start(DumpPlan plan, ConflictPolicy policy);

    void requestCancel();

    bool isRunning() const;
    bool isFinished() const;

    DumpProgressSnapshot getProgressSnapshot() const;

    DumpSummary getSummary() const;

    void join();

  private:
    static void workerThreadEntry(void* arg);
    void runWorker();

    DumpItemResult executeSingleItem(const DumpTaskItem& item,
                                     size_t itemIndex,
                                     bool allowOverwrite);

    void updateProgress(const std::function<void(DumpProgressSnapshot&)>& updater);

    DumpPlan m_plan;
    ConflictPolicy m_policy = ConflictPolicy::CreateUnique;

    Thread m_thread{};
    bool m_threadCreated = false;

    std::atomic<bool> m_running{false};
    std::atomic<bool> m_finished{false};
    std::atomic<bool> m_cancelRequested{false};

    mutable Mutex m_mutex = 0;
    DumpProgressSnapshot m_progress;
    DumpSummary m_summary;

    std::atomic<uint64_t> m_atomicTotalBytes{0};
    std::atomic<uint64_t> m_atomicItemBytes{0};
    std::atomic<uint64_t> m_lastFileUiUpdateNs{0};

    u64 m_startTickNs = 0;
    std::atomic<uint64_t> m_transferStartTickNs{0};
};

}
