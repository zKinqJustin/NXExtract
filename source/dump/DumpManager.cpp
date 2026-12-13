/*
 * DumpManager.cpp
 *
 * Copyright (c) 2026, zKinqJustin.
 * Licensed under GPL-3.0 (see LICENSE).
 */

#include "dump/DumpManager.hpp"
#include "dump/DumpJob.hpp"
#include "dump/ExeFsDumper.hpp"
#include "dump/RomFsDumper.hpp"
#include "storage/MetadataWriter.hpp"
#include "storage/PathUtils.hpp"
#include "storage/SdStorage.hpp"

#include <core/nca.h>
#include <core/pfs.h>
#include <core/romfs.h>
#include <core/title.h>
#include <utils/scope_guard.hpp>

#include <algorithm>
#include <cstring>

namespace nxextract::dump {

namespace {

TitleInfo* findBestTitleInfo(TitleInfo* head) {
    if (!head) return nullptr;
    TitleInfo* best = head;
    for (TitleInfo* cur = head->next; cur != nullptr; cur = cur->next) {
        if (cur->version.value > best->version.value) {
            best = cur;
        } else if (cur->version.value == best->version.value &&
                   best->storage_id == NcmStorageId_GameCard &&
                   cur->storage_id != NcmStorageId_GameCard) {
            best = cur;
        }
    }
    return best;
}

TitleInfo* findTitleInfoById(TitleInfo* head, u64 targetId) {
    TitleInfo* best = nullptr;
    for (TitleInfo* cur = head; cur != nullptr; cur = cur->next) {
        if (cur->meta_key.id == targetId) {
            if (!best || cur->version.value > best->version.value) {
                best = cur;
            }
        }
    }
    return best;
}

HashFileSystemPartitionType hfsPartitionForStorage(u8 storageId) {
    return (storageId == NcmStorageId_GameCard)
        ? HashFileSystemPartitionType_Secure
        : HashFileSystemPartitionType_None;
}

std::vector<const NcmContentInfo*> collectTargetNcas(const TitleInfo* info, bool isDlc) {
    std::vector<const NcmContentInfo*> out;
    if (!info || !info->content_infos) return out;

    for (u32 i = 0; i < info->content_count; ++i) {
        const NcmContentInfo* ci = &(info->content_infos[i]);
        if (isDlc) {
            if (ci->content_type == NcmContentType_Data || ci->content_type == NcmContentType_Program) {
                out.push_back(ci);
            }
        } else {
            if (ci->content_type == NcmContentType_Program) {
                out.push_back(ci);
            }
        }
    }

    std::sort(out.begin(), out.end(), [](const NcmContentInfo* a, const NcmContentInfo* b) {
        if (a->content_type != b->content_type) return a->content_type < b->content_type;
        return a->id_offset < b->id_offset;
    });
    return out;
}

bool estimateItemTotalBytes(const DumpTaskItem& item, uint64_t& outBytes) {
    outBytes = 0;
    TitleUserApplicationData appData{};
    if (!titleGetUserApplicationData(item.baseAppId, &appData)) return false;
    ON_SCOPE_EXIT { titleFreeUserApplicationData(&appData); };

    TitleInfo* primaryInfo = nullptr;
    TitleInfo* baseInfo = nullptr;
    bool isDlc = (item.kind == titles::ContentKind::Dlc);

    if (item.kind == titles::ContentKind::Base) {
        primaryInfo = findBestTitleInfo(appData.app_info);
    } else if (item.kind == titles::ContentKind::Update) {
        primaryInfo = findBestTitleInfo(appData.patch_info);
        baseInfo = findBestTitleInfo(appData.app_info);
    } else {
        TitleInfo* aocBase = findTitleInfoById(appData.aoc_info, item.titleId);
        TitleInfo* aocPatch = item.hasDataPatch ? findTitleInfoById(appData.aoc_patch_info, item.dataPatchTitleId) : nullptr;
        if (aocPatch) {
            primaryInfo = aocPatch;
            baseInfo = aocBase;
        } else {
            primaryInfo = aocBase;
        }
    }

    if (!primaryInfo) return false;

    auto ncas = collectTargetNcas(primaryInfo, isDlc);
    NcaContext* ncaCtx = static_cast<NcaContext*>(std::calloc(1, sizeof(NcaContext)));
    NcaContext* baseNcaCtx = static_cast<NcaContext*>(std::calloc(1, sizeof(NcaContext)));
    if (!ncaCtx || !baseNcaCtx) {
        if (ncaCtx) std::free(ncaCtx);
        if (baseNcaCtx) std::free(baseNcaCtx);
        return false;
    }
    ON_SCOPE_EXIT {
        std::free(ncaCtx);
        std::free(baseNcaCtx);
    };

    for (const NcmContentInfo* ci : ncas) {
        std::memset(ncaCtx, 0, sizeof(NcaContext));
        if (!ncaInitializeContext(ncaCtx, primaryInfo->storage_id, hfsPartitionForStorage(primaryInfo->storage_id),
                                  &(primaryInfo->meta_key), ci, nullptr)) {
            continue;
        }
        if (ncaCtx->rights_id_available && !ncaCtx->titlekey_retrieved) continue;

        bool hasBaseNca = false;
        if (baseInfo) {
            NcmContentInfo* baseCi = titleGetContentInfoByTypeAndIdOffset(baseInfo, ci->content_type, ci->id_offset);
            if (baseCi) {
                std::memset(baseNcaCtx, 0, sizeof(NcaContext));
                hasBaseNca = ncaInitializeContext(baseNcaCtx, baseInfo->storage_id,
                                                  hfsPartitionForStorage(baseInfo->storage_id),
                                                  &(baseInfo->meta_key), baseCi, nullptr) &&
                             (!baseNcaCtx->rights_id_available || baseNcaCtx->titlekey_retrieved);
            }
        }

        for (u8 secIdx = 0; secIdx < NCA_FS_HEADER_COUNT; ++secIdx) {
            NcaFsSectionContext* fsCtx = &(ncaCtx->fs_ctx[secIdx]);
            if (!fsCtx->enabled) continue;

            if (item.wantExeFs && fsCtx->section_type == NcaFsSectionType_PartitionFs && !fsCtx->has_sparse_layer) {
                PartitionFileSystemContext pfsCtx{};
                if (pfsInitializeContext(&pfsCtx, fsCtx)) {
                    if (pfsCtx.is_exefs) {
                        u64 sz = 0;
                        if (pfsGetTotalDataSize(&pfsCtx, &sz)) outBytes += sz;
                    }
                    pfsFreeContext(&pfsCtx);
                }
            } else if (item.wantRomFs &&
                       (fsCtx->section_type == NcaFsSectionType_RomFs ||
                        fsCtx->section_type == NcaFsSectionType_Nca0RomFs ||
                        fsCtx->section_type == NcaFsSectionType_PatchRomFs)) {
                RomFileSystemContext romfsCtx{};
                bool initOk = false;
                if (fsCtx->section_type == NcaFsSectionType_PatchRomFs) {
                    NcaFsSectionContext* baseFs = (hasBaseNca && baseNcaCtx->fs_ctx[secIdx].enabled)
                        ? &(baseNcaCtx->fs_ctx[secIdx])
                        : nullptr;
                    initOk = romfsInitializeContext(&romfsCtx, baseFs, fsCtx);
                } else if (!fsCtx->has_sparse_layer) {
                    initOk = romfsInitializeContext(&romfsCtx, fsCtx, nullptr);
                }

                if (initOk) {
                    u64 sz = 0;
                    if (romfsGetTotalDataSize(&romfsCtx, false, &sz)) outBytes += sz;
                    romfsFreeContext(&romfsCtx);
                }
            }
        }
    }

    return true;
}

} // namespace

DumpManager::DumpManager() = default;

DumpManager::~DumpManager() {
    requestCancel();
    join();
}

bool DumpManager::hasExistingTargetConflict(const DumpPlan& plan, std::string* outFirstConflictPath) {
    if (!plan.valid) return false;
    for (const auto& item : plan.items) {
        std::string itemDir = storage::joinPath(plan.gameRootDir, item.relativeSubdir);
        if (item.wantRomFs) {
            std::string romfsDir = storage::joinPath(itemDir, "RomFS");
            if (storage::SdStorage::pathExists(romfsDir)) {
                if (outFirstConflictPath) *outFirstConflictPath = romfsDir;
                return true;
            }
        }
        if (item.wantExeFs) {
            std::string exefsDir = storage::joinPath(itemDir, "ExeFS");
            if (storage::SdStorage::pathExists(exefsDir)) {
                if (outFirstConflictPath) *outFirstConflictPath = exefsDir;
                return true;
            }
        }
    }
    return false;
}

bool DumpManager::start(DumpPlan plan, ConflictPolicy policy) {
    if (m_running.load() || !plan.valid) return false;
    join();

    m_plan = std::move(plan);
    m_policy = policy;

    if (m_policy == ConflictPolicy::CreateUnique && hasExistingTargetConflict(m_plan)) {
        m_plan.gameRootDir = storage::resolveUniquePath(
            m_plan.gameRootDir,
            [](const std::string& p) { return storage::SdStorage::pathExists(p); });
    }

    m_cancelRequested.store(false);
    m_finished.store(false);
    m_running.store(true);
    m_atomicTotalBytes.store(0, std::memory_order_relaxed);
    m_atomicItemBytes.store(0, std::memory_order_relaxed);
    m_lastFileUiUpdateNs.store(0, std::memory_order_relaxed);
    m_startTickNs = armTicksToNs(armGetSystemTick());
    m_transferStartTickNs.store(0, std::memory_order_relaxed);

    updateProgress([&](DumpProgressSnapshot& p) {
        p = DumpProgressSnapshot{};
        p.phase = DumpPhase::Initializing;
        p.gameName = m_plan.gameName;
        p.totalItems = m_plan.items.size();
        p.statusText = dumpPhaseLabel(DumpPhase::Initializing);
        p.itemStatuses.assign(m_plan.items.size(), DumpStageStatus::Pending);
    });

    m_threadCreated = utilsCreateThread(&m_thread, &DumpManager::workerThreadEntry, this, -2);
    if (!m_threadCreated) {
        m_running.store(false);
        m_finished.store(true);
        return false;
    }

    return true;
}

void DumpManager::requestCancel() {
    m_cancelRequested.store(true);
}

bool DumpManager::isRunning() const {
    return m_running.load();
}

bool DumpManager::isFinished() const {
    return m_finished.load();
}

DumpProgressSnapshot DumpManager::getProgressSnapshot() const {
    DumpProgressSnapshot copy;
    mutexLock(&m_mutex);
    copy = m_progress;
    mutexUnlock(&m_mutex);

    const uint64_t totalBytes = m_atomicTotalBytes.load(std::memory_order_relaxed);
    const uint64_t itemBytes = m_atomicItemBytes.load(std::memory_order_relaxed);
    if (totalBytes > copy.totalBytesWritten) copy.totalBytesWritten = totalBytes;
    if (itemBytes > copy.currentItemBytesWritten) copy.currentItemBytesWritten = itemBytes;

    u64 nowNs = armTicksToNs(armGetSystemTick());
    if (m_running.load()) {
        copy.elapsedSeconds = (nowNs >= m_startTickNs) ? ((nowNs - m_startTickNs) / 1000000000ULL) : 0;
        u64 xferStart = m_transferStartTickNs.load(std::memory_order_relaxed);
        if (xferStart > 0 && nowNs > xferStart && copy.totalBytesWritten > 0) {
            double xferSec = static_cast<double>(nowNs - xferStart) / 1e9;
            if (xferSec >= 0.2) {
                copy.bytesPerSecond = static_cast<double>(copy.totalBytesWritten) / xferSec;
                if (copy.hasKnownTotalSize && copy.totalBytesExpected > copy.totalBytesWritten &&
                    copy.bytesPerSecond > 1.0) {
                    uint64_t remainingBytes = copy.totalBytesExpected - copy.totalBytesWritten;
                    copy.estimatedRemainingSeconds = static_cast<uint64_t>(static_cast<double>(remainingBytes) / copy.bytesPerSecond);
                    copy.hasEta = true;
                } else {
                    copy.hasEta = false;
                }
            }
        }
    }
    return copy;
}

DumpSummary DumpManager::getSummary() const {
    DumpSummary copy;
    mutexLock(&m_mutex);
    copy = m_summary;
    mutexUnlock(&m_mutex);
    return copy;
}

void DumpManager::join() {
    if (m_threadCreated) {
        utilsJoinThread(&m_thread);
        m_threadCreated = false;
    }
}

void DumpManager::updateProgress(const std::function<void(DumpProgressSnapshot&)>& updater) {
    u64 nowNs = armTicksToNs(armGetSystemTick());
    uint64_t elapsedSec = (nowNs >= m_startTickNs) ? ((nowNs - m_startTickNs) / 1000000000ULL) : 0;
    const uint64_t totalBytes = m_atomicTotalBytes.load(std::memory_order_relaxed);
    const uint64_t itemBytes = m_atomicItemBytes.load(std::memory_order_relaxed);

    mutexLock(&m_mutex);
    updater(m_progress);
    m_progress.totalBytesWritten = totalBytes;
    m_progress.currentItemBytesWritten = itemBytes;
    m_progress.elapsedSeconds = elapsedSec;
    u64 xferStart = m_transferStartTickNs.load(std::memory_order_relaxed);
    if (xferStart > 0 && nowNs > xferStart && m_progress.totalBytesWritten > 0) {
        double xferSec = static_cast<double>(nowNs - xferStart) / 1e9;
        if (xferSec >= 0.2) {
            m_progress.bytesPerSecond = static_cast<double>(m_progress.totalBytesWritten) / xferSec;
            if (m_progress.hasKnownTotalSize && m_progress.totalBytesExpected > m_progress.totalBytesWritten &&
                m_progress.bytesPerSecond > 1.0) {
                uint64_t remainingBytes = m_progress.totalBytesExpected - m_progress.totalBytesWritten;
                m_progress.estimatedRemainingSeconds = static_cast<uint64_t>(static_cast<double>(remainingBytes) / m_progress.bytesPerSecond);
                m_progress.hasEta = true;
            } else {
                m_progress.hasEta = false;
            }
        }
    }
    mutexUnlock(&m_mutex);
}

void DumpManager::workerThreadEntry(void* arg) {
    auto* self = static_cast<DumpManager*>(arg);
    if (self) self->runWorker();
    threadExit();
}

void DumpManager::runWorker() {
    utilsSetLongRunningProcessState(true);
    ON_SCOPE_EXIT {
        utilsSetLongRunningProcessState(false);
        m_running.store(false);
        m_finished.store(true);
    };

    std::vector<DumpItemResult> results;
    results.reserve(m_plan.items.size());

    // Verify SD card is writable before touching anything
    std::string sdErr;
    if (!storage::SdStorage::isWritable(&sdErr)) {
        updateProgress([&](DumpProgressSnapshot& p) {
            p.phase = DumpPhase::Error;
            p.statusText = sdErr;
        });
        for (const auto& item : m_plan.items) {
            DumpItemResult fail;
            fail.item = item;
            fail.overallStatus = DumpStageStatus::Failed;
            fail.errorMessage = sdErr;
            results.push_back(std::move(fail));
        }
        u64 elapsed = (armTicksToNs(armGetSystemTick()) - m_startTickNs) / 1000000000ULL;
        mutexLock(&m_mutex);
        m_summary = aggregateDumpSummary(m_plan, results, elapsed, false);
        mutexUnlock(&m_mutex);
        return;
    }

    // Phase: Analyzing total size across all planned items
    updateProgress([&](DumpProgressSnapshot& p) {
        p.phase = DumpPhase::Analyzing;
        p.statusText = dumpPhaseLabel(DumpPhase::Analyzing);
    });

    uint64_t grandTotalBytes = 0;
    std::vector<uint64_t> itemSizes(m_plan.items.size(), 0);
    for (size_t i = 0; i < m_plan.items.size(); ++i) {
        if (m_cancelRequested.load()) break;
        uint64_t sz = 0;
        if (estimateItemTotalBytes(m_plan.items[i], sz)) {
            itemSizes[i] = sz;
            grandTotalBytes += sz;
        }
    }

    updateProgress([&](DumpProgressSnapshot& p) {
        p.totalBytesExpected = grandTotalBytes;
        p.hasKnownTotalSize = (grandTotalBytes > 0);
    });

    m_transferStartTickNs.store(armTicksToNs(armGetSystemTick()), std::memory_order_relaxed);

    LOG_MSG_INFO("Starting dump: game=\"%s\" mode=\"%s\" root=\"%s\" items=%zu overwrite=%s",
                 m_plan.gameName.c_str(), dumpModeLabel(m_plan.mode), m_plan.gameRootDir.c_str(),
                 m_plan.items.size(), (m_policy == ConflictPolicy::Overwrite) ? "yes" : "no");

    const bool allowOverwrite = (m_policy == ConflictPolicy::Overwrite);

    for (size_t i = 0; i < m_plan.items.size(); ++i) {
        if (m_cancelRequested.load()) {
            DumpItemResult cancelledRes;
            cancelledRes.item = m_plan.items[i];
            cancelledRes.overallStatus = DumpStageStatus::Cancelled;
            cancelledRes.errorMessage = "Vom Nutzer abgebrochen";
            results.push_back(std::move(cancelledRes));
            updateProgress([&](DumpProgressSnapshot& p) {
                if (i < p.itemStatuses.size()) p.itemStatuses[i] = DumpStageStatus::Cancelled;
            });
            continue;
        }

        m_atomicItemBytes.store(0, std::memory_order_relaxed);
        updateProgress([&](DumpProgressSnapshot& p) {
            p.currentItemIndex = i;
            p.currentContentLabel = m_plan.items[i].displayName;
            p.currentItemBytesWritten = 0;
            p.currentItemTotalBytes = itemSizes[i];
            p.currentFile.clear();
            if (i < p.itemStatuses.size()) p.itemStatuses[i] = DumpStageStatus::Running;
        });

        DumpItemResult res = executeSingleItem(m_plan.items[i], i, allowOverwrite);
        DumpStageStatus finalStatus = res.overallStatus;
        results.push_back(std::move(res));

        updateProgress([&](DumpProgressSnapshot& p) {
            if (i < p.itemStatuses.size()) p.itemStatuses[i] = finalStatus;
        });

        // Note: In CompleteDump, a failure on one item (e.g., a single DLC) does NOT abort remaining items!
        // Only an explicit user cancellation stops subsequent items.
    }

    bool wasCancelled = m_cancelRequested.load();
    u64 elapsed = (armTicksToNs(armGetSystemTick()) - m_startTickNs) / 1000000000ULL;
    DumpSummary summary = aggregateDumpSummary(m_plan, results, elapsed, wasCancelled);

    updateProgress([&](DumpProgressSnapshot& p) {
        if (wasCancelled) {
            p.phase = DumpPhase::Cancelled;
            p.statusText = dumpPhaseLabel(DumpPhase::Cancelled);
        } else if (summary.failedCount > 0 && summary.succeededCount == 0) {
            p.phase = DumpPhase::Error;
            p.statusText = dumpPhaseLabel(DumpPhase::Error);
        } else {
            p.phase = DumpPhase::Completed;
            p.statusText = dumpPhaseLabel(DumpPhase::Completed);
        }
        p.currentFile.clear();
    });

    mutexLock(&m_mutex);
    m_summary = std::move(summary);
    mutexUnlock(&m_mutex);
}

DumpItemResult DumpManager::executeSingleItem(const DumpTaskItem& item,
                                              size_t itemIndex,
                                              bool allowOverwrite) {
    (void)itemIndex;
    DumpItemResult result;
    result.item = item;
    result.outputDir = storage::joinPath(m_plan.gameRootDir, item.relativeSubdir);
    result.romFsStatus = item.wantRomFs ? DumpStageStatus::Skipped : DumpStageStatus::Skipped;
    result.exeFsStatus = item.wantExeFs ? DumpStageStatus::Skipped : DumpStageStatus::Skipped;

    TitleUserApplicationData appData{};
    if (!titleGetUserApplicationData(item.baseAppId, &appData)) {
        result.overallStatus = DumpStageStatus::Failed;
        result.errorMessage = "Titeldaten konnten nicht aus NCM geladen werden.";
        return result;
    }
    ON_SCOPE_EXIT { titleFreeUserApplicationData(&appData); };

    TitleInfo* primaryInfo = nullptr;
    TitleInfo* baseInfo = nullptr;
    const bool isDlc = (item.kind == titles::ContentKind::Dlc);

    if (item.kind == titles::ContentKind::Base) {
        primaryInfo = findBestTitleInfo(appData.app_info);
    } else if (item.kind == titles::ContentKind::Update) {
        primaryInfo = findBestTitleInfo(appData.patch_info);
        baseInfo = findBestTitleInfo(appData.app_info);
    } else {
        TitleInfo* aocBase = findTitleInfoById(appData.aoc_info, item.titleId);
        TitleInfo* aocPatch = item.hasDataPatch ? findTitleInfoById(appData.aoc_patch_info, item.dataPatchTitleId) : nullptr;
        if (aocPatch) {
            primaryInfo = aocPatch;
            baseInfo = aocBase;
        } else {
            primaryInfo = aocBase;
        }
    }

    if (!primaryInfo) {
        result.overallStatus = DumpStageStatus::Skipped;
        result.errorMessage = "Inhalt ist nicht installiert.";
        return result;
    }

    auto targetNcas = collectTargetNcas(primaryInfo, isDlc);
    if (targetNcas.empty()) {
        result.overallStatus = DumpStageStatus::Skipped;
        result.errorMessage = "Keine unterstützten Program-/Data-NCAs gefunden.";
        return result;
    }

    const bool multiNca = (targetNcas.size() > 1);

    NcaContext* ncaCtx = static_cast<NcaContext*>(std::calloc(1, sizeof(NcaContext)));
    NcaContext* baseNcaCtx = static_cast<NcaContext*>(std::calloc(1, sizeof(NcaContext)));
    if (!ncaCtx || !baseNcaCtx) {
        if (ncaCtx) std::free(ncaCtx);
        if (baseNcaCtx) std::free(baseNcaCtx);
        result.overallStatus = DumpStageStatus::Failed;
        result.errorMessage = "Speicherallokation für NCA-Kontext fehlgeschlagen.";
        return result;
    }
    ON_SCOPE_EXIT {
        std::free(ncaCtx);
        std::free(baseNcaCtx);
    };

    const std::string finalRomFsDir = storage::joinPath(result.outputDir, "RomFS");
    const std::string finalExeFsDir = storage::joinPath(result.outputDir, "ExeFS");
    const std::string stagingRomFsDir = storage::SdStorage::makeStagingPath(finalRomFsDir);
    const std::string stagingExeFsDir = storage::SdStorage::makeStagingPath(finalExeFsDir);

    bool romFsFound = false;
    bool exeFsFound = false;
    bool romFsSucceeded = false;
    bool exeFsSucceeded = false;
    bool romFsFailed = false;
    bool exeFsFailed = false;
    bool sparseBaseEncountered = false;
    bool missingTitleKeyEncountered = false;

    auto makeCallbacks = [&](const char* areaLabel) -> StreamProgressCallbacks {
        static constexpr u64 kUiThrottleNs = 50000000ULL; // 50 ms (~20 Hz UI updates)
        StreamProgressCallbacks cb;
        cb.isCancelled = [this]() { return m_cancelRequested.load(std::memory_order_relaxed); };
        cb.onFileStart = [this, areaLabel](const std::string& relPath) {
            u64 nowNs = armTicksToNs(armGetSystemTick());
            u64 prevNs = m_lastFileUiUpdateNs.load(std::memory_order_relaxed);
            if (nowNs >= prevNs && (nowNs - prevNs) < kUiThrottleNs) return;
            m_lastFileUiUpdateNs.store(nowNs, std::memory_order_relaxed);
            updateProgress([&](DumpProgressSnapshot& p) {
                p.currentAreaLabel = areaLabel;
                p.currentFile = relPath;
            });
        };
        cb.onBytesWritten = [this](uint64_t delta) {
            m_atomicItemBytes.fetch_add(delta, std::memory_order_relaxed);
            m_atomicTotalBytes.fetch_add(delta, std::memory_order_relaxed);
        };
        return cb;
    };

    // Clean any stale staging folders from prior crashes before starting
    if (storage::SdStorage::directoryExists(stagingRomFsDir)) {
        storage::SdStorage::cleanupStagingDirectory(stagingRomFsDir, "stale_cleanup");
    }
    if (storage::SdStorage::directoryExists(stagingExeFsDir)) {
        storage::SdStorage::cleanupStagingDirectory(stagingExeFsDir, "stale_cleanup");
    }

    for (const NcmContentInfo* ci : targetNcas) {
        if (m_cancelRequested.load()) break;

        std::memset(ncaCtx, 0, sizeof(NcaContext));
        if (!ncaInitializeContext(ncaCtx, primaryInfo->storage_id, hfsPartitionForStorage(primaryInfo->storage_id),
                                  &(primaryInfo->meta_key), ci, nullptr)) {
            LOG_MSG_ERROR("ncaInitializeContext failed for title %016lX content offset %u", item.titleId, ci->id_offset);
            continue;
        }

        if (ncaCtx->rights_id_available && !ncaCtx->titlekey_retrieved) {
            missingTitleKeyEncountered = true;
            continue;
        }

        // Pair base NCA if needed (Update PatchRomFS or DLC DataPatch)
        bool hasBaseNca = false;
        if (baseInfo) {
            NcmContentInfo* baseCi = titleGetContentInfoByTypeAndIdOffset(baseInfo, ci->content_type, ci->id_offset);
            if (baseCi) {
                std::memset(baseNcaCtx, 0, sizeof(NcaContext));
                hasBaseNca = ncaInitializeContext(baseNcaCtx, baseInfo->storage_id,
                                                  hfsPartitionForStorage(baseInfo->storage_id),
                                                  &(baseInfo->meta_key), baseCi, nullptr) &&
                             (!baseNcaCtx->rights_id_available || baseNcaCtx->titlekey_retrieved);
            }
        }

        const std::string multiSub = multiNca ? ("Program_" + std::to_string(ci->id_offset)) : "";

        // 1. ExeFS extraction
        if (item.wantExeFs && !exeFsFailed && !m_cancelRequested.load()) {
            for (u8 secIdx = 0; secIdx < NCA_FS_HEADER_COUNT; ++secIdx) {
                NcaFsSectionContext* fsCtx = &(ncaCtx->fs_ctx[secIdx]);
                if (!fsCtx->enabled || fsCtx->section_type != NcaFsSectionType_PartitionFs) continue;

                if (fsCtx->has_sparse_layer) {
                    sparseBaseEncountered = true;
                    continue;
                }

                PartitionFileSystemContext pfsCtx{};
                if (!pfsInitializeContext(&pfsCtx, fsCtx)) continue;
                ON_SCOPE_EXIT { pfsFreeContext(&pfsCtx); };

                if (!pfsCtx.is_exefs) continue;

                exeFsFound = true;
                updateProgress([&](DumpProgressSnapshot& p) {
                    p.phase = DumpPhase::ExtractingExeFs;
                    p.currentAreaLabel = "ExeFS";
                    p.statusText = dumpPhaseLabel(DumpPhase::ExtractingExeFs);
                });

                std::string destDir = multiNca ? storage::joinPath(stagingExeFsDir, multiSub) : stagingExeFsDir;
                AreaExtractionOutcome out = ExeFsDumper::extract(&pfsCtx, destDir, makeCallbacks("ExeFS"));
                if (out.cancelled) {
                    m_cancelRequested.store(true);
                    break;
                }
                if (!out.succeeded) {
                    exeFsFailed = true;
                    result.exeFsStatus = DumpStageStatus::Failed;
                    result.exeFsNote = out.errorMessage;
                    break;
                }

                exeFsSucceeded = true;
                result.filesWritten += out.filesWritten;
                result.bytesWritten += out.bytesWritten;
            }
        }

        // 2. RomFS extraction
        if (item.wantRomFs && !romFsFailed && !m_cancelRequested.load()) {
            for (u8 secIdx = 0; secIdx < NCA_FS_HEADER_COUNT; ++secIdx) {
                NcaFsSectionContext* fsCtx = &(ncaCtx->fs_ctx[secIdx]);
                if (!fsCtx->enabled) continue;

                if (fsCtx->section_type != NcaFsSectionType_RomFs &&
                    fsCtx->section_type != NcaFsSectionType_Nca0RomFs &&
                    fsCtx->section_type != NcaFsSectionType_PatchRomFs) {
                    continue;
                }

                if (fsCtx->has_sparse_layer && fsCtx->section_type != NcaFsSectionType_PatchRomFs) {
                    sparseBaseEncountered = true;
                    result.romFsNote = "Base-NCA nutzt Sparse-Storage; bitte Update dumpen.";
                    continue;
                }

                RomFileSystemContext romfsCtx{};
                bool initOk = false;
                if (fsCtx->section_type == NcaFsSectionType_PatchRomFs) {
                    NcaFsSectionContext* baseFs = (hasBaseNca && baseNcaCtx->fs_ctx[secIdx].enabled)
                        ? &(baseNcaCtx->fs_ctx[secIdx])
                        : nullptr;
                    initOk = romfsInitializeContext(&romfsCtx, baseFs, fsCtx);
                    if (!initOk) {
                        romFsFound = true;
                        romFsFailed = true;
                        result.romFsStatus = DumpStageStatus::Failed;
                        result.romFsNote = baseFs
                            ? "Patch-RomFS konnte nicht initialisiert werden."
                            : "Patch-RomFS benötigt das installierte Base Game.";
                        break;
                    }
                } else {
                    initOk = romfsInitializeContext(&romfsCtx, fsCtx, nullptr);
                    if (!initOk) {
                        romFsFound = true;
                        romFsFailed = true;
                        result.romFsStatus = DumpStageStatus::Failed;
                        result.romFsNote = "RomFS konnte nicht initialisiert werden.";
                        break;
                    }
                }
                ON_SCOPE_EXIT { romfsFreeContext(&romfsCtx); };

                romFsFound = true;
                updateProgress([&](DumpProgressSnapshot& p) {
                    p.phase = DumpPhase::ExtractingRomFs;
                    p.currentAreaLabel = "RomFS";
                    p.statusText = dumpPhaseLabel(DumpPhase::ExtractingRomFs);
                });

                std::string destDir = multiNca ? storage::joinPath(stagingRomFsDir, multiSub) : stagingRomFsDir;
                AreaExtractionOutcome out = RomFsDumper::extract(&romfsCtx, destDir, makeCallbacks("RomFS"));
                if (out.cancelled) {
                    m_cancelRequested.store(true);
                    break;
                }
                if (!out.succeeded) {
                    romFsFailed = true;
                    result.romFsStatus = DumpStageStatus::Failed;
                    result.romFsNote = out.errorMessage;
                    break;
                }

                romFsSucceeded = true;
                result.filesWritten += out.filesWritten;
                result.bytesWritten += out.bytesWritten;
            }
        }
    }

    // Handle cancellation cleanly: remove ONLY staging dirs, never harm existing dumps
    if (m_cancelRequested.load()) {
        storage::SdStorage::cleanupStagingDirectory(stagingRomFsDir, "user_cancelled");
        storage::SdStorage::cleanupStagingDirectory(stagingExeFsDir, "user_cancelled");
        result.overallStatus = DumpStageStatus::Cancelled;
        if (item.wantRomFs) result.romFsStatus = DumpStageStatus::Cancelled;
        if (item.wantExeFs) result.exeFsStatus = DumpStageStatus::Cancelled;
        result.errorMessage = "Vom Nutzer abgebrochen";
        return result;
    }

    // Verify & atomically commit staged directories
    updateProgress([&](DumpProgressSnapshot& p) {
        p.phase = DumpPhase::Verifying;
        p.statusText = dumpPhaseLabel(DumpPhase::Verifying);
    });

    if (item.wantExeFs) {
        if (exeFsSucceeded && !exeFsFailed) {
            std::string commitErr;
            if (storage::SdStorage::commitStagedDirectory(stagingExeFsDir, finalExeFsDir, allowOverwrite, &commitErr)) {
                result.exeFsStatus = DumpStageStatus::Succeeded;
                result.exeFsNote = "Verifiziert";
            } else {
                storage::SdStorage::cleanupStagingDirectory(stagingExeFsDir, "commit_failed");
                exeFsFailed = true;
                exeFsSucceeded = false;
                result.exeFsStatus = DumpStageStatus::Failed;
                result.exeFsNote = commitErr;
            }
        } else {
            storage::SdStorage::cleanupStagingDirectory(stagingExeFsDir, "exefs_not_committed");
            if (!exeFsFailed) {
                result.exeFsStatus = DumpStageStatus::Skipped;
                if (missingTitleKeyEncountered) {
                    result.exeFsStatus = DumpStageStatus::Failed;
                    exeFsFailed = true;
                    result.exeFsNote = "Ticket/Titlekey für diesen Titel nicht verfügbar.";
                } else if (sparseBaseEncountered) {
                    result.exeFsNote = "Sparse-Base-NCA (Update erforderlich)";
                } else {
                    result.exeFsNote = isDlc ? "Nicht in diesem DLC vorhanden" : "Kein ExeFS vorhanden";
                }
            }
        }
    } else {
        result.exeFsStatus = DumpStageStatus::Skipped;
        result.exeFsNote = "Nicht ausgewählt";
    }

    if (item.wantRomFs) {
        if (romFsSucceeded && !romFsFailed) {
            std::string commitErr;
            if (storage::SdStorage::commitStagedDirectory(stagingRomFsDir, finalRomFsDir, allowOverwrite, &commitErr)) {
                result.romFsStatus = DumpStageStatus::Succeeded;
                result.romFsNote = "Verifiziert";
            } else {
                storage::SdStorage::cleanupStagingDirectory(stagingRomFsDir, "commit_failed");
                romFsFailed = true;
                romFsSucceeded = false;
                result.romFsStatus = DumpStageStatus::Failed;
                result.romFsNote = commitErr;
            }
        } else {
            storage::SdStorage::cleanupStagingDirectory(stagingRomFsDir, "romfs_not_committed");
            if (!romFsFailed) {
                result.romFsStatus = DumpStageStatus::Skipped;
                if (missingTitleKeyEncountered) {
                    result.romFsStatus = DumpStageStatus::Failed;
                    romFsFailed = true;
                    result.romFsNote = "Ticket/Titlekey für diesen Titel nicht verfügbar.";
                } else if (sparseBaseEncountered) {
                    result.romFsNote = "Sparse-Base-NCA (Update erforderlich)";
                } else {
                    result.romFsNote = "Kein RomFS vorhanden";
                }
            }
        }
    } else {
        result.romFsStatus = DumpStageStatus::Skipped;
        result.romFsNote = "Nicht ausgewählt";
    }

    // Determine overall item status
    if (romFsSucceeded || exeFsSucceeded) {
        result.overallStatus = (romFsFailed || exeFsFailed) ? DumpStageStatus::Failed : DumpStageStatus::Succeeded;
        if (romFsFailed) result.errorMessage = result.romFsNote;
        else if (exeFsFailed) result.errorMessage = result.exeFsNote;

        // Write dump-info.json only when at least one area was actually extracted (avoid creating empty dirs!)
        storage::DumpMetadataRecord meta;
        meta.appName = APP_TITLE;
        meta.appVersion = APP_VERSION;
        meta.gameName = m_plan.gameName;
        meta.titleId = item.titleId;
        meta.contentType = titles::contentKindLabel(item.kind);
        meta.contentVersion = item.contentVersion;
        meta.displayVersion = m_plan.displayVersion;
        meta.timestampUtc = storage::currentUtcIsoTimestamp();
        meta.status = (result.overallStatus == DumpStageStatus::Succeeded) ? "completed" : "partial";
        meta.totalFilesWritten = result.filesWritten;
        meta.totalBytesWritten = result.bytesWritten;
        meta.verificationNote = "verified_file_and_byte_counts";

        if (result.romFsStatus == DumpStageStatus::Succeeded) meta.extractedAreas.push_back("RomFS");
        else if (result.romFsStatus == DumpStageStatus::Skipped) meta.skippedAreas.push_back({"RomFS", result.romFsNote});
        else if (result.romFsStatus == DumpStageStatus::Failed) meta.failedAreas.push_back({"RomFS", result.romFsNote});

        if (result.exeFsStatus == DumpStageStatus::Succeeded) meta.extractedAreas.push_back("ExeFS");
        else if (result.exeFsStatus == DumpStageStatus::Skipped) meta.skippedAreas.push_back({"ExeFS", result.exeFsNote});
        else if (result.exeFsStatus == DumpStageStatus::Failed) meta.failedAreas.push_back({"ExeFS", result.exeFsNote});

        storage::SdStorage::ensureDirectory(result.outputDir);
        storage::writeDumpInfoJsonFile(storage::joinPath(result.outputDir, "dump-info.json"), meta);
        storage::SdStorage::commitFileSystem();
        LOG_MSG_INFO("Dump item finished: dir=\"%s\" files=%llu bytes=%llu romfs=%s exefs=%s",
                     result.outputDir.c_str(),
                     static_cast<unsigned long long>(result.filesWritten),
                     static_cast<unsigned long long>(result.bytesWritten),
                     dumpStageStatusLabel(result.romFsStatus),
                     dumpStageStatusLabel(result.exeFsStatus));
    } else if (romFsFailed || exeFsFailed) {
        result.overallStatus = DumpStageStatus::Failed;
        result.errorMessage = !result.romFsNote.empty() ? result.romFsNote : result.exeFsNote;
    } else {
        result.overallStatus = DumpStageStatus::Skipped;
        if (!romFsFound && !exeFsFound) {
            result.errorMessage = !result.romFsNote.empty() ? result.romFsNote : result.exeFsNote;
        }
    }

    return result;
}

} // namespace nxextract::dump
