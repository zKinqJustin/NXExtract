/*
 * DumpJob.cpp
 *
 * Copyright (c) 2026, zKinqJustin.
 * Licensed under GPL-3.0 (see LICENSE).
 */

#include "dump/DumpJob.hpp"
#include "storage/PathUtils.hpp"

#include <algorithm>
#include <unordered_set>

namespace nxextract::dump {

const char* dumpPhaseLabel(DumpPhase phase) {
    switch (phase) {
        case DumpPhase::Initializing:    return "Initialisierung";
        case DumpPhase::Analyzing:       return "Inhalte werden analysiert";
        case DumpPhase::ExtractingRomFs: return "RomFS wird extrahiert";
        case DumpPhase::ExtractingExeFs: return "ExeFS wird extrahiert";
        case DumpPhase::WritingData:     return "Daten werden geschrieben";
        case DumpPhase::Verifying:       return "Dump wird überprüft";
        case DumpPhase::Completed:       return "Erfolgreich abgeschlossen";
        case DumpPhase::Cancelled:       return "Abgebrochen";
        case DumpPhase::Error:           return "Fehler";
        default:                         return "Unbekannt";
    }
}

const char* dumpStageStatusLabel(DumpStageStatus status) {
    switch (status) {
        case DumpStageStatus::Pending:   return "Ausstehend";
        case DumpStageStatus::Running:   return "Läuft...";
        case DumpStageStatus::Succeeded: return "Erfolgreich";
        case DumpStageStatus::Skipped:   return "Übersprungen";
        case DumpStageStatus::Failed:    return "Fehlgeschlagen";
        case DumpStageStatus::Cancelled: return "Abgebrochen";
        default:                         return "Unbekannt";
    }
}

const char* dumpModeLabel(DumpMode mode) {
    switch (mode) {
        case DumpMode::BaseOnly:     return "Nur Base Game";
        case DumpMode::UpdateOnly:   return "Nur Update";
        case DumpMode::DlcSelection: return "Nur DLC";
        case DumpMode::CompleteDump: return "Komplett-Dump";
        default:                     return "Unbekannt";
    }
}

DumpPlan buildDumpPlan(const titles::GameEntry& game,
                       DumpMode mode,
                       const FsAreaSelection& areas,
                       const std::vector<uint64_t>& selectedDlcIds,
                       std::string_view dumpRoot,
                       bool disambiguateGameFolder) {
    DumpPlan plan;
    plan.gameName = game.name.empty() ? storage::formatTitleId(game.appId) : game.name;
    plan.appId = game.appId;
    plan.displayVersion = game.displayVersion;
    plan.mode = mode;
    plan.areas = areas;

    if (!areas.any()) {
        plan.valid = false;
        plan.validationError = "Bitte mindestens RomFS oder ExeFS auswählen.";
        return plan;
    }

    const std::string gameFolder = storage::makeGameFolderName(plan.gameName, game.appId, disambiguateGameFolder);
    plan.gameRootDir = storage::joinPath(dumpRoot, gameFolder);

    auto addBaseTask = [&]() {
        DumpTaskItem item;
        item.kind = titles::ContentKind::Base;
        item.titleId = game.base.titleId != 0 ? game.base.titleId : game.appId;
        item.baseAppId = game.appId;
        item.contentVersion = game.base.versionValue;
        item.displayName = "Base Game";
        item.relativeSubdir = "Base";
        item.wantRomFs = areas.romFs;
        item.wantExeFs = areas.exeFs;
        plan.items.push_back(std::move(item));
    };

    auto addUpdateTask = [&]() {
        DumpTaskItem item;
        item.kind = titles::ContentKind::Update;
        item.titleId = game.update.titleId;
        item.baseAppId = game.appId;
        item.contentVersion = game.update.versionValue;
        item.displayName = "Update";
        item.relativeSubdir = "Update";
        item.wantRomFs = areas.romFs;
        item.wantExeFs = areas.exeFs;
        plan.items.push_back(std::move(item));
    };

    auto addDlcTask = [&](const titles::DlcEntry& dlc) {
        DumpTaskItem item;
        item.kind = titles::ContentKind::Dlc;
        item.titleId = dlc.titleId;
        item.baseAppId = game.appId;
        item.contentVersion = dlc.hasDataPatch ? dlc.patchVersionValue : dlc.versionValue;
        item.dlcIndex = dlc.index;
        item.displayName = dlc.displayName.empty()
            ? ("DLC " + storage::formatTitleId(dlc.titleId))
            : dlc.displayName;
        std::string folder = dlc.folderName.empty()
            ? storage::makeDlcFolderName(dlc.index, dlc.titleId)
            : dlc.folderName;
        item.relativeSubdir = storage::joinPath("DLC", folder);
        item.wantRomFs = areas.romFs;
        item.wantExeFs = areas.exeFs;
        item.hasDataPatch = dlc.hasDataPatch;
        item.dataPatchTitleId = dlc.patchTitleId;
        plan.items.push_back(std::move(item));
    };

    // Sort DLCs deterministically by Title ID before adding
    std::vector<const titles::DlcEntry*> sortedDlcs;
    sortedDlcs.reserve(game.dlcs.size());
    for (const auto& d : game.dlcs) {
        sortedDlcs.push_back(&d);
    }
    std::sort(sortedDlcs.begin(), sortedDlcs.end(), [](const titles::DlcEntry* a, const titles::DlcEntry* b) {
        return a->titleId < b->titleId;
    });

    switch (mode) {
        case DumpMode::BaseOnly: {
            if (!game.base.available) {
                plan.valid = false;
                plan.validationError = "Kein Base Game für diesen Titel installiert.";
                return plan;
            }
            addBaseTask();
            break;
        }
        case DumpMode::UpdateOnly: {
            if (!game.update.available) {
                plan.valid = false;
                plan.validationError = "Kein Update für diesen Titel installiert.";
                return plan;
            }
            addUpdateTask();
            break;
        }
        case DumpMode::DlcSelection: {
            if (game.dlcs.empty()) {
                plan.valid = false;
                plan.validationError = "Keine DLCs für diesen Titel installiert.";
                return plan;
            }
            if (selectedDlcIds.empty()) {
                plan.valid = false;
                plan.validationError = "Bitte mindestens einen DLC auswählen.";
                return plan;
            }
            std::unordered_set<uint64_t> selectedSet(selectedDlcIds.begin(), selectedDlcIds.end());
            for (const auto* dlc : sortedDlcs) {
                if (selectedSet.count(dlc->titleId) > 0) {
                    addDlcTask(*dlc);
                }
            }
            if (plan.items.empty()) {
                plan.valid = false;
                plan.validationError = "Ausgewählte DLCs wurden nicht gefunden.";
                return plan;
            }
            break;
        }
        case DumpMode::CompleteDump: {
            // 1. Base Game
            if (game.base.available) {
                addBaseTask();
            } else {
                plan.preSkipped.push_back({titles::ContentKind::Base, "Base Game", "Nicht installiert"});
            }

            // 2. Update
            if (game.update.available) {
                addUpdateTask();
            } else {
                plan.preSkipped.push_back({titles::ContentKind::Update, "Update", "Nicht installiert"});
            }

            // 3. DLCs in stable Title-ID order
            if (!sortedDlcs.empty()) {
                for (const auto* dlc : sortedDlcs) {
                    addDlcTask(*dlc);
                }
            } else {
                plan.preSkipped.push_back({titles::ContentKind::Dlc, "DLCs", "Keine DLCs installiert"});
            }

            if (plan.items.empty()) {
                plan.valid = false;
                plan.validationError = "Keine extrahierbaren Inhalte für dieses Spiel gefunden.";
                return plan;
            }
            break;
        }
    }

    plan.valid = true;
    return plan;
}

DumpSummary aggregateDumpSummary(const DumpPlan& plan,
                                 const std::vector<DumpItemResult>& results,
                                 uint64_t elapsedSeconds,
                                 bool wasCancelled) {
    DumpSummary summary;
    summary.gameName = plan.gameName;
    summary.appId = plan.appId;
    summary.mode = plan.mode;
    summary.rootOutputDir = plan.gameRootDir;
    summary.elapsedSeconds = elapsedSeconds;
    summary.wasCancelled = wasCancelled;
    summary.results = results;
    summary.preSkipped = plan.preSkipped;

    summary.baseSummaryStatus = DumpStageStatus::Skipped;
    summary.baseSummaryNote = "Nicht ausgewählt";
    summary.updateSummaryStatus = DumpStageStatus::Skipped;
    summary.updateSummaryNote = "Nicht ausgewählt";

    for (const auto& ps : plan.preSkipped) {
        ++summary.skippedCount;
        if (ps.kind == titles::ContentKind::Base) {
            summary.baseSummaryStatus = DumpStageStatus::Skipped;
            summary.baseSummaryNote = ps.reason;
        } else if (ps.kind == titles::ContentKind::Update) {
            summary.updateSummaryStatus = DumpStageStatus::Skipped;
            summary.updateSummaryNote = ps.reason;
        }
    }

    for (const auto& res : results) {
        summary.totalFilesWritten += res.filesWritten;
        summary.totalBytesWritten += res.bytesWritten;

        switch (res.overallStatus) {
            case DumpStageStatus::Succeeded: ++summary.succeededCount; break;
            case DumpStageStatus::Skipped:   ++summary.skippedCount; break;
            case DumpStageStatus::Failed:    ++summary.failedCount; break;
            case DumpStageStatus::Cancelled: ++summary.cancelledCount; break;
            default: break;
        }

        if (res.item.kind == titles::ContentKind::Base) {
            summary.baseSummaryStatus = res.overallStatus;
            summary.baseSummaryNote = !res.errorMessage.empty()
                ? res.errorMessage
                : dumpStageStatusLabel(res.overallStatus);
        } else if (res.item.kind == titles::ContentKind::Update) {
            summary.updateSummaryStatus = res.overallStatus;
            summary.updateSummaryNote = !res.errorMessage.empty()
                ? res.errorMessage
                : dumpStageStatusLabel(res.overallStatus);
        } else if (res.item.kind == titles::ContentKind::Dlc) {
            switch (res.overallStatus) {
                case DumpStageStatus::Succeeded: ++summary.dlcSucceeded; break;
                case DumpStageStatus::Skipped:   ++summary.dlcSkipped; break;
                case DumpStageStatus::Failed:    ++summary.dlcFailed; break;
                case DumpStageStatus::Cancelled: ++summary.dlcCancelled; break;
                default: break;
            }
        }
    }

    return summary;
}

} // namespace nxextract::dump
