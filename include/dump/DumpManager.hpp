/*
 * DumpManager.hpp
 *
 * Copyright (c) 2026, zKinqJustin.
 * Licensed under GPL-3.0 (see LICENSE).
 */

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

    /// Returns true if any target output directory in `plan` already exists on the SD card.
    static bool hasExistingTargetConflict(const DumpPlan& plan, std::string* outFirstConflictPath = nullptr);

    /// Starts executing `plan` asynchronously on a Switch worker thread.
    /// `policy` must be CreateUnique or Overwrite (Cancel/Ask must be resolved before calling start).
    bool start(DumpPlan plan, ConflictPolicy policy);

    /// Signals the active worker thread to stop cleanly at the next safe checkpoint.
    void requestCancel();

    bool isRunning() const;
    bool isFinished() const;

    /// Thread-safe snapshot of live dump progress for UI rendering.
    DumpProgressSnapshot getProgressSnapshot() const;

    /// Returns the final summary after isFinished() becomes true.
    DumpSummary getSummary() const;

    /// Joins the worker thread once finished.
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

} // namespace nxextract::dump

