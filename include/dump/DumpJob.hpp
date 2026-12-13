/*
 * DumpJob.hpp
 *
 * Copyright (c) 2026, zKinqJustin.
 * Licensed under GPL-3.0 (see LICENSE).
 */

#pragma once

#include "dump/DumpTypes.hpp"
#include "titles/TitleInfo.hpp"

#include <cstdint>
#include <string_view>
#include <vector>

namespace nxextract::dump {

/// Plans the exact sequence of dump tasks for a game according to the selected mode,
/// filesystem areas (RomFS / ExeFS), and optional DLC ID selection.
///
/// Guarantees:
/// - Strict separation of Base/, Update/, and DLC/<dlc_folder>/ paths.
/// - Deterministic CompleteDump order: Base -> Update -> DLCs (sorted by Title ID).
/// - Missing contents in CompleteDump are recorded transparently in `preSkipped`, never as errors.
DumpPlan buildDumpPlan(const titles::GameEntry& game,
                       DumpMode mode,
                       const FsAreaSelection& areas,
                       const std::vector<uint64_t>& selectedDlcIds = {},
                       std::string_view dumpRoot = "sdmc:/NXExtract",
                       bool disambiguateGameFolder = false);

/// Aggregates per-item extraction results and pre-skipped entries into a unified DumpSummary.
DumpSummary aggregateDumpSummary(const DumpPlan& plan,
                                 const std::vector<DumpItemResult>& results,
                                 uint64_t elapsedSeconds,
                                 bool wasCancelled);

} // namespace nxextract::dump
