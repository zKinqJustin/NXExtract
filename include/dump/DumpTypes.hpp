/*
 * DumpTypes.hpp
 *
 * Copyright (c) 2026, zKinqJustin.
 * Licensed under GPL-3.0 (see LICENSE).
 */

#pragma once

#include "titles/TitleInfo.hpp"

#include <cstdint>
#include <string>
#include <vector>

namespace nxextract::dump {

enum class DumpMode {
    BaseOnly = 0,
    UpdateOnly = 1,
    DlcSelection = 2,
    CompleteDump = 3
};

struct FsAreaSelection {
    bool romFs = true;
    bool exeFs = true;

    bool any() const { return romFs || exeFs; }
};

enum class ConflictPolicy {
    Ask = 0,
    CreateUnique = 1,
    Overwrite = 2,
    Cancel = 3
};

enum class DumpStageStatus {
    Pending = 0,
    Running = 1,
    Succeeded = 2,
    Skipped = 3,
    Failed = 4,
    Cancelled = 5
};

enum class DumpPhase {
    Initializing = 0,
    Analyzing = 1,
    ExtractingRomFs = 2,
    ExtractingExeFs = 3,
    WritingData = 4,
    Verifying = 5,
    Completed = 6,
    Cancelled = 7,
    Error = 8
};

struct DumpTaskItem {
    titles::ContentKind kind = titles::ContentKind::Base;
    uint64_t titleId = 0;
    uint64_t baseAppId = 0;       // Parent application ID (needed for Update PatchRomFS)
    uint32_t contentVersion = 0;
    uint32_t dlcIndex = 0;
    std::string displayName;      // e.g., "Base Game", "Update", "DLC 001"
    std::string relativeSubdir;   // e.g., "Base", "Update", "DLC/DLC 001 [0100...]"
    bool wantRomFs = true;
    bool wantExeFs = true;
    bool hasDataPatch = false;
    uint64_t dataPatchTitleId = 0;
};

struct PreSkippedEntry {
    titles::ContentKind kind = titles::ContentKind::Base;
    std::string displayName;
    std::string reason;
};

struct DumpPlan {
    bool valid = false;
    std::string validationError;

    std::string gameName;
    uint64_t appId = 0;
    std::string displayVersion;
    DumpMode mode = DumpMode::BaseOnly;
    FsAreaSelection areas;

    std::string gameRootDir;      // e.g., "sdmc:/NXExtract/Mario Kart 8 Deluxe"
    std::vector<DumpTaskItem> items;
    std::vector<PreSkippedEntry> preSkipped;
};

struct DumpItemResult {
    DumpTaskItem item;
    DumpStageStatus overallStatus = DumpStageStatus::Pending;
    DumpStageStatus romFsStatus = DumpStageStatus::Pending;
    DumpStageStatus exeFsStatus = DumpStageStatus::Pending;
    std::string romFsNote;
    std::string exeFsNote;
    std::string outputDir;
    uint64_t filesWritten = 0;
    uint64_t bytesWritten = 0;
    std::string errorMessage;
};

struct DumpProgressSnapshot {
    DumpPhase phase = DumpPhase::Initializing;
    std::string gameName;
    std::string currentContentLabel;   // e.g. "Base Game", "Update", "DLC 001"
    std::string currentAreaLabel;      // "RomFS", "ExeFS", ""
    std::string currentFile;           // Current relative file path
    std::string statusText;

    size_t currentItemIndex = 0;
    size_t totalItems = 0;

    uint64_t currentItemBytesWritten = 0;
    uint64_t currentItemTotalBytes = 0;
    uint64_t totalBytesWritten = 0;
    uint64_t totalBytesExpected = 0;

    uint64_t elapsedSeconds = 0;
    uint64_t estimatedRemainingSeconds = 0;
    bool hasEta = false;
    bool hasKnownTotalSize = false;

    double bytesPerSecond = 0.0;
    std::vector<DumpStageStatus> itemStatuses;
};

struct DumpSummary {
    std::string gameName;
    uint64_t appId = 0;
    DumpMode mode = DumpMode::BaseOnly;
    std::string rootOutputDir;
    uint64_t elapsedSeconds = 0;
    bool wasCancelled = false;

    uint32_t succeededCount = 0;
    uint32_t skippedCount = 0;
    uint32_t failedCount = 0;
    uint32_t cancelledCount = 0;

    uint64_t totalFilesWritten = 0;
    uint64_t totalBytesWritten = 0;

    DumpStageStatus baseSummaryStatus = DumpStageStatus::Skipped;
    std::string baseSummaryNote;
    DumpStageStatus updateSummaryStatus = DumpStageStatus::Skipped;
    std::string updateSummaryNote;
    uint32_t dlcSucceeded = 0;
    uint32_t dlcSkipped = 0;
    uint32_t dlcFailed = 0;
    uint32_t dlcCancelled = 0;

    std::vector<DumpItemResult> results;
    std::vector<PreSkippedEntry> preSkipped;
};

const char* dumpPhaseLabel(DumpPhase phase);
const char* dumpStageStatusLabel(DumpStageStatus status);
const char* dumpModeLabel(DumpMode mode);

} // namespace nxextract::dump
